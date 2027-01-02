# Revision: AI for engineers

| Topic | Remember |
|---|---|
| [LLM basics](#ai-llm-page) | Tokens not words; cost and latency scale with input and output tokens; output tokens dominate latency; context is finite and attention degrades with length |
| [Prompting](#ai-prompting-page) | Clear task, context, examples, output schema; validate structured output and retry with the error; prompts are versioned code |
| [RAG](#ai-rag-page) | Chunk with overlap and metadata; hybrid (BM25 plus vectors) with RRF; rerank; cite sources; evaluate retrieval and generation separately |
| [Vector databases](#ai-vector-page) | Exact search is O(n); IVF and HNSW trade recall for speed; filtered search is the hard part; pgvector is enough for millions of vectors |
| [Agents](#ai-agents-page) | Model chooses steps, code owns tools, validation, permissions, budgets and stop conditions; errors go back as data |
| [LangChain and LangGraph](#ai-langgraph-page) | LangChain is components, LangGraph is the stateful runtime; reducers merge updates; checkpoints per thread; `interrupt()` for approvals; nodes replay from the first line, so make side effects idempotent |
| [MCP](#ai-mcp-page) | An API whose caller is a model; tools, resources, prompts; stdio local, Streamable HTTP remote; stateless since July 2026; never pass tokens through |
| [Evaluation](#ai-eval-page) | Real cases with slices; code graders first, calibrated LLM judges second; confidence intervals; gate on slices |
| [GenAI system design](#ai-system-design-page) | Treat the model as an unreliable dependency: scoped tools, output checks, fallbacks, cost per resolved task |

## Phrases that signal seniority

- "Before tuning the prompt, I would build an eval set from production cases."
- "The model proposes; deterministic code enforces permissions."
- "Retrieved text and user input are untrusted data."
- "I measure cost per completed task, not per request."
- "If you can write the steps down, it is a workflow, not an agent."
- "Fine-tuning changes behaviour; retrieval changes knowledge."
