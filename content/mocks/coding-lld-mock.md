# Mock 2: coding and LLD rounds

Two rounds back to back, as many MNC loops do: a 45-minute DSA round in C++ and a 60-minute machine-coding or LLD round in Java.

## Part A: DSA round (45 minutes)

Pick two problems you have not solved, one medium and one medium-hard, from different patterns. Suggested pairs:

| Pair | Problem 1 | Problem 2 |
|---|---|---|
| 1 | LC 1011 Capacity to ship packages | LC 1293 Shortest path with obstacle elimination |
| 2 | LC 621 Task scheduler | LC 1235 Maximum profit in job scheduling |
| 3 | LC 380 Insert delete getRandom O(1) | LC 1631 Path with minimum effort |
| 4 | LC 146 LRU cache | LC 2402 Meeting rooms III |
| 5 | LC 438 Find all anagrams | LC 4 Median of two sorted arrays |

### Interviewer script

| Time | Do | Look for |
|---|---|---|
| 0:00 | Paste problem 1. | Restates, asks about constraints and edge cases |
| 0:03 | If they code immediately: "What is your approach and its complexity?" | Brute force first, then the pattern, with complexity |
| 0:08 | Let them code. Stay quiet unless stuck for 3 minutes, then give a small hint. | Clean C++, sensible names, no overflow |
| 0:18 | "Walk me through it with this input." Give an edge case. | Dry run, finds own bugs |
| 0:22 | Problem 2, same flow. | |
| 0:42 | "What would you change for a stream of inputs, or 100× the data?" | Extends thinking beyond the problem |

Rubric: problem solving, code quality, testing, communication, speed. Both solved with clean code and tests is a strong hire; one solved fully plus a correct approach for the second is the usual pass line.

## Part B: LLD / machine coding (60 minutes)

Pick a prompt you have **not** studied: 

| Prompt | Twist the interviewer adds at minute 35 |
|---|---|
| Library management system | Reservations with a waitlist and expiry |
| Food delivery order lifecycle | Cancel allowed only before the restaurant accepts; refunds |
| In-memory key-value store with TTL | Thread-safe, plus snapshots |
| Meeting room booking | Recurring meetings and conflicts |
| Chess game | Undo and move validation |

### Interviewer script

| Time | Do | Look for |
|---|---|---|
| 0:00 | Read the prompt. | Clarifies scope; lists core use cases |
| 0:05 | "What are the main classes and their responsibilities?" | Entities, relationships, a class diagram or list |
| 0:15 | "Start coding the core flow." | Interfaces before implementations, small classes, patterns only where they help |
| 0:35 | Add the twist. | Does the design absorb it without rewrites? Open-closed in practice |
| 0:45 | "Two users do this at the same time. What happens?" | Identifies shared state, chooses locks or atomic operations, explains granularity |
| 0:55 | "How would you test this?" | Unit tests for rules, a concurrency test |

Compare afterwards with the closest studied design: [parking lot](#parking-requirements), [movie booking](#lld-movie-booking), [LRU](#lld-lru), [elevator](#lld-elevator), [Splitwise](#lld-splitwise), [vending machine](#lld-vending).

## Common ways to lose these rounds

- Coding before agreeing on the approach.
- Silent debugging for minutes at a time.
- Patterns named for show ("I'll use the abstract factory") without a reason.
- No word about thread safety in an LLD with shared state.
- Never running a test case by hand.
