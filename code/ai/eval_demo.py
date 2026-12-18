"""Offline evaluation harness for an LLM feature: graders, metrics with confidence, regression gates."""
from __future__ import annotations
import random, re, statistics
from dataclasses import dataclass

# ==== dataset
@dataclass
class Case:
    id: str
    question: str
    expected: str              # gold answer or key fact
    must_cite: set             # source ids a correct answer must cite
    tags: tuple = ()           # slices: "refund", "adversarial", "multi-hop" ...

# ==== graders
def exact_match(output: str, case: Case) -> float:
    norm = lambda s: re.sub(r"[^a-z0-9 ]", "", s.lower()).strip()
    return float(norm(case.expected) in norm(output))

def citation_grader(output: str, case: Case) -> float:
    """Deterministic check: every required source cited, no invented ids."""
    cited = set(re.findall(r"\[(S\d+)\]", output))
    if not cited:
        return 0.0
    precision = len(cited & case.must_cite) / len(cited)
    recall = len(cited & case.must_cite) / len(case.must_cite) if case.must_cite else 1.0
    return min(precision, recall)

def judge_grader(judge, output: str, case: Case) -> float:
    """LLM-as-judge with a rubric. `judge` returns a label; map labels to scores, never trust free text."""
    label = judge(f"Rubric: answer must state '{case.expected}' and must not add unsupported claims.\n"
                  f"Answer: {output}\nReply with exactly one of: CORRECT, PARTIAL, WRONG")
    return {"CORRECT": 1.0, "PARTIAL": 0.5, "WRONG": 0.0}.get(label.strip(), 0.0)  # unknown label counts as fail

# ==== metrics
def bootstrap_ci(scores: list[float], iters=2000, seed=7) -> tuple[float, float, float]:
    rng = random.Random(seed)
    means = sorted(statistics.fmean(rng.choices(scores, k=len(scores))) for _ in range(iters))
    return statistics.fmean(scores), means[int(0.025 * iters)], means[int(0.975 * iters)]

def by_slice(cases: list[Case], scores: list[float]) -> dict[str, float]:
    slices: dict[str, list[float]] = {}
    for c, s in zip(cases, scores):
        for tag in c.tags or ("untagged",):
            slices.setdefault(tag, []).append(s)
    return {k: statistics.fmean(v) for k, v in sorted(slices.items())}

# ==== regression
def paired_compare(base: list[float], cand: list[float], iters=2000, seed=11) -> tuple[float, float, float]:
    """Difference of means on the SAME cases; paired bootstrap is far tighter than comparing two CIs."""
    rng = random.Random(seed)
    diffs = [c - b for b, c in zip(base, cand)]
    n = len(diffs)
    boots = sorted(statistics.fmean(rng.choices(diffs, k=n)) for _ in range(iters))
    return statistics.fmean(diffs), boots[int(0.025 * iters)], boots[int(0.975 * iters)]

def gate(base: list[float], cand: list[float], slices_base: dict, slices_cand: dict, max_slice_drop=0.10) -> list[str]:
    """Ship only if overall is not significantly worse AND no slice drops by more than the threshold."""
    problems = []
    mean, lo, hi = paired_compare(base, cand)
    if hi < 0:
        problems.append(f"overall regression {mean:+.3f} (95% CI {lo:+.3f}..{hi:+.3f})")
    for k in slices_base:
        if slices_base[k] - slices_cand.get(k, 0.0) > max_slice_drop:
            problems.append(f"slice '{k}' dropped {slices_base[k]:.2f} -> {slices_cand.get(k, 0.0):.2f}")
    return problems
# ==== end

if __name__ == "__main__":
    c = Case("c1", "What is the refund window?", "30 days", {"S1"}, ("refund",))
    assert exact_match("The refund window is 30 days [S1].", c) == 1.0
    assert exact_match("It is thirty days.", c) == 0.0             # exact match misses paraphrase: why judges exist
    assert citation_grader("30 days [S1]", c) == 1.0
    assert citation_grader("30 days [S1][S9]", c) == 0.5            # invented source halves precision
    assert citation_grader("30 days", c) == 0.0
    fake_judge = lambda prompt: "CORRECT" if "thirty" in prompt or "30" in prompt.split("Answer:")[1] else "WRONG"
    assert judge_grader(fake_judge, "It is thirty days.", c) == 1.0
    assert judge_grader(lambda p: "Looks right to me!", "x", c) == 0.0  # off-format judge output is a fail, not a pass

    # synthetic run: 200 cases; candidate is better overall but breaks the adversarial slice
    rng = random.Random(1)
    cases = [Case(f"c{i}", "q", "a", {"S1"}, ("adversarial",) if i % 10 == 0 else ("normal",)) for i in range(200)]
    base = [1.0 if rng.random() < 0.70 else 0.0 for _ in cases]
    # candidate fixes half of the normal failures but loses half of the adversarial passes (same cases: paired)
    cand = [(b if rng.random() < 0.5 else 0.0) if c.tags[0] == "adversarial" else (1.0 if b or rng.random() < 0.5 else 0.0)
            for c, b in zip(cases, base)]
    m, lo, hi = bootstrap_ci(base)
    assert lo < m < hi and hi - lo < 0.15
    sb, sc = by_slice(cases, base), by_slice(cases, cand)
    d, dlo, dhi = paired_compare(base, cand)
    assert d > 0 and dlo > 0                                       # overall clearly better
    problems = gate(base, cand, sb, sc)
    assert any("adversarial" in p for p in problems)               # but the gate still blocks it
    assert gate(base, base, sb, sb) == []
    print(f"base {m:.2f} [{lo:.2f}, {hi:.2f}]  diff {d:+.3f} [{dlo:+.3f}, {dhi:+.3f}]  slices base={sb} cand={sc}")
    print("eval harness: all tests passed")
