#!/usr/bin/env bash
# Build the browser demo into build/web. Needs em++ (Emscripten) and a native
# satgen, which writes the example formulas.
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
satgen="${1:-$root/build/satgen}"
out="${2:-$root/build/web}"

mkdir -p "$out/instances"
cp "$root"/web/* "$out/"

em++ -std=c++23 -O3 -fwasm-exceptions -I "$root/src" \
  "$root/src/dimacs.cpp" "$root/src/heuristics.cpp" \
  "$root/src/solver.cpp" "$root/src/satsolver_main.cpp" \
  -o "$out/satsolver.mjs" \
  -sMODULARIZE -sEXPORT_ES6 -sINVOKE_RUN=0 \
  -sALLOW_MEMORY_GROWTH -sMAXIMUM_MEMORY=1gb \
  -sEXPORTED_RUNTIME_METHODS=callMain,FS -sENVIRONMENT=web,worker,node

python3 "$root/scripts/generate_suite.py" --satgen "$satgen" \
  --suite "$root/benchmarks/suite.json" --out "$out/instances"
echo "demo ready in $out"
