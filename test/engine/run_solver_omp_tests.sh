
#!/bin/bash

set -e

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"

OUT="/tmp/test_solver_omp"

g++ -std=c++20 -Wall -Wextra -Wpedantic \
    -fopenmp -pthread \
    -I"$ROOT/include" \
    "$ROOT/src/engine/SolverFisicaOMP.cpp" \
    "$ROOT/test/engine/test_solver_omp.cpp" \
    -o "$OUT"

"$OUT"

rm -f "$OUT"
