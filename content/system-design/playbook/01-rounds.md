# Design rounds at SDE2 and SDE3

Design rounds test whether you can turn a vague problem into a system that works and explain the trade-offs as you go. At SDE2 the focus is clean, working object models and a sensible architecture. At SDE3 it shifts to scale, failure handling and leading the discussion.

:::tip The one-line version
SDE2: "Can they build it well?" SDE3: "Can they make the big calls and defend them?"
:::

## A typical loop

Loops differ by company, but most MNC and product-company loops for these levels look like this:

| Round | Length | What happens | Weight at SDE2 | Weight at SDE3 |
|---|---|---|---|---|
| DSA / problem solving | 45 to 60 min, 1 or 2 rounds | One or two coding problems, optimal solution, clean code | High | Medium to high |
| LLD or machine coding | 60 to 120 min | Model a system in classes; machine coding means running code in your IDE | High | Medium |
| AI-assisted coding (some companies) | About 60 min | Work in a small multi-file codebase with an AI assistant: understand it, fix or extend it, verify the result | Medium to high | Medium to high |
| HLD | 45 to 60 min | Architecture of a large system, scale and trade-offs | Medium (often lighter) | High, often decisive |
| Hiring manager / behavioural | 45 to 60 min | Past projects, ownership, conflict, impact | Medium | High |

Some companies merge LLD and HLD into one "system design" round and let you steer; ask the recruiter which format to expect.

:::note AI-assisted coding rounds
Candidate guides report that Meta has been replacing one of its two coding rounds with an AI-assisted one, and that Google has tried a similar format. Not every candidate gets it, and details change often, so ask your recruiter. You are judged on how you direct and check the assistant, not on how much it writes: read the code first, state your plan, ask for small pieces, run tests, and explain every line you keep. Practise DSA without AI as before, because the classic round has not gone away.
:::

## LLD vs machine coding vs HLD

| | LLD (whiteboard) | Machine coding | HLD |
|---|---|---|---|
| Output | Class diagram, key methods, some code | A working program, often with a demo run | Boxes and arrows, APIs, data model, scaling plan |
| Judged on | OOP, SOLID, patterns, extensibility | Correctness, structure, readability, finishing in time | Requirements, estimates, trade-offs, bottlenecks, failure handling |
| Typical prompts | Parking lot, elevator, Splitwise, LRU cache | Same prompts, with in-memory storage and a driver class | URL shortener, chat, news feed, payments |
| Languages | Any; Java is natural for you | Your IDE, your language | Language-agnostic |

## What interviewers score

Most companies use a rubric close to this. Each dimension is graded separately, so a weak area can be offset but not ignored.

1. **Problem scoping:** asks the right questions, states assumptions, separates functional from non-functional requirements.
2. **Design quality:** sensible components or classes with clear responsibilities; data model that fits the access patterns.
3. **Trade-offs:** names at least two options for each big decision and picks one with a reason.
4. **Depth:** can go deep on at least one or two parts when pushed (how the cache invalidates, how the lock works).
5. **Scale and reliability (HLD):** bottlenecks, replication, partitioning, failure modes, monitoring.
6. **Code quality (LLD and machine coding):** naming, small methods, interfaces where change is likely, no god classes.
7. **Communication:** drives the conversation, checks in with the interviewer, adapts to hints.

## How expectations change with level

| Behaviour | SDE2 bar | SDE3 bar |
|---|---|---|
| Requirements | Asks good questions when prompted | Drives scoping, proposes what to leave out |
| Architecture | A working design for the stated scale | Designs for growth, multi-region, cost |
| Trade-offs | Knows the standard trade-offs | Picks among them with data and context |
| Deep dives | Goes deep where the interviewer points | Picks the risky parts and goes there unprompted |
| Failure handling | Mentions retries and replication | Walks through specific failure scenarios and recovery |
| Operations | Knows monitoring exists | Defines SLOs, alerts, rollout and migration plans |

## Where to spend your prep time

For your target (SDE2/3, 5 years, Java and Spring):

- **LLD and machine coding** are the most "learnable" rounds: a dozen problems practised end to end covers most prompts. They come first in the schedule.
- **HLD** needs the fundamentals and components to be solid; case studies then become combinations of known parts.
- **Behavioural** stories should come from your own projects: prepare 6 to 8 stories (impact, conflict, failure, ownership, ambiguity, mentoring) using the STAR shape.

## Quick check

:::q[basic] What is the difference between an LLD round and a machine coding round?
Both model a system in classes. LLD is discussed on a whiteboard or doc, with a class diagram and key code. Machine coding requires a working, runnable program in your IDE within a fixed time (often 90 minutes), usually with in-memory storage and a driver that demos the flows. Machine coding weighs correctness, completeness and code structure more heavily.
:::

:::q[mid] In an AI-assisted coding round, what are interviewers looking for?
That you stay in charge. Understand the existing code and the requirement before prompting, break the work into small steps, and give the assistant precise context. Then review its output as you would a pull request: check edge cases and complexity, run the tests, add missing ones, and reject what you cannot explain. Pasting a large generated solution and hoping it passes is the common way to fail.
:::

:::q[mid] What separates an SDE3 HLD answer from an SDE2 one?
The SDE3 candidate drives: they scope the problem, pick the two or three risky parts and go deep without being asked, discuss specific failure scenarios and how the system recovers, and cover operational concerns such as SLOs, migrations and cost. An SDE2 answer can be correct and complete but more interviewer-led.
:::
