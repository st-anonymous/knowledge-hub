# Vector databases and approximate nearest neighbour search

A vector database stores embeddings and answers "find the k most similar vectors" fast, usually combined with metadata filters. Interview questions focus on **how ANN indexes trade recall for speed**, filtering, scaling and when you need a dedicated vector DB at all.

## Similarity

Cosine similarity (dot product on normalised vectors) is the usual choice for text embeddings. Exact search is a matrix multiply over all vectors: perfectly fine up to roughly a million vectors with a GPU or SIMD, too slow beyond that at high QPS.

## ANN index families

| Index | Idea | Trade-offs |
|---|---|---|
| **IVF** (inverted file) | Cluster vectors with k-means; search only the nprobe closest clusters | Fast to build; recall depends on nprobe; needs training data |
| **HNSW** | Multi-layer proximity graph; greedy search from coarse to fine layers | Best recall/latency for in-memory; high memory; slower inserts; deletes are tombstones |
| **PQ** (product quantisation) | Compress vectors into short codes | 10–50× less memory; lower accuracy; often combined (IVF-PQ) |
| DiskANN / SPANN | Graph or cluster index on SSD | Billion-scale on one machine with SSD reads |

The IVF index below shows the core trade-off: probing more clusters raises recall and cost; probing all clusters is exact search.

```python
class IVFIndex:
    """Inverted-file ANN index: k-means clusters; a query scans only the nprobe nearest clusters.
    Trades recall for speed exactly like FAISS IVF or pgvector ivfflat."""
    def __init__(self, vectors: np.ndarray, nlist: int, seed: int = 0, iters: int = 15):
        rng = np.random.default_rng(seed)
        self.vectors = vectors
        self.centroids = vectors[rng.choice(len(vectors), nlist, replace=False)].copy()
        for _ in range(iters):                                      # Lloyd's k-means on cosine similarity
            assign = np.argmax(vectors @ self.centroids.T, axis=1)
            for c in range(nlist):
                members = vectors[assign == c]
                if len(members):
                    m = members.mean(axis=0); self.centroids[c] = m / (np.linalg.norm(m) or 1)
        assign = np.argmax(vectors @ self.centroids.T, axis=1)
        self.lists = {c: np.where(assign == c)[0] for c in range(nlist)}
    def search(self, q: np.ndarray, k: int, nprobe: int) -> list[int]:
        probe = np.argsort(-(self.centroids @ q))[:nprobe]
        cand = np.concatenate([self.lists[c] for c in probe])
        if len(cand) == 0:
            return []
        sims = self.vectors[cand] @ q
        return [int(cand[i]) for i in np.argsort(-sims)[:k]]

def exact_search(vectors: np.ndarray, q: np.ndarray, k: int) -> list[int]:
    return [int(i) for i in np.argsort(-(vectors @ q))[:k]]
```

On 3,000 random 32-dimensional vectors with 30 clusters, the tests measure recall@10 of about 0.17 at nprobe = 1, 0.6 at nprobe = 5 and 1.0 at nprobe = 30. Real embeddings are far more clustered than random vectors, so recall is much higher at small nprobe in practice; the shape of the curve is the point.

## Filtering

"Similar documents **where tenant = X and date > Y**" is harder than it looks:
- **Post-filtering** (search then filter) can return fewer than k results when the filter is selective.
- **Pre-filtering** (filter then exact search) is accurate but slow for large matches.
- **Iterative scans** (pgvector 0.8+) keep scanning the index until enough rows pass the filter, which fixes the "too few results" problem of post-filtering at the cost of more work.
- Modern engines integrate filters into the graph traversal (filtered HNSW) or partition by the filter key (one index per tenant).

## Options

| Option | Pick when |
|---|---|
| **pgvector** (Postgres extension, HNSW and IVFFlat) | You already run Postgres; up to tens of millions of vectors; want transactions and joins with business data |
| **Elasticsearch / OpenSearch** | You need hybrid BM25 + vector search and facets in one engine |
| Dedicated vector DB (Qdrant, Milvus, Weaviate, Pinecone) | Very large scale, high QPS, advanced filtering and quantisation, managed service |
| FAISS / ScaNN library | Embedded in your own service, offline batch similarity |
| Redis vector search | Low-latency small to medium indexes next to cached data |

## Operating concerns

- **Embedding model changes** invalidate all vectors: version the index, re-embed in the background, switch with an alias.
- **Memory sizing:** 10M vectors × 1,024 dims × 4 bytes ≈ 40 GB raw, plus HNSW graph overhead (often 1.5–2×). Quantisation (int8, binary, PQ) cuts it dramatically.
- **Recall monitoring:** periodically compare ANN results with exact search on a sample.
- **Updates and deletes:** HNSW handles inserts online but degrades with many deletes; rebuild or compact periodically.

## Quick check

:::q[mid] Why approximate instead of exact search?
Exact search costs O(n × d) per query; at 100M vectors and 1,000 QPS that is far too much compute. ANN indexes look at a small fraction of vectors and return nearly the same results (recall 0.95+), at millisecond latency.
:::

:::q[senior] pgvector or a dedicated vector database for a new RAG product?
Start with pgvector if the corpus is up to tens of millions of chunks and you already run Postgres: one system, transactional updates, joins with ACL and metadata tables, HNSW indexes. Move to a dedicated engine (or OpenSearch for hybrid) when scale, QPS, filtered-search performance or quantisation needs outgrow it, measured with recall and latency benchmarks on your data.
:::

:::note Tested
Source: `code/ai/rag_demo.py`, IVF section, checked against exact search.
:::
