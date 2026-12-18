# Week 10: 22 to 28 Feb

**Goal for the week:** get the AI track to the level where you can design and defend a retrieval-augmented feature in an interview, add two classic HLDs that are really about caching and read paths, and close the last DSA topics.

Budget: about 16 hours. The AI pages are written for an engineer who builds on top of LLMs, not one who trains them. Every code sample runs with plain Python and numpy, so you can change it and watch what happens.

## AI in Python (about 7 hours)

1. [LLM basics for engineers](#ai-llm-page): tokens, context windows, sampling, cost and latency budgets. Run the BPE and sampling code and change the temperature yourself.
2. [Prompting and structured output](#ai-prompting-page): prompt templates, schema validation, retry with feedback, prompt injection.
3. [RAG end to end](#ai-rag-page): chunking, embeddings, BM25, hybrid ranking, grounding, retrieval evals. This is the most likely AI design question.
4. [Vector databases](#ai-vector-page): flat vs IVF vs HNSW, recall vs latency, filtering, when Postgres with pgvector is enough.

:::tip How AI shows up in SDE2/SDE3 loops
Usually not as a separate round. Expect "how would you add a search assistant to this product?" inside a system design round, or a project deep dive on an LLM feature you shipped. Prepare one story where you measured quality, not just shipped a prompt.
:::

## HLD (about 4 hours)

| Case study | What it trains |
|---|---|
| [Distributed cache](#hld-distributed-cache) | Consistent hashing, replication, eviction, hot keys, cache stampede |
| [Search autocomplete](#hld-autocomplete) | Trie with top-k at nodes, offline aggregation, edge caching, freshness |

## DSA in C++ (about 5 hours)

1. [Bit manipulation and math](#dsa-bits-page): XOR tricks, submasks, modular arithmetic, reservoir sampling.
2. [Linked lists](#dsa-lists-page): dummy head, fast/slow, reversal. Solve 25, 142, 143 and 148 without looking.
3. Timed mixed set: 4 problems from the [recognition guide](#dsa-recognition), 25 minutes each.

## Self-check

- Why is a 100k-token context not a replacement for retrieval?
- What does temperature 0 guarantee, and what does it not?
- How do you stop a model's output from breaking your JSON parser in production?
- Your RAG answers are wrong. How do you tell a retrieval failure from a generation failure?
- Why does IVF recall drop at low `nprobe`, and what do you trade to get it back?
- How does a cache cluster rebalance when a node joins, and what happens to hit rate?
- Prove that Floyd's algorithm finds the start of the cycle.

## Coming next week

AI agents and evaluation, a GenAI system design walkthrough, the web crawler and ticket booking HLDs, and one-page revision sheets for every track.
