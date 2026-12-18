# Retrieval-augmented generation (RAG)

RAG answers questions from your own data: retrieve relevant passages, put them in the prompt, and ask the model to answer only from them with citations. In interviews, the quality of a RAG design is decided by **retrieval** (chunking, hybrid search, reranking) and **evaluation**, not by the generation call. The code below runs end to end without any external service.

## Architecture

```mermaid
flowchart LR
  subgraph Ingest[Offline ingestion]
    D[Documents] --> P[Parse and clean]
    P --> C[Chunk with overlap and metadata]
    C --> E[Embed]
    E --> V[(Vector index)]
    C --> K[(Keyword index: BM25)]
  end
  subgraph Query[Online query]
    Q[Question] --> QR[Rewrite or expand query]
    QR --> VS[Vector search]
    QR --> KS[Keyword search]
    VS --> F[Fuse: RRF]
    KS --> F
    F --> RR[Rerank top 50]
    RR --> PB[Build prompt with numbered sources]
    PB --> LLM[LLM answer with citations]
    LLM --> G[Guardrails: citation check, refusal if unsupported]
  end
  V --> VS
  K --> KS
```

## Chunking

Chunks that are too large dilute relevance and waste context; too small and they lose meaning. Start with ~200–500 tokens, split on structure (headings, paragraphs, sentences), overlap 10–20%, and attach **metadata** (source, section, date, access control) for filtering and citations.

```python
def chunk(text: str, max_words: int = 60, overlap: int = 15) -> list[str]:
    """Sentence-aware chunking with overlap so facts split across a boundary appear whole in one chunk."""
    sentences = re.split(r"(?<=[.!?])\s+", text.strip())
    chunks, cur = [], []
    for s in sentences:
        words = s.split()
        if cur and len(cur) + len(words) > max_words:
            chunks.append(" ".join(cur))
            cur = cur[-overlap:]                                   # carry the tail into the next chunk
        cur.extend(words)
    if cur:
        chunks.append(" ".join(cur))
    return chunks
```

## Dense and sparse retrieval

Dense embeddings capture meaning ("protect slow startup" ≈ "startup probe"); BM25 captures exact terms (error codes, product names, ids). The embedder below is a hashed TF-IDF stand-in so the demo runs offline; in production you call an embedding model, and everything downstream is the same.

```python
TOKEN = re.compile(r"[a-z0-9]+")
def tokens(text: str) -> list[str]:
    return TOKEN.findall(text.lower())

class HashingEmbedder:
    """Stand-in for a neural embedding model: hashed unigrams and bigrams weighted by IDF, L2-normalised.
    Real systems call an embedding model; the retrieval maths downstream is identical."""
    def __init__(self, dim: int = 512):
        self.dim, self.idf = dim, {}
    def fit(self, docs: list[str]) -> "HashingEmbedder":
        df = Counter(t for d in docs for t in set(self._features(d)))
        n = len(docs)
        self.idf = {t: math.log((n + 1) / (c + 1)) + 1 for t, c in df.items()}
        return self
    def _features(self, text: str) -> list[str]:
        ts = tokens(text)
        return ts + [a + "_" + b for a, b in zip(ts, ts[1:])]
    def embed(self, text: str) -> np.ndarray:
        v = np.zeros(self.dim)
        for f, c in Counter(self._features(text)).items():
            h = hash(f) % self.dim                                  # PYTHONHASHSEED fixed in main for determinism
            v[h] += c * self.idf.get(f, 1.0)
        n = np.linalg.norm(v)
        return v / n if n else v
```

```python
class BM25:
    """Okapi BM25: term-frequency saturation (k1) and length normalisation (b). What Elasticsearch scores with."""
    def __init__(self, docs: list[str], k1: float = 1.2, b: float = 0.75):
        self.docs = [tokens(d) for d in docs]
        self.k1, self.b = k1, b
        self.avg = sum(map(len, self.docs)) / len(self.docs)
        df = Counter(t for d in self.docs for t in set(d))
        n = len(self.docs)
        self.idf = {t: math.log(1 + (n - c + 0.5) / (c + 0.5)) for t, c in df.items()}
    def scores(self, query: str) -> list[float]:
        q = tokens(query)
        out = []
        for d in self.docs:
            tf = Counter(d); s = 0.0
            for t in q:
                if t in tf:
                    s += self.idf[t] * tf[t] * (self.k1 + 1) / (tf[t] + self.k1 * (1 - self.b + self.b * len(d) / self.avg))
            out.append(s)
        return out
```

## Hybrid retrieval with reciprocal rank fusion

RRF merges rankings without calibrating different score scales: each document gets the sum of 1 / (k + rank) across lists. Hybrid retrieval is the default recommendation for production RAG.

```python
def rank(scores) -> list[int]:
    return sorted(range(len(scores)), key=lambda i: -scores[i])

def rrf(rankings: list[list[int]], k: int = 60) -> list[int]:
    """Reciprocal rank fusion: combine rankings without calibrating their score scales."""
    fused = defaultdict(float)
    for r in rankings:
        for pos, doc in enumerate(r):
            fused[doc] += 1.0 / (k + pos + 1)
    return sorted(fused, key=lambda d: -fused[d])
```

Then **rerank** the top 20–100 candidates with a cross-encoder or an LLM-based reranker: slower per pair but much more precise, applied only to a short list.

## Building the prompt

```python
def build_prompt(question: str, chunks: list[tuple[str, str]], max_chars: int) -> str:
    """Grounded prompt: numbered sources, an instruction to cite and to admit missing information."""
    parts, used = [], 0
    for i, (src, text) in enumerate(chunks, 1):
        block = f"[{i}] ({src}) {text}"
        if used + len(block) > max_chars:
            break
        parts.append(block); used += len(block)
    sources = "\n".join(parts)
    return ("Answer the question using only the sources below. Cite sources like [1]. "
            "If the sources do not contain the answer, say you don't know.\n\n"
            f"<sources>\n{sources}\n</sources>\n\nQuestion: {question}")
```

## Evaluating RAG

Measure retrieval and generation separately; most failures are retrieval failures.

| Layer | Metric | How |
|---|---|---|
| Retrieval | Recall@k, MRR, nDCG | Labelled question → relevant chunk ids |
| Generation | Faithfulness (claims supported by sources), answer correctness, citation validity | LLM-as-judge with a rubric, spot-checked by humans; exact checks where possible |
| System | Latency, cost per answer, "I don't know" rate, user feedback | Production telemetry |

```python
def recall_at_k(results: list[list[int]], relevant: list[set[int]], k: int) -> float:
    return sum(len(set(r[:k]) & rel) / len(rel) for r, rel in zip(results, relevant)) / len(results)

def mrr(results: list[list[int]], relevant: list[set[int]]) -> float:
    total = 0.0
    for r, rel in zip(results, relevant):
        total += next((1 / (i + 1) for i, d in enumerate(r) if d in rel), 0.0)
    return total / len(results)

def check_citations(answer: str, n_sources: int) -> bool:
    """Cheap guardrail: every cited [n] must exist, and at least one citation must be present."""
    cited = [int(x) for x in re.findall(r"\[(\d+)\]", answer)]
    return bool(cited) and all(1 <= c <= n_sources for c in cited)
```

## Production concerns

- **Freshness:** incremental ingestion from CDC or change events; delete chunks when sources are deleted.
- **Access control:** filter by the user's permissions at retrieval time (metadata filters), never after generation.
- **Multi-tenancy:** namespace or partition per tenant.
- **Caching:** cache embeddings of unchanged chunks; cache answers for frequent questions; cache the stable system prompt.
- **Long documents and tables:** parse structure (headings, tables) instead of flattening; consider per-section summaries as extra retrievable units.
- **When not to use RAG:** small, stable knowledge fits in the prompt with caching; structured questions go to SQL via tools; tasks needing reasoning over whole corpora need different pipelines (map-reduce summarisation).

## Quick check

:::q[mid] Users say the bot "doesn't know" things that are in the docs. How do you debug?
Check retrieval first: for failing questions, are the right chunks in the top k? If not: chunking split the answer, the query uses different words (add BM25 or query rewriting), metadata filters excluded it, or the document was not ingested. If retrieval is right, check the prompt (context truncated, instructions too strict) and the model's answer.
:::

:::q[senior] Design RAG over 10M internal documents with per-user permissions.
Ingestion pipeline from source systems (CDC or crawlers) → parse → chunk with metadata including ACL groups → embed in batches → vector index sharded by tenant or corpus (with HNSW) plus a BM25 index (Elasticsearch/OpenSearch can host both). Query: rewrite, hybrid retrieval with an ACL filter on the user's groups, RRF, rerank top 50, prompt with top 8 and citations, answer, citation check. Evals on a labelled set per domain; monitoring of no-answer rate and feedback. Re-embedding strategy when the embedding model changes (dual index, backfill).
:::

:::note Tested
Source: `code/ai/rag_demo.py` (Python 3 with NumPy). Tests check chunk overlap, hybrid top-1 accuracy on a small corpus, RRF, prompt structure and citation checks.
:::
