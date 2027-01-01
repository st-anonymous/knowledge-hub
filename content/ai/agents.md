# Agents and tool use

An agent is an LLM in a loop: it reads the conversation, either calls a tool or answers, and your code runs the tool and feeds the result back. The model chooses the next step; **your code owns everything else**: which tools exist, argument validation, permissions, budgets, stop conditions and what gets logged. That split is what interviewers probe.

:::tip When not to build an agent
If you can write the steps down in advance, write a workflow: fixed calls in code, maybe with one LLM step for classification or extraction. Agents earn their cost (latency, tokens, harder testing) only when the path depends on what the model finds. Say this before you draw a loop.
:::

## The loop

```mermaid
flowchart TD
  T[Task] --> M[Model call with transcript and tool list]
  M -->|final answer| A[Return answer]
  M -->|tool call| V{Validate args}
  V -->|invalid| ER[Error result: retryable]
  V -->|valid| P{Destructive?}
  P -->|yes| H{Approved?}
  H -->|no| DN[Error result: denied]
  H -->|yes| X[Run tool]
  P -->|no| X
  X --> R[Result or caught exception]
  ER --> L[Append to transcript]
  DN --> L
  R --> L
  L --> S{Stop? steps, tokens, repeated call}
  S -->|no| M
  S -->|yes| F[Return partial with reason]
```

## Tools: schema, validation, errors as data

```python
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
```

Three rules worth saying out loud:

- **Descriptions are prompts.** The model picks tools from their names and descriptions. Say when to use the tool, what it returns and what it must not be used for.
- **Errors go back to the model as data.** A clear "missing order_id" lets it fix the call on the next step; an exception that kills the run wastes the whole trajectory.
- **Permission lives in code, not in the prompt.** "Never refund more than 100" in a system prompt is a suggestion. An approval callback is a control.

## The loop with stop conditions

```python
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
```

Every production agent needs at least these exits: a final answer, a **step limit**, a **token or cost budget**, and **loop detection** (the same call with the same arguments). Return the reason with the result so the caller and your dashboards can tell "finished" from "gave up".

## Testing with a scripted model

```python
def scripted_model(steps: list[Step], cost_per_call=300):
    """Plays a fixed list of steps; lets tests drive every branch of the loop deterministically."""
    it = iter(steps)
    def model(transcript, tools):
        return next(it), cost_per_call
    return model
```

The tests at the bottom of `code/ai/agent_demo.py` drive every branch (bad arguments, tool exception, denied refund, approved refund, repeat, max steps, budget, unknown tool) without any API call. Test the harness deterministically; test the model's choices with an [eval set](#ai-eval-page).

## Context management

```python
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
```

Long runs blow the context window with old tool output. Options in rising order of complexity: truncate or summarise old tool results (above), store large results outside the transcript and pass a handle, compaction (the provider or your code summarises earlier turns), or split the job across sub-agents that each return a short report.

## Calling a real model

With the Anthropic Python SDK the loop has the same shape: send `tools` with JSON schemas, and while the response's `stop_reason` is `"tool_use"`, run each `tool_use` block and send back a `tool_result` block with the same id (set `is_error` for failures). The SDK also ships a tool runner (`client.beta.messages.tool_runner`) that runs this loop for you, and Anthropic offers hosted agents if you do not want to run the loop yourself. Treat the exact API as something to look up when you build it; the interview is about the loop's responsibilities.

## Multi-agent and MCP

- **Orchestrator and workers:** one agent plans and hands sub-tasks to workers with their own short contexts. Good for breadth (research many sources) and for keeping each context small. Costs more tokens and adds coordination failure modes.
- **MCP (Model Context Protocol):** a standard way to expose tools and data to any compatible client, so one integration (Jira, Postgres, your internal API) serves many agents. In design answers, MCP is the "tool gateway" box with auth and audit. The July 2026 version of the spec made the protocol **stateless**: no handshake and no session header, every request carries its own client details, so an MCP server scales behind a plain load balancer like any HTTP service. A server that needs state returns a handle that the model passes back.

## Security: the lethal combination

An agent that can **read untrusted content** (web pages, emails, tickets), **access private data**, and **send data out** (HTTP, email, write to a shared doc) can be steered by injected text to leak that data. Break at least one leg:

| Control | Example |
|---|---|
| Least privilege | Read-only database role, scoped OAuth tokens per tool |
| Human approval | Irreversible or external actions (refunds, emails, deletes) |
| Egress limits | Allowlisted domains; no free-form URLs built from retrieved text |
| Provenance | Mark tool output as data; never let it change tool permissions |
| Audit | Log every tool call with arguments, user, and approval decision |

## Questions

:::q[mid] What is the difference between a workflow and an agent?
In a workflow your code decides the sequence of steps and the LLM fills in individual steps. In an agent the model decides the next step at run time. Workflows are cheaper, faster and easier to test; agents handle open-ended tasks where the path depends on intermediate results.
:::

:::q[senior] Your agent sometimes loops calling the same search tool. How do you fix it?
Short term: loop detection on identical calls, a step limit, and returning a reason. Then find the cause from traces: usually an unhelpful tool result (empty or ambiguous), so improve the result ("no results for X; try a broader query") and the tool description. Add the failing trajectories to the eval set so a fix is measured, not guessed.
:::

:::q[senior] How do you make a refund agent safe?
Permissions in code: validate arguments, cap amounts per call and per day, require human approval above a threshold, make the refund call idempotent with a key (see [payments](#hld-payments)), log every call with the approver. The model proposes; deterministic code disposes. Also restrict what untrusted text (customer messages) can trigger.
:::

:::q[senior] How do you evaluate an agent?
Two levels. Final outcome on a task set (did the refund happen with the right amount, was the ticket closed), graded by code where possible. Trajectory quality (number of steps, wrong tool calls, policy violations, cost) from traces. Run each task several times because runs vary, and report pass rate with a confidence interval.
:::

:::q[mid] When would you split work across several agents?
When sub-tasks are independent and each needs lots of context that the others do not (research across many documents), or need different tool permissions. Not for simple sequential tasks, where it only adds tokens and failure points.
:::

:::q[senior] How do you control cost and latency in an agent?
Budget tokens and steps per run, cache the stable prefix (system prompt and tools), return compact tool results, run independent tool calls in parallel, route easy sub-tasks to a smaller model, and stream progress to the user. Measure cost per completed task, not per request.
:::
