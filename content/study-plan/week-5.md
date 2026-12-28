# Week 5: 18 to 24 Jan

**Goal for the week:** run and debug a service on Kubernetes in interview language, place the API gateway correctly in any design, finish the LLD case studies, and finish the graph algorithms you need for interviews.

Budget: about 15 hours.

## Components (about 6 hours)

1. **Kubernetes (4 hours):** [architecture and the control loop](#k8s-architecture), [running a service well](#k8s-workloads), then the [question bank](#k8s-questions). Focus on probes, resources and rollouts; those produce the scenario questions.
2. **API gateway (2 hours):** [gateway, edge and load balancers](#gateway-page). Re-read [Load balancing](#fund-load-balancing) alongside it.

:::tip Practise the incident stories
Say each out loud in under two minutes: "CrashLoopBackOff after a deploy", "errors during every rolling update", "p99 spikes with low CPU usage", "the gateway slows down when one service is slow". Each has a crisp root cause and fix on these pages.
:::

## LLD case studies (about 4.5 hours)

| Case study | What it trains |
|---|---|
| [Logging framework](#lld-logger) | Decorator and Strategy, bounded async queues, drop policies |
| [Notification service](#lld-notification) | Extension points, transient vs permanent errors, backoff with jitter, idempotency |
| [Snake and ladder](#lld-snake-ladder) | Game modelling, injectable dice, testable turn logic |

Timed drills: notification service in 60 minutes, including the retry tests with an injected sleeper, and snake and ladder in 75 minutes with tests that inject the dice. Use records and a sealed hierarchy from week 1 where they fit.

## DSA in C++ (about 4 hours)

1. [Shortest paths](#dsa-paths-page): solve 6 from the list, including 787, 1631 and 1368.
2. [Union-find](#dsa-union-find-page): solve 6 from the list, including 721, 305 and 399.
3. Revisit 2 graph problems from week 4.
4. Optional, about 1.5 hours: [Advanced graphs](#dsa-adv-graphs-page). Solve 1192 and 332.

## Self-check

- What happens, step by step, after `kubectl apply` of a Deployment?
- Liveness vs readiness: what goes wrong if readiness checks the database?
- Why do requests fail during rollouts, and what four things fix it?
- Gateway vs service mesh: what does each own?
- How does the notification service tell a transient error from a permanent one, and what does each trigger?
- Why does Dijkstra fail for "at most k stops", and what do you use instead?

## Coming next week

Elasticsearch and Cassandra in depth, and DSA moves to backtracking and tries. A lighter week to consolidate before Spring and HLD case studies start.
