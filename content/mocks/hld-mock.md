# Mock 1: system design round (60 minutes)

Run this with a friend, a colleague, or alone with a timer and a recording. The interviewer script is written so that anyone technical can play the role. Do one mock per prompt below over the last two weeks.

## Setup

- A whiteboard tool (Excalidraw, a draw.io tab, or paper and a phone camera).
- A timer visible to the interviewer, not to you.
- Record audio. Listening back to yourself once is worth three more mocks.

## Prompts (pick one per mock, do not read the case study first)

| Prompt | Hidden focus the interviewer pushes on | Case study to compare with afterwards |
|---|---|---|
| Design a payment wallet with top-ups and transfers | Idempotency, ledger, what happens on a PSP timeout | [Payments](#hld-payments) |
| Design a ticketing system for a concert on-sale | Overselling, waiting room, hold expiry | [Ticket booking](#hld-ticket-booking) |
| Design WhatsApp-style messaging | Delivery guarantees, ordering, offline users, group fan-out | [Chat](#hld-chat) |
| Design a news feed for a social app | Fan-out strategy, celebrities, ranking, cache | [News feed](#hld-news-feed) |
| Design a support assistant using an LLM | Retrieval, tool permissions, evaluation, cost | [GenAI design](#ai-system-design-page) |

## Interviewer script

| Time | Interviewer says or does | Look for |
|---|---|---|
| 0:00 | Read the one-line prompt. Answer clarifying questions briefly; invent reasonable numbers if asked. | Does the candidate ask about scale, consistency and the critical user flow before drawing? |
| 0:07 | If no estimates yet: "Roughly how much traffic and data are we talking about?" | QPS, storage, read/write ratio, and a conclusion drawn from them |
| 0:12 | "Can you walk me through the API and the main data model?" | Clear entities, keys that match access patterns |
| 0:18 | Let them draw. Ask "what happens when a user does X?" for the main flow. | Request path end to end, every box justified |
| 0:30 | Push on the hidden focus from the table, e.g. "The payment provider times out. What do you do?" | Trade-offs named, failure handled, no hand-waving |
| 0:40 | "Traffic grows 10× overnight. What breaks first?" | Identifies the real bottleneck, not "add more servers" |
| 0:47 | "How would you know this is healthy in production?" | SLOs, key metrics, alerts, tracing |
| 0:52 | "Anything you would change in your design?" | Self-critique |
| 0:55 | Stop. Give feedback with the rubric below. | |

## Rubric (score 1 to 4 each)

| Dimension | 1 | 4 |
|---|---|---|
| Requirements and scope | Starts drawing immediately | Prioritised requirements, explicit non-goals, numbers that drive decisions |
| High-level design | Boxes without purpose | Every component justified, clean data flow |
| Deep dive | Generic statements | Correct mechanics, alternatives compared with numbers |
| Failure and scale | Ignored until asked, then vague | Raises failure modes unprompted, designs for them |
| Communication | Interviewer has to drag it out | Thinks out loud, checks in, manages time |

SDE2 bar: mostly 3s. SDE3 bar: 3s and 4s, with clear leadership of the conversation and trade-offs you would defend in a design review.

## After the mock

1. Write the three things the interviewer pushed on that you were weakest on.
2. Read the matching case study and the [system design revision sheet](#rev-system-design).
3. Add any question you could not answer to your notes, then use the [question drill](#drill) on the System design area.
