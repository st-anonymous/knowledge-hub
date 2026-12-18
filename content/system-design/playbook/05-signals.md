# Signals, mistakes and phrasing

Interviewers write down specific behaviours, not overall impressions. This page lists what tends to get written down, good and bad.

## Strong signals

- **Clarifies before designing** and writes the agreed scope where both of you can see it.
- **Numbers drive choices:** "At 20,000 reads per second we need a cache; writes are low enough for one primary."
- **Options, then a decision:** "We could fan out on write or on read. Write gives fast reads but celebrities explode it, so hybrid: write for normal users, read for accounts over 100k followers."
- **Names failure modes unprompted:** what happens when the cache is cold, a consumer lags, a region is lost.
- **Simple first, then evolves:** starts with one service and database, then splits where load or ownership requires.
- **Checks in:** "I'd like to go deep on the ID generator next, unless you'd rather see the analytics path."
- **In LLD, code reads well:** small classes, clear names, interfaces only where change is likely.

## Common mistakes

| Mistake | Better |
|---|---|
| Jumping to boxes in the first minute | Five minutes of requirements and estimates |
| Naming products instead of reasons ("use Kafka") | Say what you need ("a durable, replayable log, ordered per user"), then name a product |
| Microservices for everything | One service until there is a reason to split |
| No numbers | Two or three estimates that change decisions |
| Hand-waving "it scales horizontally" | Say what is partitioned, by which key, and what happens to hot keys |
| Ignoring consistency | Say which data needs strong consistency and which can be eventual |
| Running out of time before deep dives | Timebox each step; watch the clock |
| LLD: one huge class with switch statements | Entities, services and strategies |
| Machine coding: perfect design, nothing runs | One working flow early, then extend |
| Arguing with a hint | Treat hints as direction; acknowledge and adapt |

## Useful phrasing

- **Stating an assumption:** "I'll assume X; tell me if your scenario differs."
- **Comparing options:** "Option A is simpler and fine up to about N; option B costs more complexity but handles M. Given our numbers, A."
- **Admitting a gap:** "I haven't used that in production. Reasoning from how it works, I'd expect..."
- **Driving:** "The riskiest part is the matching service. Let me go deep there."
- **Wrapping up:** "To summarise: three services, Postgres for the ledger, Kafka between them; main trade-off is eventual consistency on balances shown in the app."

## Before the round

- Know your 10 building blocks well enough to explain their internals (see the component pages).
- Practise drawing quickly in the tool the company uses (Excalidraw, a shared doc, a whiteboard).
- For machine coding, have your IDE set up with a project template, JUnit, and Java 21.
- Practise out loud. Most mistakes come from silence, not from lack of knowledge.

## Quick check

:::q[basic] The interviewer asks "why Kafka?" What makes a good answer?
State the need first: durable buffering of events, multiple independent consumers, replay, ordering per key, high throughput. Then why Kafka fits those better than the alternatives (a simple queue lacks replay and multi-consumer fan-out; a database table as a queue won't sustain the throughput), and what it costs (operational complexity, at-least-once delivery that needs idempotent consumers).
:::
