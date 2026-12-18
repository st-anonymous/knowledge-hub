"""A minimal, testable agent loop. The model is a scripted fake so the loop logic runs offline."""
from __future__ import annotations
import json
from dataclasses import dataclass, field
from typing import Any, Callable

# ==== tools
@dataclass
class Tool:
    name: str
    description: str           # the model reads this: say when to use it and what it returns
    schema: dict               # JSON-schema-like: {"param": type}
    fn: Callable[..., Any]
    destructive: bool = False  # needs human approval before running

class ToolError(Exception):
    pass

def validate_args(tool: Tool, args: dict) -> None:
    missing = [k for k in tool.schema if k not in args]
    extra = [k for k in args if k not in tool.schema]
    if missing or extra:
        raise ToolError(f"bad arguments for {tool.name}: missing={missing} unexpected={extra}")
    for k, typ in tool.schema.items():
        if not isinstance(args[k], typ):
            raise ToolError(f"{tool.name}.{k} must be {typ.__name__}")

def run_tool(tool: Tool, args: dict, approve: Callable[[str, dict], bool]) -> dict:
    """Always returns a result the model can read: errors become data, never exceptions in the loop."""
    try:
        validate_args(tool, args)
        if tool.destructive and not approve(tool.name, args):
            return {"error": "denied by user", "retryable": False}
        return {"ok": tool.fn(**args)}
    except ToolError as e:
        return {"error": str(e), "retryable": True}
    except Exception as e:  # a tool bug must not crash the agent
        return {"error": f"{type(e).__name__}: {e}", "retryable": False}

# ==== loop
@dataclass
class Step:
    kind: str                  # "tool_call" or "final"
    tool: str = ""
    args: dict = field(default_factory=dict)
    text: str = ""

@dataclass
class RunResult:
    answer: str | None
    stop: str                  # "final", "max_steps", "budget", "repeat"
    transcript: list
    tokens: int

def run_agent(model, tools: list[Tool], task: str, *, max_steps=8, token_budget=4000,
              approve=lambda name, args: False) -> RunResult:
    by_name = {t.name: t for t in tools}
    transcript: list[dict] = [{"role": "user", "content": task}]
    tokens, seen_calls = 0, set()
    for _ in range(max_steps):
        step, used = model(transcript, tools)
        tokens += used
        if tokens > token_budget:
            return RunResult(None, "budget", transcript, tokens)
        if step.kind == "final":
            transcript.append({"role": "assistant", "content": step.text})
            return RunResult(step.text, "final", transcript, tokens)
        key = (step.tool, json.dumps(step.args, sort_keys=True))
        if key in seen_calls:                       # identical call again: the agent is looping
            return RunResult(None, "repeat", transcript, tokens)
        seen_calls.add(key)
        transcript.append({"role": "assistant", "tool": step.tool, "args": step.args})
        tool = by_name.get(step.tool)
        result = run_tool(tool, step.args, approve) if tool else {"error": f"unknown tool {step.tool}", "retryable": True}
        transcript.append({"role": "tool", "tool": step.tool, "content": result})
    return RunResult(None, "max_steps", transcript, tokens)

# ==== fake-model
def scripted_model(steps: list[Step], cost_per_call=300):
    """Plays a fixed list of steps; lets tests drive every branch of the loop deterministically."""
    it = iter(steps)
    def model(transcript, tools):
        return next(it), cost_per_call
    return model

# ==== context
def trim_transcript(transcript: list[dict], keep_last: int, max_chars: int) -> list[dict]:
    """Keep the task, summarise old tool output, keep the most recent turns verbatim."""
    head, tail = transcript[:1], transcript[1:]
    old, recent = tail[:-keep_last] if keep_last else tail, tail[-keep_last:] if keep_last else []
    squashed = []
    for m in old:
        if m["role"] == "tool":
            text = json.dumps(m["content"])
            if len(text) > max_chars:
                m = {**m, "content": {"summary": text[:max_chars] + "...", "truncated": True}}
        squashed.append(m)
    return head + squashed + recent
# ==== end

if __name__ == "__main__":
    orders = {"A1": {"status": "shipped", "amount": 40}, "B2": {"status": "pending", "amount": 90}}
    refunds = []
    def get_order(order_id: str):
        if order_id not in orders:
            raise KeyError(order_id)
        return orders[order_id]
    def refund(order_id: str, amount: int):
        refunds.append((order_id, amount)); return "refunded"
    tools = [
        Tool("get_order", "Look up an order by id. Returns status and amount.", {"order_id": str}, get_order),
        Tool("refund", "Refund an order. Irreversible.", {"order_id": str, "amount": int}, refund, destructive=True),
    ]

    # 1. happy path: lookup then answer
    r = run_agent(scripted_model([Step("tool_call", "get_order", {"order_id": "A1"}), Step("final", text="A1 shipped")]),
                  tools, "Where is A1?")
    assert r.stop == "final" and r.answer == "A1 shipped" and r.tokens == 600
    assert r.transcript[2]["content"] == {"ok": {"status": "shipped", "amount": 40}}

    # 2. bad arguments come back as data the model can fix
    r = run_agent(scripted_model([Step("tool_call", "get_order", {"id": "A1"}),
                                  Step("tool_call", "get_order", {"order_id": "A1"}), Step("final", text="ok")]),
                  tools, "Where is A1?")
    assert r.transcript[2]["content"]["retryable"] is True and "missing=['order_id']" in r.transcript[2]["content"]["error"]
    assert r.stop == "final"

    # 3. a tool exception does not crash the loop
    r = run_agent(scripted_model([Step("tool_call", "get_order", {"order_id": "ZZ"}), Step("final", text="not found")]),
                  tools, "Where is ZZ?")
    assert r.transcript[2]["content"]["error"].startswith("KeyError") and r.answer == "not found"

    # 4. destructive tool: denied by default, runs when approved
    plan = [Step("tool_call", "refund", {"order_id": "B2", "amount": 90}), Step("final", text="done")]
    r = run_agent(scripted_model(list(plan)), tools, "Refund B2")
    assert r.transcript[2]["content"] == {"error": "denied by user", "retryable": False} and refunds == []
    r = run_agent(scripted_model(list(plan)), tools, "Refund B2", approve=lambda n, a: a["amount"] <= 100)
    assert refunds == [("B2", 90)]

    # 5. stop conditions: repeated call, max steps, token budget
    loop = [Step("tool_call", "get_order", {"order_id": "A1"})] * 3
    assert run_agent(scripted_model(loop), tools, "x").stop == "repeat"
    many = [Step("tool_call", "get_order", {"order_id": k}) for k in ["A1", "B2", "C3", "D4"]]
    assert run_agent(scripted_model(many), tools, "x", max_steps=3).stop == "max_steps"
    assert run_agent(scripted_model(many, cost_per_call=1500), tools, "x", token_budget=4000).stop == "budget"

    # 6. unknown tool
    r = run_agent(scripted_model([Step("tool_call", "delete_db", {}), Step("final", text="sorry")]), tools, "x")
    assert "unknown tool" in r.transcript[2]["content"]["error"]

    # 7. context trimming keeps the task and recent turns verbatim
    big = [{"role": "user", "content": "task"}] + [{"role": "tool", "tool": "t", "content": {"ok": "x" * 500}} for _ in range(5)]
    t = trim_transcript(big, keep_last=2, max_chars=50)
    assert t[0]["content"] == "task" and len(t) == 6
    assert all(m["content"].get("truncated") for m in t[1:4]) and t[-1]["content"] == {"ok": "x" * 500}
    print("agent loop: all tests passed")
