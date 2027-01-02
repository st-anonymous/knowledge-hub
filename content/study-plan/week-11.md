# Week 11: 1 to 7 Mar

**Goal for the week:** finish the AI track with agents, evaluation and a full GenAI design, add the last two HLDs, and switch into revision mode with one-page sheets per track.

Budget: about 16 hours. From this week, at least a third of your time is recall practice (close the page, answer, then check), not reading.

## AI in Python (about 6 hours)

1. [Agents and tool use](#ai-agents-page): run `agent_demo.py`, then add a new tool and a test for a new stop condition.
2. [Evaluating LLM features](#ai-eval-page): graders, confidence intervals, slice gates. Change the candidate in `eval_demo.py` and see when the gate blocks it.
3. [GenAI system design](#ai-system-design-page): do it as a timed 45-minute mock first, then compare.
4. Optional, if the job description names them: [LangChain and LangGraph](#ai-langgraph-page) and [MCP](#ai-mcp-page). Run both demos, then explain node replay and the stateless MCP change without notes.

## HLD (about 4 hours)

| Case study | What it trains |
|---|---|
| [Web crawler](#hld-web-crawler) | URL frontier with politeness, Bloom filters, SimHash, recrawl scheduling |
| [Ticket booking at scale](#hld-ticket-booking) | Waiting room, conditional updates for seats, hold expiry, flash crowds |

## Revision (about 6 hours)

Read each sheet, then test yourself on every row without looking:

1. [System design](#rev-system-design)
2. [Components](#rev-components)
3. [Java and Spring](#rev-java-spring)
4. [DSA patterns](#rev-dsa): 6 timed problems, one each from the patterns you feel weakest on.
5. [AI](#rev-ai)

Mark any row you could not explain and reread only that page.

## Self-check

- What are the stop conditions every agent loop needs?
- How do you know a 3-point eval improvement is real?
- Where would you refuse to use an LLM in a support assistant?
- How does a crawler stay polite with hundreds of fetchers?
- Two users click the same seat at once. Walk through what happens.

## Coming next week

The last week: question drill mode for self-testing, three mock interview scripts with timings, and the final checklist before interviews.
