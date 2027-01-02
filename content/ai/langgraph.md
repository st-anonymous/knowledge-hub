# LangChain and LangGraph

LangChain gives you **building blocks** for LLM apps: one interface over model providers, prompts, tools, retrievers, and a ready-made agent. LangGraph is the **runtime** underneath: it runs a workflow as a graph of steps with saved state, so a run can pause for a human, survive a crash and resume. Interviewers care less about the API than about what the framework gives you over the plain loop in [Agents and tool use](#ai-agents-page).

:::tip The one-line difference
LangChain answers "how do I call models and tools without writing glue". LangGraph answers "how do I run a long, branching, stateful process around them". LangChain's own `create_agent` is built on LangGraph.
:::

## Which layer to pick

| You need | Use |
|---|---|
| One or two model calls with a fixed prompt | The provider's SDK. A framework adds little |
| Swap providers, pipe prompt → model → parser | LangChain core |
| A standard tool-calling agent | LangChain `create_agent`, with middleware for limits and approvals |
| Explicit branches, pauses, retries, parallel steps, long runs | LangGraph |
| Traces and evals of any of these | LangSmith (commercial) or OpenTelemetry-based tools |

## LangChain: components and pipes

Every component is a **Runnable** with `invoke`, `batch`, `stream` and async versions. The `|` operator (LCEL) chains them, so streaming and batching work across the whole chain.

```python
prompt = ChatPromptTemplate.from_messages([
    ("system", "Answer only from the context.\n\n{context}"),
    ("human", "{question}"),
])

def build_chain(model):
    return prompt | model | StrOutputParser()      # each part is a Runnable: invoke, batch, stream, async
```

For RAG, a retriever fills `context`. The quality still comes from chunking, hybrid search and reranking, covered in [RAG end to end](#ai-rag-page).

:::warn Old tutorials
LangChain 1.0 moved the legacy chains and retriever helpers (`LLMChain`, `RetrievalQA` and similar) to `langchain-classic`, and `create_agent` replaced LangGraph's `create_react_agent`. If you learned from older material, say so and name the current API.
:::

## LangGraph: state, nodes, edges

- **State**: a typed dict shared by all steps. Each key can have a **reducer** that says how updates merge. Without one, the last write wins.
- **Node**: a function that takes the state and returns a partial update.
- **Edge**: what runs next. A conditional edge is a function that returns the next node's name.
- **Super-step**: one round of the graph. Nodes that are ready together run in parallel, then their updates are merged.

```mermaid
flowchart LR
  S((Start)) --> L[load_order]
  L -->|amount over 100| A[approval: interrupt]
  L -->|small amount| R[refund]
  A -->|approved| R
  A -->|rejected| E((End))
  R --> E
```

```python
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
```

## Running, pausing, resuming

```python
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
```

If you know Flink, the **checkpointer** will feel familiar: state is snapshotted at step boundaries, and recovery continues from the last snapshot. The `thread_id` is the key for one conversation or job.

| Concept | What to know |
|---|---|
| Checkpointer | Saves state per thread after each super-step. `InMemorySaver` for tests; Postgres, Redis or MongoDB savers in production |
| `interrupt()` | Saves and stops. `Command(resume=value)` continues, and `value` becomes the return value of `interrupt()` |
| Failure | Invoke again with `None` and the same thread. Finished nodes do not run again |
| `durability` | `"async"` (default) saves while the next step runs, `"sync"` saves before it, `"exit"` saves only at the end |
| Store | Separate long-term memory shared across threads, such as user preferences |
| `recursion_limit` | Maximum super-steps. Set it yourself: the default is very high in current releases (10,007 in 1.3) |

:::warn The replay trap
A resumed or retried node runs again **from its first line**. Anything before `interrupt()` happens twice, and a node that crashed after calling an API will call it again. Checkpoints do not give you exactly-once side effects. Make side effects idempotent, as with Kafka consumers, or put them in their own node after the pause.
:::

## The ready-made agent

`create_agent` runs the model and tool loop for you. **Middleware** hooks in around model and tool calls: approvals, call limits, retries, summarising long history, redacting personal data.

```python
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
```

The approval is enforced in code, not in the prompt. The `interrupt_mode="per_call"` option needs LangChain 1.4.6 or later.

## From Java

| Option | What it is |
|---|---|
| **Spring AI** | Spring's own layer: `ChatClient`, tool calling, vector stores, RAG advisors, MCP starters. The natural pick in a Spring Boot service |
| **LangChain4j** | LangChain's ideas in idiomatic Java, with Spring Boot and Quarkus integrations. An independent project, not a port |
| **LangGraph4j** | Community project with LangGraph-style stateful graphs, works with both of the above |
| Temporal or another workflow engine | Durable execution for any code. Worth naming when the process is mostly business steps with a few model calls |

## Questions

:::q[basic] LangChain vs LangGraph?
LangChain is the component layer: models, prompts, tools, retrievers and a prebuilt agent. LangGraph is the orchestration runtime: explicit state, branches, loops, checkpoints and human approval. They work together, and LangChain's agent runs on LangGraph. For one model call you need neither.
:::

:::q[mid] What does a reducer do, and what breaks without one?
It defines how a node's update merges into a state key, for example appending to a list. Without one an update replaces the value, so message history is lost. If two parallel nodes write the same plain key in one super-step, LangGraph raises an error because it cannot pick a winner.
:::

:::q[mid] How does an agent wait two days for a manager's approval?
Do not hold a thread or a request open. The node calls `interrupt()`, the checkpointer writes the state to a database, and the process is free. The approval endpoint later loads the same `thread_id` and sends `Command(resume=...)`. Check that the approver is allowed to approve, expire old requests, and re-check the order before paying because it may have changed.
:::

:::q[senior] A LangGraph run crashed after the payment call but before the checkpoint. What happens on resume?
The payment node runs again, because its result was never saved. Checkpointing gives at-least-once execution of a node, so the payment needs an idempotency key derived from stable state, such as the order id or the thread and step, and the provider or a unique constraint must enforce it. `"sync"` durability narrows the window but does not close it.
:::

:::q[senior] Would you use LangGraph in production, or write the loop yourself?
It depends on what the loop needs. A short, stateless tool loop is under a hundred lines, easy to test and has no dependency to upgrade. Once I need persistence, pauses, resumption, parallel branches and streaming, I would be rebuilding a workflow engine, so a framework pays off. I would keep tools and business rules in plain functions outside it, pin versions, and trace every run.
:::

:::q[senior] How is LangGraph different from a Kafka or Flink pipeline?
Flink handles unbounded streams with partitioned parallelism and exactly-once state. LangGraph runs many small, independent, slow workflows, each with its own state, where a model may choose the path. They combine well: consume events from Kafka, start or resume one graph run per key, and publish the result.
:::

:::note Tested
Source: `code/ai/langgraph_demo.py`, run with langgraph 1.3.6 and langchain 1.7.1 on a scripted model, so it needs no API key. Tests cover the pause, approval, rejection, node replay, crash recovery and the recursion limit. The Java options were not run.
:::
