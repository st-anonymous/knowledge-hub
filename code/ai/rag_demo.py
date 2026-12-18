"""A complete RAG retrieval pipeline with no external services: chunking, embeddings, BM25,
hybrid ranking with reciprocal rank fusion, an IVF vector index, prompt assembly and retrieval evals."""
import math
import re
from collections import Counter, defaultdict

import numpy as np

# ==== chunking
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
# ==== embed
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
# ==== bm25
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
# ==== hybrid
def rank(scores) -> list[int]:
    return sorted(range(len(scores)), key=lambda i: -scores[i])

def rrf(rankings: list[list[int]], k: int = 60) -> list[int]:
    """Reciprocal rank fusion: combine rankings without calibrating their score scales."""
    fused = defaultdict(float)
    for r in rankings:
        for pos, doc in enumerate(r):
            fused[doc] += 1.0 / (k + pos + 1)
    return sorted(fused, key=lambda d: -fused[d])
# ==== ivf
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
# ==== prompt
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
# ==== evals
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
# ==== end

DOCS = {
    "kafka.md": "Kafka stores records in partitioned, replicated logs. Consumers in a group split partitions. "
                "Ordering is guaranteed only within a partition. Retention keeps records for a configured time.",
    "postgres.md": "PostgreSQL uses MVCC so readers never block writers. Each update writes a new tuple version. "
                   "Vacuum removes dead tuples. Long transactions prevent vacuum from cleaning up and cause bloat.",
    "redis.md": "Redis executes commands on a single thread, so each command is atomic. "
                "Eviction policies such as allkeys-lru apply when maxmemory is reached. Redis Cluster has 16384 hash slots.",
    "k8s.md": "Kubernetes readiness probes remove a pod from service endpoints. Liveness probes restart the container. "
              "A startup probe protects slow-starting JVM applications from being killed during boot.",
}

if __name__ == "__main__":
    import os, sys
    if os.environ.get("PYTHONHASHSEED") != "0":                      # make hash() deterministic for the embedder
        os.environ["PYTHONHASHSEED"] = "0"; os.execv(sys.executable, [sys.executable] + sys.argv)

    long_text = " ".join(f"Sentence number {i} talks about topic {i % 5}." for i in range(40))
    cs = chunk(long_text, max_words=30, overlap=8)
    assert len(cs) > 3 and all(len(c.split()) <= 30 + 8 for c in cs)
    assert cs[0].split()[-8:] == cs[1].split()[:8], "overlap carried over"

    chunks = [(src, c) for src, text in DOCS.items() for c in chunk(text, max_words=25, overlap=5)]
    texts = [c for _, c in chunks]
    emb = HashingEmbedder().fit(texts)
    vecs = np.array([emb.embed(t) for t in texts])
    bm = BM25(texts)

    queries = [("why does postgres bloat with long transactions", "postgres.md"),
               ("what keeps ordering in kafka", "kafka.md"),
               ("how many hash slots in redis cluster", "redis.md"),
               ("protect slow JVM startup from liveness kills", "k8s.md")]
    relevant = [{i for i, (s, _) in enumerate(chunks) if s == src} for _, src in queries]
    dense = [rank(vecs @ emb.embed(q)) for q, _ in queries]
    sparse = [rank(bm.scores(q)) for q, _ in queries]
    hybrid = [rrf([d, s]) for d, s in zip(dense, sparse)]
    for name, res in [("dense", dense), ("bm25", sparse), ("hybrid", hybrid)]:
        assert mrr(res, relevant) >= 0.75, (name, mrr(res, relevant))
    assert all(chunks[h[0]][0] == src for h, (_, src) in zip(hybrid, queries)), "hybrid top-1 is from the right doc"
    assert rrf([[1, 2, 3], [3, 1, 2]])[0] == 1

    rng = np.random.default_rng(1)                                   # ANN recall vs exact on synthetic vectors
    data = rng.normal(size=(3000, 32)); data /= np.linalg.norm(data, axis=1, keepdims=True)
    idx = IVFIndex(data, nlist=30)
    qs = rng.normal(size=(50, 32)); qs /= np.linalg.norm(qs, axis=1, keepdims=True)
    def ann_recall(nprobe):
        return np.mean([len(set(idx.search(q, 10, nprobe)) & set(exact_search(data, q, 10))) / 10 for q in qs])
    r1, r5, r30 = ann_recall(1), ann_recall(5), ann_recall(30)
    assert r1 < r5 <= r30 and r30 == 1.0, (r1, r5, r30)              # probing all lists is exact search

    prompt = build_prompt("Why does Postgres bloat?", [chunks[i] for i in hybrid[0][:3]], max_chars=2000)
    assert "[1]" in prompt and "don't know" in prompt and "<sources>" in prompt
    assert check_citations("Long transactions block vacuum [1][2].", 3) and not check_citations("No citations.", 3)
    assert not check_citations("See [4].", 3)
    print(f"rag demo: all tests passed (IVF recall@10: nprobe=1 {r1:.2f}, nprobe=5 {r5:.2f}, nprobe=30 {r30:.2f})")
