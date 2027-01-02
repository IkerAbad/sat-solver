#!/usr/bin/env python3
"""Random formulas with random options, where every answer carries its evidence.

A SAT answer is checked against every clause. An UNSAT answer needs a proof
that drat-trim accepts; without drat-trim, a plain DPLL has to agree. The
options restart and delete clauses far more often than a normal run does, so a
few hundred conflicts go through paths that a benchmark takes minutes to reach.

A failure prints the seed and keeps the formula and the proof.
"""

from __future__ import annotations

import argparse
import random
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "scripts"))

import verify  # noqa: E402


def random_formula(rng: random.Random) -> tuple[int, list[list[int]]]:
    kind = rng.choice(["random3", "mixed", "binary", "large"])
    variables = rng.randint(90, 130) if kind == "large" else rng.randint(1, 30)
    ratio, sizes = {
        "random3": (4.3, [3]),
        "mixed": (rng.uniform(2, 9), [2, 3, 3, 4, 5, 8]),
        "binary": (rng.uniform(1, 2.2), [2, 2, 2, 3]),
        "large": (4.3, [3]),
    }[kind]
    clauses = []
    for _ in range(int(variables * ratio) + 1):
        # Repeated and opposite literals are allowed in a clause.
        size = 1 if kind == "mixed" and rng.random() < 0.02 else rng.choice(sizes)
        clauses.append([rng.choice([-1, 1]) * rng.randint(1, variables) for _ in range(size)])
    if rng.random() < 0.01:
        clauses.insert(rng.randint(0, len(clauses)), [])
    return variables, clauses


def random_options(rng: random.Random, variables: int) -> list[str]:
    # Random decisions take too long on the large formulas.
    heuristics = ["vsids", "vmtf"] + (["random"] if variables <= 30 else [])
    options = [
        f"--heuristic={rng.choice(heuristics)}",
        f"--restart-base={rng.choice([1, 5, 100])}",
        f"--reduce-first={rng.choice([3, 30, 2000])}",
        f"--reduce-inc={rng.choice([0, 3, 300])}",
        f"--seed={rng.randint(0, 2**32)}",
    ]
    return options + [flag for flag in ("--no-restarts", "--no-reduce") if rng.random() < 0.1]


def check(solver: str, drat_trim: str | None, rng: random.Random, work: Path) -> tuple[str, str]:
    """The answer and what is wrong with it, if anything."""
    variables, clauses = random_formula(rng)
    cnf, proof = work / "formula.cnf", work / "proof.drat"
    cnf.write_text(
        f"p cnf {variables} {len(clauses)}\n"
        + "".join(" ".join(map(str, [*clause, 0])) + "\n" for clause in clauses),
        encoding="ascii",
    )
    command = [solver, *random_options(rng, variables), f"--proof={proof}", str(cnf)]
    run = subprocess.run(command, capture_output=True, text=True, timeout=300)
    (work / "command.txt").write_text(" ".join(command) + "\n", encoding="utf-8")
    status = verify.parse_status(run.stdout)
    if status == "SAT" and run.returncode == 10:
        valid, reason = verify.verify_model(variables, clauses, verify.parse_model(run.stdout))
        return status, "" if valid else reason
    if status == "UNSAT" and run.returncode == 20:
        if [] in clauses:
            return status, ""
        if drat_trim is not None:
            checked = subprocess.run([drat_trim, str(cnf), str(proof)], capture_output=True, text=True, timeout=300)
            return status, "" if "s VERIFIED" in checked.stdout else f"proof rejected: {checked.stdout[-300:]}"
        answer = verify.dpll_solve(variables, clauses, timeout=10.0)
        return status, "the DPLL found a model" if answer else ""
    return "no answer", f"exit code {run.returncode}: {run.stdout[-300:]}{run.stderr[-300:]}"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--solver", required=True)
    parser.add_argument("--drat-trim")
    parser.add_argument("--count", type=int, default=300)
    parser.add_argument("--first-seed", type=int, default=0)
    parser.add_argument("--keep", type=Path, default=Path("fuzz-failures"))
    options = parser.parse_args()

    answers = {"SAT": 0, "UNSAT": 0, "no answer": 0}
    failures = 0
    for seed in range(options.first_seed, options.first_seed + options.count):
        with tempfile.TemporaryDirectory() as directory:
            work = Path(directory)
            answer, problem = check(options.solver, options.drat_trim, random.Random(seed), work)
            answers[answer] += 1
            if problem:
                failures += 1
                kept = options.keep / str(seed)
                kept.mkdir(parents=True, exist_ok=True)
                for path in work.iterdir():
                    (kept / path.name).write_bytes(path.read_bytes())
                print(f"FAIL seed {seed} (files in {kept}): {problem}", flush=True)
    print(f"{options.count - failures} of {options.count} answers verified: "
          f"{answers['SAT']} SAT, {answers['UNSAT']} UNSAT")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
