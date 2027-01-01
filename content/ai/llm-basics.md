# How LLMs work (what an engineer needs)

You will not be asked to derive attention. You will be asked why an LLM feature is slow or expensive, why outputs vary, what a context window limits, and how to make outputs reliable. This page gives the mechanics behind those answers, with small runnable Python pieces (no API key needed).

## The pipeline in one picture

```mermaid
flowchart LR
  T[Text] --> TOK[Tokenizer: text to token ids]
  TOK --> M[Transformer: attention over all previous tokens]
  M --> L[Logits: a score per vocabulary token]
  L --> S[Sampling: temperature, top-p]
  S --> N[Next token]
  N -->|append and repeat| M
```

- **Autoregressive:** the model produces one token at a time, each conditioned on everything before it. Output length drives latency.
- **Prefill vs decode:** reading the prompt (prefill) is parallel and fast per token; generating (decode) is sequential. Time to first token grows with prompt size; total time grows with output size.
- **KV cache:** attention keys and values for earlier tokens are kept so each new token does not recompute the whole prefix. Provider-side **prompt caching** extends this idea across requests: a stable prefix (system prompt, tools, documents) is cached and billed at a fraction of the input price.

## Tokens

Models see tokens, not characters: subword pieces learned by algorithms like byte-pair encoding (BPE). Roughly 3–4 characters of English per token; code, non-English text and numbers often cost more. Pricing, context limits and rate limits are all in tokens.

```python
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
```

Consequences worth saying in an interview: character-level tasks (counting letters, reversing strings) are unnatural for the model; numbers tokenise unevenly, so arithmetic should go to a tool; and token counts must be measured with the provider's own counter, not estimated with another vendor's tokenizer.

## Sampling

The model outputs logits; sampling turns them into a choice.

```python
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
```

| Knob | Effect |
|---|---|
| Temperature 0 / greedy | Most likely token each step; still not guaranteed identical across runs on hosted APIs (batching and hardware nondeterminism) |
| Higher temperature | Flatter distribution: more varied, more errors |
| Top-p (nucleus) | Sample only from the smallest set covering probability p |

:::note Current APIs
Some newer hosted models no longer accept sampling parameters at all and expose reasoning effort instead (for example, Anthropic's current models reject `temperature`, `top_p` and `top_k` with an error, and use an `effort` setting with adaptive thinking). The concepts still matter for open models and for explaining variability.
:::

## Context window, cost and latency

```python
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
```

| Lever | Effect |
|---|---|
| Shorter prompts, fewer retrieved chunks | Lower cost and time to first token |
| **Prompt caching** of a stable prefix | Large input cost and latency savings on repeated calls |
| Smaller or faster model per route | Cheaper for classification and extraction; test quality |
| Limit output (`max_tokens`, concise instructions) | Output tokens are the expensive and slow ones |
| Batch APIs | About half price for work that can wait |
| Streaming | Same total time, much better perceived latency |

Long context is not free memory: models attend less reliably to details buried in the middle of very long inputs, and cost scales with every token on every call. Retrieval (RAG) usually beats stuffing everything in.

## Reasoning models

Current frontier models can "think" before answering (internal reasoning tokens, billed as output). More reasoning effort improves hard tasks (multi-step logic, coding, planning) at the cost of latency and tokens; simple extraction does not need it. Treat effort as a per-route setting you tune with evals.

## Failure modes to name

| Failure | Mitigation |
|---|---|
| Hallucination (fluent but false) | Ground with retrieval, require citations, allow "I don't know", verify with tools |
| Prompt injection (instructions hidden in retrieved data or user input) | Separate trusted instructions from data, least-privilege tools, human approval for risky actions, output filtering |
| Inconsistent formats | Structured outputs with a JSON schema; validate and retry |
| Stale knowledge | Retrieval or tools for current facts |
| Non-determinism | Evals over many samples, not one manual try |

## Quick check

:::q[mid] Why is time to first token high for a 100k-token prompt, and what helps?
Prefill must process all 100k tokens before generating anything. Prompt caching of the stable part (documents, instructions) lets the provider reuse computed state, cutting both latency and input cost; retrieving fewer, better chunks reduces the prompt itself; streaming improves perceived latency.
:::

:::q[mid] Temperature 0 but outputs still differ between runs. Why?
Hosted inference batches requests together and floating-point operations on GPUs are not perfectly deterministic, so tiny logit differences can flip a choice, and then the continuation diverges. Design for variability: structured outputs, validation, and evals over multiple runs.
:::

:::q[senior] Estimate the monthly cost of a support assistant: 200k conversations per month, 6 turns each, 3k tokens of context per turn, 300 output tokens per turn.
Per turn: 3k input + 300 output. Per month: 1.2M turns → 3.6B input tokens and 360M output tokens. At, say, $2 / $10 per million: $7,200 input + $3,600 output ≈ $10.8k. With a cached 2k-token stable prefix at a 90%+ discount, input drops toward ~$3k. Show the formula, then the levers (caching, smaller model for routing, shorter history via summarisation).
:::

:::note Tested
Source: `code/ai/llm_basics.py` (Python 3, standard library only).
:::
