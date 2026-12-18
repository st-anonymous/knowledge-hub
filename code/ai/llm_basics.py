"""LLM basics, runnable without any API: tokenisation, sampling, cost and context budgeting."""
import math
import random
from collections import Counter

# ==== bpe
def train_bpe(corpus: list[str], merges: int) -> list[tuple[str, str]]:
    """Byte-pair encoding in miniature: repeatedly merge the most frequent adjacent pair of symbols."""
    words = Counter(tuple(w) + ("</w>",) for line in corpus for w in line.split())
    rules = []
    for _ in range(merges):
        pairs = Counter()
        for word, freq in words.items():
            for a, b in zip(word, word[1:]):
                pairs[(a, b)] += freq
        if not pairs:
            break
        best = max(pairs, key=lambda p: (pairs[p], p))          # deterministic tie-break
        rules.append(best)
        merged = {}
        for word, freq in words.items():
            out, i = [], 0
            while i < len(word):
                if i + 1 < len(word) and (word[i], word[i + 1]) == best:
                    out.append(word[i] + word[i + 1]); i += 2
                else:
                    out.append(word[i]); i += 1
            merged[tuple(out)] = merged.get(tuple(out), 0) + freq
        words = merged
    return rules

def encode(word: str, rules: list[tuple[str, str]]) -> list[str]:
    symbols = list(word) + ["</w>"]
    for a, b in rules:                                           # apply merges in learned order
        i, out = 0, []
        while i < len(symbols):
            if i + 1 < len(symbols) and symbols[i] == a and symbols[i + 1] == b:
                out.append(a + b); i += 2
            else:
                out.append(symbols[i]); i += 1
        symbols = out
    return symbols
# ==== sampling
def softmax(logits: list[float], temperature: float) -> list[float]:
    if temperature <= 0:                                         # greedy decoding
        best = max(range(len(logits)), key=lambda i: logits[i])
        return [1.0 if i == best else 0.0 for i in range(len(logits))]
    scaled = [x / temperature for x in logits]
    m = max(scaled)                                              # subtract max for numerical stability
    exps = [math.exp(x - m) for x in scaled]
    total = sum(exps)
    return [e / total for e in exps]

def top_p_filter(probs: list[float], p: float) -> list[float]:
    """Nucleus sampling: keep the smallest set of tokens whose cumulative probability reaches p."""
    order = sorted(range(len(probs)), key=lambda i: -probs[i])
    keep, cum = set(), 0.0
    for i in order:
        keep.add(i); cum += probs[i]
        if cum >= p:
            break
    kept = [probs[i] if i in keep else 0.0 for i in range(len(probs))]
    s = sum(kept)
    return [x / s for x in kept]

def sample(logits, temperature=1.0, top_p=1.0, rng=random.Random(0)) -> int:
    probs = top_p_filter(softmax(logits, temperature), top_p)
    return rng.choices(range(len(probs)), weights=probs)[0]
# ==== budget
def estimate_cost(input_tokens: int, output_tokens: int, in_per_m: float, out_per_m: float,
                  cached_tokens: int = 0, cache_read_per_m: float = 0.0) -> float:
    """Dollar cost of one request; cached prefix tokens are billed at the (much lower) cache-read rate."""
    fresh = input_tokens - cached_tokens
    return (fresh * in_per_m + cached_tokens * cache_read_per_m + output_tokens * out_per_m) / 1_000_000

def fit_context(system: int, question: int, chunks: list[int], max_context: int, reserve_output: int) -> int:
    """How many retrieved chunks (already ranked) fit after system prompt, question and output reserve."""
    budget = max_context - system - question - reserve_output
    used = 0
    for n, size in enumerate(chunks):
        if used + size > budget:
            return n
        used += size
    return len(chunks)
# ==== end

if __name__ == "__main__":
    rules = train_bpe(["low lower lowest", "new newer newest", "low low new new"], merges=10)
    toks = encode("lowest", rules)
    assert len(toks) < len("lowest</w>") - 4 and "".join(toks) == "lowest</w>", toks   # frequent pieces merged
    assert "".join(encode("unseen", rules)).replace("</w>", "") == "unseen"    # unknown words still encode
    p = softmax([2.0, 1.0, 0.1], 1.0)
    assert abs(sum(p) - 1) < 1e-9 and p[0] > p[1] > p[2]
    assert softmax([2.0, 1.0], 0) == [1.0, 0.0]
    hot, cold = softmax([2.0, 1.0, 0.1], 2.0), softmax([2.0, 1.0, 0.1], 0.5)
    assert hot[0] < p[0] < cold[0], "higher temperature flattens the distribution"
    assert all(abs(a - b) < 1e-12 for a, b in zip(top_p_filter([0.6, 0.3, 0.1], 0.8), [2 / 3, 1 / 3, 0.0]))
    draws = Counter(sample([5.0, 1.0, 1.0], temperature=1.0, top_p=0.9) for _ in range(200))
    assert set(draws) == {0}, draws
    c = estimate_cost(100_000, 1_000, 4.0, 20.0, cached_tokens=90_000, cache_read_per_m=0.2)
    assert abs(c - (10_000 * 4 + 90_000 * 0.2 + 1_000 * 20) / 1e6) < 1e-12
    assert c < estimate_cost(100_000, 1_000, 4.0, 20.0) / 3, "caching a stable prefix cuts cost"
    assert fit_context(2_000, 200, [800] * 50, 32_000, 4_000) == 32
    print("llm basics: all tests passed")
