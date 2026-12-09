
#!/bin/bash

set -e

# Obtener la carpeta principal
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"

# Nombre del ejecutable temporal
OUT="${TMPDIR:-/tmp}/test_bounded_buffer_$$"

# Eliminar ejecutable al finalizar
trap 'rm -f "$OUT"' EXIT

# Compilar
g++ -std=c++17 -Wall -Wextra -Wpedantic -pthread \
    -I"$ROOT/include" \
    "$ROOT/test/engine/test_bounded_buffer.cpp" \
    -o "$OUT"

# Ejecutar
"$OUT"
