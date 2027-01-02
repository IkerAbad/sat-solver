# sat-solver

[![CI](https://github.com/IkerAbad/sat-solver/actions/workflows/ci.yml/badge.svg)](https://github.com/IkerAbad/sat-solver/actions/workflows/ci.yml) [![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

A from-scratch CDCL SAT solver in C++23, plus a DIMACS toolchain, DRAT proof
emission and a reproducible benchmark against MiniSat 2.2.1.

The solver implements watched literals, first-UIP conflict analysis, learned
clause minimization, VSIDS, VMTF and random branching, phase saving, Luby
restarts and LBD-based clause-database reduction. On UNSAT it can emit a DRAT
refutation that CI checks with drat-trim. It has no external dependencies.
Python is used only for checking, benchmarks and figures.

**[Try it in the browser](https://ikerabad.github.io/sat-solver/)**: paste a
DIMACS formula, pick a heuristic and watch the search. It is the same command
line program compiled to WebAssembly.

## Results

Measured on 17 deterministic instances, all solved with verified answers. The
table is end-to-end wall time (process start included), median of the
successful repetitions. `satsolver` uses VSIDS.

Environment: two cores of an Intel Xeon at 2.10 GHz (virtual machine), Ubuntu
24.04, GCC 13.3.0, MiniSat built from source at commit `37dc6c6` with `-O3`, on
2027-01-02. Every table and figure of this README comes from that machine. Times
below roughly 10 ms are dominated by process startup.

| Instance | Status | satsolver s | conflicts | MiniSat s | conflicts | ratio |
|---|---:|---:|---:|---:|---:|---:|
| r3sat_n60_s1 | UNSAT | 0.0028 | 119 | 0.0026 | 99 | 1.06x |
| r3sat_n100_s1 | UNSAT | 0.0043 | 435 | 0.0050 | 463 | 0.86x |
| r3sat_n150_s1 | SAT | 0.0187 | 2,343 | 0.0157 | 2,283 | 1.20x |
| r3sat_n200_s1 | SAT | 0.0394 | 4,418 | 0.0096 | 947 | 4.13x |
| r3sat_n250_s1 | UNSAT | 2.032 | 126,465 | 5.139 | 452,297 | 0.40x |
| php_3_2 | UNSAT | 0.0025 | 7 | 0.0025 | 0 | 1.00x |
| php_5_4 | UNSAT | 0.0024 | 136 | 0.0033 | 165 | 0.71x |
| php_7_6 | UNSAT | 0.0340 | 3,249 | 0.0361 | 8,152 | 0.94x |
| php_8_7 | UNSAT | 0.4450 | 19,724 | 0.2939 | 42,018 | 1.51x |
| color_c50_k3_p010_s1 | UNSAT | 0.0024 | 18 | 0.0025 | 31 | 0.94x |
| color_c100_k3_p0048_s1 | UNSAT | 0.0037 | 140 | 0.0047 | 133 | 0.79x |
| color_c80_k4_p011_s1 | UNSAT | 0.0101 | 654 | 0.0094 | 552 | 1.07x |
| color_planted_c30_k3_p03_s1 | SAT | 0.0023 | 2 | 0.0025 | 2 | 0.90x |
| color_planted_c40_k4_p03_s1 | SAT | 0.0023 | 37 | 0.0034 | 12 | 0.68x |
| factor_16777213 | UNSAT | 0.1481 | 4,378 | 0.1143 | 4,163 | 1.30x |
| factor_268435399 | UNSAT | 0.7353 | 17,433 | 0.4839 | 15,451 | 1.52x |
| factor_1073602561 | SAT | 0.0993 | 2,445 | 0.0935 | 2,677 | 1.06x |

Totals: 3.584 s for `satsolver`, 6.222 s for MiniSat. `satsolver` is faster on 8
of 17 instances, and the total is lower because one instance, `r3sat_n250_s1`,
dominates it. Without that one MiniSat is faster: 1.083 s against 1.552 s.

![Solve time against MiniSat](docs/figures/benchmark.svg)

## Performance: the same search in less time

Version 0.2 makes the same decisions, propagations and conflicts as 0.1 and
takes 1.42 times less. That was the condition of the experiment: with the search
fixed, any difference in time is the cost of a step. It was checked on the suite
and on 4,396 random formulas with random options.

| Instance | Status | before s | after s | MiniSat s | speedup | after/MiniSat | before conflicts | after conflicts |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| r3sat_n60_s1 | UNSAT | 0.0023 | 0.0021 | 0.0023 | 1.10x | 0.91x | 119 | 119 |
| r3sat_n100_s1 | UNSAT | 0.0046 | 0.0033 | 0.0041 | 1.38x | 0.81x | 435 | 435 |
| r3sat_n150_s1 | SAT | 0.0240 | 0.0164 | 0.0137 | 1.46x | 1.20x | 2,343 | 2,343 |
| r3sat_n200_s1 | SAT | 0.0551 | 0.0374 | 0.0082 | 1.47x | 4.59x | 4,418 | 4,418 |
| r3sat_n250_s1 | UNSAT | 2.910 | 2.043 | 4.015 | 1.42x | 0.51x | 126,465 | 126,465 |
| php_3_2 | UNSAT | 0.0021 | 0.0020 | 0.0020 | 1.04x | 1.01x | 7 | 7 |
| php_5_4 | UNSAT | 0.0023 | 0.0021 | 0.0025 | 1.13x | 0.83x | 136 | 136 |
| php_7_6 | UNSAT | 0.0394 | 0.0302 | 0.0309 | 1.30x | 0.98x | 3,249 | 3,249 |
| php_8_7 | UNSAT | 0.4311 | 0.3383 | 0.2096 | 1.27x | 1.61x | 19,724 | 19,724 |
| color_c50_k3_p010_s1 | UNSAT | 0.0022 | 0.0020 | 0.0027 | 1.09x | 0.74x | 18 | 18 |
| color_c100_k3_p0048_s1 | UNSAT | 0.0044 | 0.0032 | 0.0043 | 1.37x | 0.73x | 140 | 140 |
| color_c80_k4_p011_s1 | UNSAT | 0.0135 | 0.0084 | 0.0093 | 1.60x | 0.91x | 654 | 654 |
| color_planted_c30_k3_p03_s1 | SAT | 0.0019 | 0.0019 | 0.0024 | 1.00x | 0.81x | 2 | 2 |
| color_planted_c40_k4_p03_s1 | SAT | 0.0026 | 0.0026 | 0.0034 | 1.00x | 0.78x | 37 | 37 |
| factor_16777213 | UNSAT | 0.2050 | 0.1388 | 0.0992 | 1.48x | 1.40x | 4,378 | 4,378 |
| factor_268435399 | UNSAT | 1.040 | 0.7060 | 0.4847 | 1.47x | 1.46x | 17,433 | 17,433 |
| factor_1073602561 | SAT | 0.1540 | 0.1124 | 0.1006 | 1.37x | 1.12x | 2,445 | 2,445 |

Totals: 4.895 s before, 3.450 s after, 4.994 s for MiniSat. Seven interleaved
repetitions of `scripts/compare_versions.py`, median wall time.

What changed, and what each part is worth on a wider set of 53 instances (26
random, 16 coloring, 8 factoring, 3 pigeonhole):

- **Clauses in one block: 18% less time, 33.3 s to 27.3 s.** The references have
  32 bits instead of a pointer, so a watch takes 8 bytes instead of 16. A binary
  clause is its own watch and is never read. The value of a literal is one load.
- **A lazy heap in VSIDS: a third of the time in factoring, next to nothing in
  pigeonhole.** Every assignment took the variable out of the heap and every
  backtrack put it back. Now assigned variables stay in it until they reach the
  top. The instances of version 0.1 had at most 320 variables and hid it: the
  time was inside propagation, and this README blamed the layout of the clauses.
  With both changes the 53 instances go from 36.4 s to 24.4 s in one session,
  where MiniSat takes 28.5 s.
- **VMTF remembers where to look.** It started from the front of the list at
  every decision.

### What did not work

Most of the time goes to visiting clauses: 109 per propagation in `php_8_7`,
where MiniSat keeps far fewer learned clauses: its limit starts at a third of
the formula. So eleven policies for deleting
and restarting were tried on the 53 instances, with two runs at a time and 20
seconds per instance:

| Variant | total s | conflicts | factoring s | random n=250 s |
|---|---:|---:|---:|---:|
| current: LBD > 2, half of them, every 2000 + 300k | 23.9 | 1,135k | 7.8 | 10.0 |
| delete 75% instead of half | 30.7 | 1,608k | 10.1 | 13.5 |
| every 1000 + 100k | 27.2 | 1,365k | 10.6 | 9.6 |
| every 1000 + 300k | 27.2 | 1,265k | 9.8 | 9.9 |
| every 500 + 50k | 33.2 | 1,832k | 10.8 | 15.6 |
| 75%, every 1000 + 100k | 34.6 | 1,926k | 13.0 | 13.7 |
| interval that grows with the square root | 24.1 | 1,179k | 9.8 | 8.1 |
| the same with tiers, 75% and LBD updated on use | 27.5 | 1,140k | 9.2 | 11.8 |
| keep LBD 3 as well | 28.9 | 1,274k | 9.7 | 12.6 |
| restarts by LBD average, every 1000 + 100k | 24.0 | 1,171k | 11.0 | 7.9 |
| alternate both kinds of restart | 28.6 | 1,405k | 10.9 | 11.4 |
| restarts by LBD average with a wider margin | 21.8 | 1,003k | 9.4 | 7.1 |

The last one takes 9% less in total and 20% more in factoring. That is not a
clear win with this many instances, so the policy is the one of version 0.1.
Deleting more makes each conflict cheaper and needs more of them.

Before that, a restart base of 50 or 200 improved `r3sat_n150_s1` or
`r3sat_n200_s1` and made `php_8_7` and `r3sat_n250_s1` clearly worse.

### Where it loses, and why

- **`r3sat_n200_s1` (4.13x slower, 4.7x more conflicts).** A satisfiable random
  formula: MiniSat happens to find a model after 947 conflicts and this solver
  after 4,418. It is the search trajectory and not the cost of a conflict.
- **`php_8_7` (1.51x slower with fewer than half the conflicts).** A conflict
  costs 23 microseconds against 7, because it goes through more learned clauses.
- **Factoring (1.06x to 1.52x slower with similar conflicts).** MiniSat
  simplifies the circuit before the search and then needs fewer propagations, for
  example 1.5 million against 2.2 in the one of 67108859. There is no
  preprocessing here.

### Where it wins

- **`r3sat_n250_s1` (0.40x).** 126,465 conflicts against 452,297. Keeping the
  clauses with low LBD pays off in this unsatisfiable formula.
- **Small instances.** Most are faster, but at 2 to 5 ms the time is mostly
  starting the process.

The full measured records are in `results/compare.csv` and
`results/compare.json` when the benchmark runs, and are uploaded as CI
artifacts.

## Proofs

`--proof=FILE` writes a text DRAT proof. For UNSAT it contains every learned
clause in derivation order, the clauses that were deleted, and the empty clause
at the end. For SAT the file is only a partial proof (the learned clauses
emitted so far) and is not a certificate; SAT answers are certified by a model
instead.

```sh
./build/satsolver --proof=refutation.drat formula.cnf
drat-trim formula.cnf refutation.drat
```

The CI `DRAT proofs` job builds drat-trim from source at a pinned commit,
resolves every UNSAT instance from `benchmarks/suite.json`, and rejects the run
if any proof is not `s VERIFIED`. The cost of emitting proofs:

| Instance | Status | no proof s | with proof s | delta | proof size | proof clauses | drat-trim s | result |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| r3sat_n60_s1 | UNSAT | 0.0021 | 0.0020 | -5.4% | 1.6 KiB | 119 | 0.0540 | verified |
| r3sat_n100_s1 | UNSAT | 0.0036 | 0.0042 | +15.2% | 8.5 KiB | 435 | 0.0557 | verified |
| r3sat_n150_s1 | SAT | 0.0160 | 0.0173 | +7.7% | 113.1 KiB | 2343 | - | SAT model checked |
| r3sat_n200_s1 | SAT | 0.0402 | 0.0377 | -6.2% | 333.1 KiB | 4418 | - | SAT model checked |
| r3sat_n250_s1 | UNSAT | 2.090 | 2.112 | +1.0% | 12.43 MiB | 126465 | 2.948 | verified |
| php_3_2 | UNSAT | 0.0017 | 0.0017 | -2.8% | 44 B | 7 | 0.0494 | verified |
| php_5_4 | UNSAT | 0.0029 | 0.0026 | -12.8% | 2.7 KiB | 136 | 0.0543 | verified |
| php_7_6 | UNSAT | 0.0306 | 0.0324 | +6.2% | 209.8 KiB | 3249 | 0.1017 | verified |
| php_8_7 | UNSAT | 0.3400 | 0.3460 | +1.8% | 2.14 MiB | 19724 | 0.4573 | verified |
| color_c50_k3_p010_s1 | UNSAT | 0.0020 | 0.0018 | -6.2% | 245 B | 18 | 0.0516 | verified |
| color_c100_k3_p0048_s1 | UNSAT | 0.0030 | 0.0028 | -5.0% | 3.8 KiB | 140 | 0.0505 | verified |
| color_c80_k4_p011_s1 | UNSAT | 0.0085 | 0.0096 | +11.8% | 37.2 KiB | 654 | 0.0564 | verified |
| color_planted_c30_k3_p03_s1 | SAT | 0.0019 | 0.0020 | +6.8% | 23 B | 2 | - | SAT model checked |
| color_planted_c40_k4_p03_s1 | SAT | 0.0028 | 0.0030 | +7.7% | 1.2 KiB | 37 | - | SAT model checked |
| factor_16777213 | UNSAT | 0.1380 | 0.1527 | +10.6% | 731.5 KiB | 4378 | 0.2512 | verified |
| factor_268435399 | UNSAT | 0.7288 | 0.7572 | +3.9% | 3.13 MiB | 17433 | 1.191 | verified |
| factor_1073602561 | SAT | 0.1013 | 0.1069 | +5.5% | 704.2 KiB | 2445 | - | SAT model checked |

UNSAT proofs verified: 12/12. Total solve time: 3.514 s without proof, 3.591 s
with proof (about 2% more). Total proof size: 19.80 MiB. Total drat-trim time:
5.32 s. The deltas on sub-10 ms runs are process-startup noise.

Saying which clauses are deleted doubles the size of the largest proof, 6.31 to
12.43 MiB, and drat-trim checks it in 2.2 seconds instead of 5.6, because it
carries fewer clauses. drat-trim is installed only for verification, not linked
into the solver.

## Heuristics

The branching heuristic is selectable with `--heuristic=vsids|vmtf|random`.
VSIDS is the default. The table reports median wall time / conflicts on the
subset marked `heuristics` in `benchmarks/suite.json`.

| Instance | VSIDS | VMTF | random |
|---|---:|---:|---:|
| r3sat_n100_s1 | 0.0049 s / 435 | 0.0082 s / 1,336 | 0.1355 s / 14,879 |
| r3sat_n200_s1 | 0.0403 s / 4,418 | 0.2582 s / 22,789 | 0.4969 s / 32,926 |
| php_7_6 | 0.0316 s / 3,249 | 0.0843 s / 7,255 | 0.2100 s / 12,815 |
| color_c80_k4_p011_s1 | 0.0105 s / 654 | 0.0290 s / 1,837 | 3.057 s / 81,910 |

![Heuristic comparison](docs/figures/heuristics.svg)

VMTF here means move-to-front order over all variables: conflict analysis
moves seen variables to the front, and a decision takes the first unassigned
one. It is deliberately simple, not a tuned VMTF. Random
branching is included as a control; it is much worse and is not recommended.

## Search visualisation

`--trace=FILE.csv` writes one row per conflict (or every N-th conflict with
`--trace-stride=N`) with the cumulative conflict count, decision level, trail
size and elapsed time. The figures below use the three heuristics on
`r3sat_n200_s1`.

![Conflicts over time](docs/figures/conflicts_over_time.svg)

![Search depth](docs/figures/search_depth.svg)

The first figure shows how quickly each heuristic accumulates conflicts. The
second shows decision level at every conflict: the sawtooth is the CDCL
backjump/restart pattern. VSIDS finishes after 4,418 conflicts, VMTF needs
22,789, and random needs 32,926.

## Build

Requirements: CMake 3.20+, a C++23 compiler (GCC 13+ or Clang 16+), Ninja or
Make. No external libraries.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
```

Windows with MSYS2 UCRT64:

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++
cmake --build build
.\build\sat_tests.exe
```

## Browser demo

`web/` holds the page and `scripts/build_web.sh` compiles `satsolver` to
WebAssembly with Emscripten, without changes to the C++ code. Each run starts in
a new Web Worker, so the page stays responsive and a run can be cancelled. SAT
models are checked again in JavaScript against every clause.

```sh
bash scripts/build_web.sh build/satgen build/web
python3 -m http.server -d build/web
```

`tests/web/compare.mjs` runs the benchmark instances through the native binary
and the WebAssembly build with different options, and requires the same
output except for the time. `tests/web/test_page.py` drives the page with
Playwright. Both run in CI before the page is published.

## Usage

```sh
# Solve a DIMACS CNF file. Exit code 10 = SAT, 20 = UNSAT, 1 = error/unknown.
./build/satsolver formula.cnf

# Select a heuristic and disable restarts or reduction.
./build/satsolver --heuristic=vmtf formula.cnf
./build/satsolver --no-restarts --no-reduce formula.cnf
./build/satsolver --restart-base=100 --reduce-first=2000 --reduce-inc=300 formula.cnf

# Write a conflict trace.
./build/satsolver --trace=trace.csv --trace-stride=4 formula.cnf

# Write a DRAT refutation (meaningful when the answer is UNSAT).
./build/satsolver --proof=refutation.drat formula.cnf
```

The solver prints DIMACS status and model lines:

```text
c satsolver 0.2.0
c heuristic vsids
c conflicts 417
...
s SATISFIABLE
v 1 -2 3 ... 0
```

Exit codes follow the DIMACS convention for solved instances: 10 for SAT and
20 for UNSAT. Usage errors and internal errors return 1.

Generate instances:

```sh
./build/satgen random3 --vars 100 --ratio 4.26 --seed 1 --out r100.cnf
./build/satgen php --pigeons 9 --holes 8 --out php98.cnf
./build/satgen coloring --vertices 80 --colors 4 --edge-prob 0.11 --seed 1 --out color.cnf
./build/satgen coloring --vertices 30 --colors 3 --edge-prob 0.3 --seed 1 --planted --out planted.cnf
./build/satgen factor --number 1073602561 --out factor.cnf
```

Random 3-SAT uses the classic threshold ratio 4.26. Pigeonhole instances put
`pigeons` into `holes`, with at-least-one and at-most-one clauses. Coloring
instances use one variable per vertex/color pair, at-least-one and at-most-one
clauses per vertex, and one conflict clause per edge and color. `--planted`
chooses a coloring first and adds only edges between different colors, so the
formula is satisfiable by construction. Factoring is a multiplier circuit whose
output is the number and whose inputs are not 1: satisfiable for a composite,
with its factors in the first variables of the model, and unsatisfiable for a
prime.

## Benchmark and verification

The reference in CI is the Ubuntu `minisat` package (2.2.1). Install it with:

```sh
sudo apt-get install minisat
```

Reproduce the whole measurement:

```sh
python3 scripts/generate_suite.py \
  --satgen build/satgen \
  --suite benchmarks/suite.json \
  --out benchmarks/instances

python3 scripts/benchmark.py \
  --mode compare \
  --solver build/satsolver \
  --reference minisat \
  --suite benchmarks/suite.json \
  --instances benchmarks/instances \
  --out-csv results/compare.csv \
  --out-md results/compare.md \
  --out-json results/compare.json

python3 scripts/benchmark.py \
  --mode heuristics \
  --solver build/satsolver \
  --suite benchmarks/suite.json \
  --instances benchmarks/instances \
  --out-csv results/heuristics.csv \
  --out-md results/heuristics.md \
  --out-json results/heuristics.json \
  --trace-dir results/traces

python3 scripts/plot.py --out docs/figures
```

The before/after experiment is reproduced by building the baseline from tag
`v0.1.0` and running the same suite through the interleaved harness:

```sh
python3 scripts/compare_versions.py \
  --baseline /path/to/v0.1.0/satsolver \
  --candidate build/satsolver \
  --reference minisat \
  --suite benchmarks/suite.json \
  --instances benchmarks/instances \
  --reps 5 \
  --out-md results/before_after.md
```

Every SAT answer is checked clause by clause by `scripts/verify.py`. The
checker parses the model independently of the C++ code, requires every
variable to be assigned, and verifies every clause. Both solvers must agree on
SAT/UNSAT. Small UNSAT instances (`nvars <= 26`) are additionally confirmed by
a plain recursive DPLL implemented in Python, again with no code shared with
the solver. Every UNSAT answer in the suite is also accompanied by a DRAT proof
checked by drat-trim, so the refutations do not depend on trusting either
solver.

The benchmark writes the median time and conflict count per instance, along
with the number of successful repetitions and the verification note. A
timeout or a wrong answer fails the comparison. The CI workflow uploads the
CSV, Markdown, JSON and figures.

## How it works

- **DPLL core.** The outer loop is a DPLL search: decide, propagate, and stop
  on a conflict or a complete assignment. CDCL replaces the chronological
  backtracking of plain DPLL with conflict analysis and backjumping.
- **Literals and clauses.** A literal is `2*var` (positive) or `2*var+1`
  (negative). The clauses are one after another in a single block, each with its
  size, its LBD and its literals, and a reference is a 32-bit position. When a
  fifth of the block is deleted clauses, the others move together.
- **Watched literals.** Two watched literals per clause. Each watch entry
  stores the clause and a blocker literal. Propagation only opens the clause
  when the blocker is not true, and never if the clause is binary. A moved watch is reattached to a literal that
  is not false, or the clause becomes unit/conflicting.
- **Conflict analysis.** First-UIP resolution over the implication graph,
  followed by recursive clause minimization with abstract levels. The learned
  clause gets an LBD value. The solver backjumps to the second-highest level.
- **VSIDS.** A binary heap keyed by activity, with decay 0.95 and rescaling at
  1e100. Assigned variables leave it when they reach the top. Learned-clause activity is not used;
  reduction is LBD-driven.
- **Phase saving.** On every assignment the solver remembers the phase and
  reuses it when the variable becomes unassigned.
- **Restarts.** Luby sequence times a base of 100 conflicts. `--no-restarts`
  disables it.
- **Clause-database reduction.** At conflicts
  `2000 + 300 * reductions`, clauses with LBD > 2 and size > 2 that are not
  locked as reasons are sorted by LBD and size, and half of them are deleted.
  Binary clauses and LBD <= 2 clauses are kept.
- **Decision heuristics.** VSIDS, VMTF move-to-front, and a deterministic
  xorshift-based random heuristic. All are selected at construction and share
  the same propagation and analysis code.
- **DRAT logging.** Every learned clause is written as a text DRAT addition,
  every deletion as a line that starts with `d`, and UNSAT terminates with the
  empty clause. Writes are buffered in 1 MiB chunks to keep proof emission cheap.

The implementation is single-threaded and has no preprocessing, inprocessing,
SMT, MaxSAT or parallel portfolio support. Those are outside the scope of this
repository.

## Correctness tests

- `tests/test_solver.cpp` contains hand-written SAT/UNSAT cases, pigeonhole
  and coloring checks, a DIMACS parser/writer round trip, and 250 random
  formulas solved with five option sets (VSIDS, VMTF, random, aggressive
  restarts/reduction, and no restarts/reduction). Every random formula is
  compared against exhaustive truth-table search.
- `tests/fuzz.py` solves random formulas with random options and asks for the
  evidence of every answer: a model that satisfies every clause, or a proof that
  drat-trim accepts. It restarts and deletes clauses every few conflicts, which
  the benchmark hardly does. CI runs 1,000 formulas.
- Factoring is checked for every number below 400 and a few larger ones: primes
  are UNSAT, and the factors in the model multiply to the number.
- SAT models from the solver and from MiniSat are checked by the independent
  Python checker.
- Small UNSAT formulas are checked by the independent Python DPLL.
- Every UNSAT instance in the benchmark suite is re-solved with `--proof` and
  its DRAT proof is checked by drat-trim in CI.
- CI runs the unit tests under AddressSanitizer and UndefinedBehaviorSanitizer.
- CI builds, tests and reruns the complete benchmark and proof cost suite;
  results are uploaded as artifacts.

## Repository layout

```text
src/                 solver, DIMACS parser, generators, CLI
tests/               C++ unit and fuzz tests, browser demo tests
scripts/             checker, benchmark, proof-cost measurement, plotting, drat-trim and web builds
web/                 browser demo
benchmarks/          suite definition (CNF files are generated)
docs/figures/        SVG figures used in this README
.github/workflows/   CI: build, tests, benchmark, DRAT proofs, sanitizers
```

## Limitations

This is a readable textbook-style CDCL implementation, not a state-of-the-art
solver. The measurements above are the evidence; this section states what is
missing and where the implementation is weak.

### Not implemented

- **Preprocessing and inprocessing.** No variable elimination, subsumption,
  self-subsuming resolution, vivification, probing or equivalent. MiniSat
  performs some of this, which is one reason it needs fewer conflicts on
  structured instances.
- **Advanced clause management.** There is no lazy deletion of watches, no
  tiered LBD database and no chronological backtracking.
- **Restart and search variants.** Only Luby restarts are available. There is
  no dynamic or glucose-style restart policy, no local search, no portfolio
  and no parallel solver.
- **Incremental and application layers.** No assumptions, no incremental
  solving, no SMT, no MaxSAT, no optimization and no proof for `UNKNOWN`.
- **Binary DRAT, LRAT and internal proof checking.** Proofs are text and are
  checked by an external drat-trim binary.
- **Certified SAT proofs beyond a model.** A SAT answer is certified by
  checking the model. The DRAT file written for a SAT run is partial and is
  not a certificate.

### Scope of the evidence

- The benchmark has 17 generated instances: random 3-SAT at the threshold,
  pigeonhole, graph coloring and factoring, up to 1,300 variables. It does not
  cover industrial CNFs or families where preprocessing is decisive.
- The README tables and figures are tied to one session on one machine. CI
  repeats them on every change, on a shared runner.
- Memory consumption is not reported.
- The fuzz tests compare against exhaustive search on formulas with at most
  12 variables. They exercise the watched-literal and conflict-analysis paths
  heavily, but they are not a proof of correctness for every possible input.
  UNSAT answers on the benchmark are backed by checked DRAT proofs.

## License

MIT. Copyright (c) 2026 Iker Abad.
