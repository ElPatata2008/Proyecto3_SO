#!/bin/bash
# =============================================================================
# probar_escenarios.sh — Ejecuta todos los escenarios de test/escenarios/
# -----------------------------------------------------------------------------
# Uso (desde la raíz del proyecto, después de make):
#   bash test/escenarios/probar_escenarios.sh                 # local, 4 procesos
#   bash test/escenarios/probar_escenarios.sh hostfile 4      # en el clúster
#
# Escenarios normales (0*.work): deben terminar con todos los lotes
# procesados y "Consistencia bitacora/reduccion : OK".
# Escenarios de error (E*.work): el clúster debe detenerse con un error
# claro y sin quedarse colgado.
# =============================================================================
HOSTFILE="${1:-}"
NP="${2:-4}"
DIR="$(cd "$(dirname "$0")" && pwd)"
BIN="./render_cluster"
LIMITE=180   # segundos máximos por escenario

if [ ! -x "$BIN" ]; then
    echo "No se encontró $BIN. Ejecute este script desde la raíz del proyecto, después de make."
    exit 1
fi

MPIRUN=(mpirun -np "$NP")
if [ -n "$HOSTFILE" ]; then
    MPIRUN+=(--hostfile "$HOSTFILE")
else
    MPIRUN+=(--oversubscribe)
fi

ok=0
fallas=0
SALIDA="$(mktemp)"
trap 'rm -f "$SALIDA"' EXIT

echo "== Escenarios normales (${NP} procesos) =="
for f in "$DIR"/0*.work; do
    nombre="$(basename "$f" .work)"
    lotes=$(awk 'NR==1{print $1}' "$f")
    inicio=$(date +%s%N)
    timeout "$LIMITE" "${MPIRUN[@]}" "$BIN" "$f" >"$SALIDA" 2>&1
    codigo=$?
    ms=$(( ($(date +%s%N) - inicio) / 1000000 ))
    if [ $codigo -eq 0 ] &&
       grep -q "Chunks procesados : ${lotes} / ${lotes}" "$SALIDA" &&
       grep -q "Consistencia bitacora/reduccion : OK" "$SALIDA"; then
        paquetes=$(grep -o "Paquetes totales : [0-9]*" "$SALIDA" | grep -o "[0-9]*$")
        printf "  OK     %-36s %4s lotes %7s paquetes  %6s ms\n" "$nombre" "$lotes" "$paquetes" "$ms"
        ok=$((ok + 1))
    else
        printf "  FALLA  %-36s (codigo %s)\n" "$nombre" "$codigo"
        tail -5 "$SALIDA" | sed 's/^/         /'
        fallas=$((fallas + 1))
    fi
done

echo
echo "== Escenarios con error (deben abortar) =="
for f in "$DIR"/E*.work; do
    nombre="$(basename "$f" .work)"
    timeout "$LIMITE" "${MPIRUN[@]}" "$BIN" "$f" >"$SALIDA" 2>&1
    codigo=$?
    if [ $codigo -eq 124 ]; then
        printf "  FALLA  %-36s (se quedó colgado)\n" "$nombre"
        fallas=$((fallas + 1))
    elif [ $codigo -ne 0 ]; then
        motivo=$(grep -m1 -E "Error|invalid|ABORT|Escenario" "$SALIDA" | sed 's/^ *//' | cut -c1-70)
        printf "  OK     %-36s abortó: %s\n" "$nombre" "$motivo"
        ok=$((ok + 1))
    else
        printf "  FALLA  %-36s (terminó normal y debía fallar)\n" "$nombre"
        fallas=$((fallas + 1))
    fi
done

echo
echo "== Resultado: ${ok} OK, ${fallas} falla(s) =="
[ $fallas -eq 0 ]
