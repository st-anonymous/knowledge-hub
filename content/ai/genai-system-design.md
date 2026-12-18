# GenAI system design: a support assistant

This page works one design end to end in the shape of a 45-minute round: **"Design an AI assistant that answers customer support questions from our help centre and account data, and can take simple actions like cancelling an order."** The same skeleton fits "add AI search to our docs", "summarise tickets" or "a coding assistant for our internal APIs".

:::tip What makes the answer senior
Treat the model as one unreliable component in a normal distributed system. Spend the time on retrieval quality, permissions, evaluation, cost and failure handling, not on prompt wording.
:::

## 1. Requirements

| Functional | Non-functional |
|---|---|
| Answer questions grounded in help articles, with citations | p95 first token < 1.5 s, full answer < 8 s |
| Use the signed-in user's orders and plan | No answer may leak another customer's data |
| Actions: cancel order, resend invoice, with confirmation | Hallucinated policy is worse than "I don't know" |
| Hand off to a human with a summary | 50k conversations a day, about 6 turns each |
| Multilingual (top 5 languages) | Cost budget: a few cents per resolved conversation |

Clarify early: which actions, who approves them, and what counts as success (deflection without escalation, measured by CSAT and repeat contacts).

## 2. Estimates

- 50k conversations × 6 turns = 300k model calls a day, about 3.5 per second average, peak maybe 15.
- Prompt per turn: system and tools 3k tokens (cacheable), retrieved context 4k, history 2k, so about 9k in and 400 out.
- Prompt caching on the stable prefix cuts the repeated 3k substantially, and a smaller model for routing and classification cuts the rest. Estimate cost per conversation, not per call, and compare it with the cost of a human-handled ticket.

## 3. Architecture

```mermaid
flowchart LR
  U[User] --> GW[API gateway: auth, rate limit]
  GW --> ORC[Assistant service]
  ORC --> MOD[Input checks: PII, abuse, injection heuristics]
  ORC --> RT[Router: intent and language]
  RT --> RET[Retrieval service]
  RET --> VEC[(Vector index)]
  RET --> BM[(Keyword index)]
  ORC --> TOOLS[Tool gateway]
  TOOLS --> ORD[Orders API, user-scoped token]
  TOOLS --> INV[Billing API]
  ORC --> LLM[LLM provider, with fallback]
  ORC --> OUT[Output checks: citations, policy, PII]
  OUT --> U
  ORC --> TR[(Traces and feedback)]
  TR --> EV[Offline evals and labelling]
  ING[Help centre CMS] -->|on publish| PIPE[Ingestion: chunk, embed, index]
  PIPE --> VEC
  PIPE --> BM
```

### Request path

1. Gateway authenticates the user; the assistant service gets a **user-scoped** token for tools. The model never sees credentials.
2. Router (small model or classifier) picks intent: FAQ, account question, action, or handoff. Clear-cut cases skip the big model entirely.
3. Retrieval: [hybrid search](#ai-rag-page) over help articles filtered by language and product, rerank, keep the top 5 chunks.
4. The main model gets the system prompt, tools, retrieved chunks as numbered sources, and the trimmed history. It answers or calls a tool through the tool gateway.
5. Output checks: citations point to retrieved sources, no PII from other users, no policy claims without a source. Fail closed into "let me connect you to an agent".
6. Stream tokens to the user; log the full trace with prompt version and retrieval ids.

### Actions

Tools run through a gateway that enforces the user's permissions and idempotency keys. "Cancel order" is a two-step flow: the model proposes, the UI shows a confirmation with the exact order, and only the user's click executes. See [agents](#ai-agents-page) for the permission model.

### Ingestion

Help-centre publish events trigger re-chunking and re-embedding of only the changed article. Keep `doc_id`, version, language and product as metadata for filtering and for deleting stale chunks. A nightly job reconciles the index with the CMS.

## 4. Deep dives

### Quality and evaluation

An [eval set](#ai-eval-page) of real questions per intent and language, with gold articles and expected answers. Track retrieval recall@5 separately from answer faithfulness. Gate prompt and model changes on the set, then canary with online metrics: escalation rate, thumbs down, repeat contact within 7 days.

### Prompt injection and data isolation

Retrieved text and user messages are untrusted. Tools are scoped to the user, so an injection can at worst act as that user. No tool can send data to arbitrary destinations. Tool results are marked as data. Log and alert on output checks that fire.

### Latency

Stream; run retrieval and account lookups in parallel; cache the system prompt prefix; keep context small with reranking; use a smaller model for routing. Precompute answers for the top 100 questions and serve them from cache when the router is confident.

### Reliability

The provider is an external dependency: timeouts, retries with backoff on retryable errors only, a circuit breaker, and a fallback model or provider. When everything fails, degrade to search results plus "contact support", never an error page.

### Cost

Cost per resolved conversation is the metric. Levers: caching, routing easy intents to a small model or to precomputed answers, trimming history, capping turns, batch processing for offline work like ticket summaries.

## Follow-up questions

:::q[senior] How would you stop the assistant from inventing a refund policy?
Ground answers in retrieved sources with mandatory citations, instruct it to say it does not know when sources do not cover the question, check citations in code, and include "not in the corpus" questions in the eval set so refusals are measured. For policy-critical intents, return the article excerpt verbatim instead of generating.
:::

:::q[senior] Fine-tuning or RAG for this use case?
RAG: the knowledge changes weekly, answers need citations, and access depends on the user. Fine-tuning helps with format, tone or a narrow classification task, not with keeping facts fresh. Many systems use both: RAG for facts, a tuned small model for routing.
:::

:::q[senior] How do you roll out a new model version safely?
Run the offline eval with slice gates, shadow traffic to compare outputs, then a canary by percentage with online metrics and automatic rollback. Pin model versions explicitly so the provider's updates do not change behaviour silently.
:::

:::q[mid] How do you handle a 30-turn conversation?
Keep the last few turns verbatim, summarise earlier ones into a running summary, and keep structured state (order id in discussion, language, intent) outside the transcript. Re-retrieve per turn using the summary plus the latest question.
:::

:::q[senior] Where would you not use an LLM in this system?
Authentication, authorisation, money movement, and anything that must be exact and auditable. Also simple deterministic lookups ("what is my order status") where an API call and a template are faster, cheaper and never wrong.
:::
