# Mock 3: experience and deep-dive round

The round where SDE3 candidates are often levelled: a hiring manager or senior engineer picks a project you led and digs until you hit the edge of your knowledge. Mixed in are Java, Spring and AI questions tied to that project, plus behavioural questions.

## Prepare two project stories

For each, write one page and practise it in 3 minutes, then expand on demand:

1. **Context:** the business problem and why it mattered (numbers if you have them).
2. **Your role:** what you owned and decided, not what the team did.
3. **Architecture:** draw it in under 2 minutes.
4. **The hardest technical problem** and the options you considered.
5. **What went wrong** and what you changed afterwards.
6. **Results:** latency, cost, incidents, adoption, revenue.
7. **What you would do differently now.**

## Interviewer script (45 minutes)

| Time | Ask | Look for |
|---|---|---|
| 0:00 | "Tell me about a system you designed or significantly changed." | Clear structure, ownership, impact |
| 0:05 | "Draw the architecture." Then pick any box: "Why this and not X?" | Real trade-offs, alternatives considered |
| 0:12 | Go two levels deeper on one component. If it uses Kafka: "What happens if a consumer crashes mid-batch?" If Postgres: "What isolation level and why?" If Spring: "How are transactions handled across these calls?" | Knowledge of internals, not just configuration |
| 0:20 | "What was the worst production incident on this system?" | Calm debugging story, root cause, prevention |
| 0:27 | Java or Spring deep dive tied to the story: thread pools, GC, `@Transactional` pitfalls, connection pools | Answers from the [Java and Spring sheet](#rev-java-spring) with real examples |
| 0:33 | "If you had to add an AI feature to this product, what and how?" | Sensible use case, retrieval or tools, evaluation, cost; or a reason not to |
| 0:38 | Behavioural: "Tell me about a disagreement on a technical decision." | Respect, data over opinion, outcome |
| 0:43 | "What questions do you have for us?" | Thoughtful questions about the team's problems |

## Behavioural questions to prepare (STAR, 2 minutes each)

- A time you disagreed with a senior engineer or manager.
- A time you mentored someone or raised the bar for the team.
- A project that failed or slipped. What did you learn?
- A time you simplified something complex.
- A decision you made with incomplete data.
- A time you pushed back on scope or a deadline.
- How you handle on-call and production incidents.

## Rubric

| Dimension | What a strong SDE3 answer shows |
|---|---|
| Ownership | "I decided", "I proposed", with the reasoning |
| Depth | Can go three levels down on their own system |
| Judgement | Knows what they would change, and why |
| Impact | Numbers, not adjectives |
| Influence | Brought others along: docs, reviews, mentoring |
