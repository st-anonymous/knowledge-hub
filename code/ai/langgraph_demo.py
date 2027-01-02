"""LangChain and LangGraph demo. Runs offline with a scripted model: no API key needed.
pip install langgraph langchain   (tested with langgraph 1.3.6, langchain 1.7.1, langchain-core 1.9.8)
"""
import operator
from typing import Annotated, Literal, TypedDict

from langchain.agents import create_agent
from langchain.agents.middleware import HumanInTheLoopMiddleware
from langchain_core.language_models.fake_chat_models import GenericFakeChatModel
from langchain_core.messages import AIMessage
from langchain_core.output_parsers import StrOutputParser
from langchain_core.prompts import ChatPromptTemplate
from langchain_core.tools import tool
from langgraph.checkpoint.memory import InMemorySaver
from langgraph.errors import GraphRecursionError
from langgraph.graph import END, START, StateGraph
from langgraph.types import Command, interrupt

# ==== lcel
prompt = ChatPromptTemplate.from_messages([
    ("system", "Answer only from the context.\n\n{context}"),
    ("human", "{question}"),
])

def build_chain(model):
    return prompt | model | StrOutputParser()      # each part is a Runnable: invoke, batch, stream, async
# ==== end

# ==== graph
ORDERS = {"A1": 40, "B2": 900}
refunds: dict[str, int] = {}                        # stands in for the payments table

class State(TypedDict):
    order_id: str
    amount: int
    approved: bool
    log: Annotated[list[str], operator.add]         # reducer: updates are appended, not overwritten

def load_order(state: State) -> dict:
    return {"amount": ORDERS[state["order_id"]], "log": ["loaded"]}

def route(state: State) -> Literal["approval", "refund"]:
    return "approval" if state["amount"] > 100 else "refund"

def approval(state: State) -> dict:
    ok = interrupt({"ask": "Approve refund?", "order": state["order_id"], "amount": state["amount"]})
    return {"approved": ok, "log": ["approved" if ok else "rejected"]}

def after_approval(state: State) -> Literal["refund", "__end__"]:
    return "refund" if state["approved"] else END

def refund(state: State) -> dict:
    refunds.setdefault(state["order_id"], state["amount"])   # idempotent: a retry cannot pay twice
    return {"log": ["refunded"]}

def build_graph(checkpointer):
    g = StateGraph(State)
    g.add_node("load_order", load_order)
    g.add_node("approval", approval)
    g.add_node("refund", refund)
    g.add_edge(START, "load_order")
    g.add_conditional_edges("load_order", route)
    g.add_conditional_edges("approval", after_approval)
    g.add_edge("refund", END)
    return g.compile(checkpointer=checkpointer)
# ==== end

# ==== agent
@tool
def get_order(order_id: str) -> str:
    """Look up an order's amount by its id."""
    return f"{order_id}: {ORDERS[order_id]}"

@tool
def refund_order(order_id: str) -> str:
    """Refund an order in full. Use only after looking the order up."""
    refunds.setdefault(order_id, ORDERS[order_id])
    return f"refunded {order_id}"

def build_agent(model):
    return create_agent(
        model,
        tools=[get_order, refund_order],
        system_prompt="You handle order refunds.",
        middleware=[HumanInTheLoopMiddleware(interrupt_on={"refund_order": True}, interrupt_mode="per_call")],
        checkpointer=InMemorySaver(),
    )
# ==== end


# ==== run
def demo():
    graph = build_graph(InMemorySaver())
    small = {"configurable": {"thread_id": "t1"}}
    out = graph.invoke({"order_id": "A1", "log": []}, small)
    assert out["log"] == ["loaded", "refunded"]                     # under the limit: straight through

    big = {"configurable": {"thread_id": "t2"}}
    out = graph.invoke({"order_id": "B2", "log": []}, big)
    assert out["__interrupt__"][0].value["amount"] == 900           # paused, state saved under t2
    assert graph.get_state(big).next == ("approval",) and "B2" not in refunds

    out = graph.invoke(Command(resume=True), big)                   # later; with a database saver, from any process
    assert out["log"] == ["loaded", "approved", "refunded"]
# ==== end


class ScriptedModel(GenericFakeChatModel):
    """Plays fixed replies; create_agent calls bind_tools, which the fake model does not implement."""
    def bind_tools(self, tools, **kwargs):
        return self


def call(name, args, id):
    return AIMessage("", tool_calls=[{"name": name, "args": args, "id": id}])


if __name__ == "__main__":
    # 1. LCEL chain: a prompt piped into a model and a parser
    chain = build_chain(GenericFakeChatModel(messages=iter([AIMessage("30 days")])))
    assert chain.invoke({"context": "Returns: 30 days.", "question": "Return window?"}) == "30 days"

    demo()
    assert refunds == {"A1": 40, "B2": 900}

    # rejection ends the run without a refund
    refunds.clear()
    graph = build_graph(InMemorySaver())
    no = {"configurable": {"thread_id": "t3"}}
    graph.invoke({"order_id": "B2", "log": []}, no)
    assert graph.invoke(Command(resume=False), no)["log"] == ["loaded", "rejected"] and refunds == {}

    # a resumed node restarts from its first line
    runs = []
    def ask(state):
        runs.append("before")
        return {"log": [interrupt("ok?")]}
    g = StateGraph(State); g.add_node("ask", ask); g.add_edge(START, "ask")
    g = g.compile(checkpointer=InMemorySaver()); cfg = {"configurable": {"thread_id": "x"}}
    g.invoke({"order_id": "A1", "log": []}, cfg)
    assert g.invoke(Command(resume="yes"), cfg)["log"] == ["yes"] and runs == ["before", "before"]

    # a failed node resumes from the last checkpoint, without repeating finished nodes
    calls = []
    def a(state): calls.append("a"); return {"log": ["a"]}
    def b(state):
        calls.append("b")
        if calls.count("b") == 1: raise RuntimeError("network")
        return {"log": ["b"]}
    g = StateGraph(State); g.add_node("a", a); g.add_node("b", b)
    g.add_edge(START, "a"); g.add_edge("a", "b")
    g = g.compile(checkpointer=InMemorySaver()); cfg = {"configurable": {"thread_id": "y"}}
    try:
        g.invoke({"order_id": "A1", "log": []}, cfg); raise AssertionError("expected a failure")
    except RuntimeError:
        pass
    assert g.invoke(None, cfg)["log"] == ["a", "b"] and calls == ["a", "b", "b"]

    # a cycle is stopped by recursion_limit
    g = StateGraph(State); g.add_node("a", lambda s: {"log": ["a"]}); g.add_edge(START, "a"); g.add_edge("a", "a")
    try:
        g.compile().invoke({"order_id": "A1", "log": []}, {"recursion_limit": 5}); raise AssertionError("expected a limit")
    except GraphRecursionError:
        pass

    # 2. create_agent pauses before the destructive tool and runs it once approved
    refunds.clear()
    agent = build_agent(ScriptedModel(messages=iter([
        call("get_order", {"order_id": "A1"}, "c1"), call("refund_order", {"order_id": "A1"}, "c2"), AIMessage("Done")])))
    cfg = {"configurable": {"thread_id": "agent"}}
    out = agent.invoke({"messages": [{"role": "user", "content": "Refund A1"}]}, cfg)
    assert "__interrupt__" in out and refunds == {}
    out = agent.invoke(Command(resume={i.id: {"type": "approve"} for i in out["__interrupt__"]}), cfg)
    assert out["messages"][-1].content == "Done" and refunds == {"A1": 40}
    print("langchain and langgraph: all tests passed")
