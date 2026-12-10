
#!/bin/bash

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"

OUT="$ROOT/test/engine/test_bounded_buffer"

g++ -std=c++17 -pthread \
    -I"$ROOT/include" \
    "$ROOT/test/engine/test_bounded_buffer.cpp" \
    -o "$OUT"

"$OUT"

rm -f "$OUT"
