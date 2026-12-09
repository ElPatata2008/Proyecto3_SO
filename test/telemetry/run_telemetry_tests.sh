#!/bin/sh
# =============================================================================
# run_telemetry_tests.sh  —  Módulo Diego (Alumno 5): Telemetría y Reducción Global
# ^ Lo que corre make check para este módulo:
# ^   1. test_cluster_bitacora (sin MPI)
# ^   2. test_telemetry_mpi con 3 y 8 procesos, modo mutex y aviso de aborto
# * Variables que pone AM_TESTS_ENVIRONMENT: MPIRUN, SRCDIR y TSAN (opcional)
# =============================================================================

MPIRUN=${MPIRUN:-mpirun}
SRCDIR=${SRCDIR:-.}
DIR=test/telemetry
NP=${NP:-4}

# * OpenMPI necesita --oversubscribe para correr más procesos que núcleos
EXTRA=""
if $MPIRUN --oversubscribe -np 1 true >/dev/null 2>&1; then
    EXTRA="--oversubscribe"
fi

# * Con ThreadSanitizer: supresiones de las bibliotecas de MPI y PMIx sin memoria compartida
if [ -n "$TSAN" ]; then
    PMIX_MCA_gds=hash
    TSAN_OPTIONS="suppressions=$SRCDIR/test/tsan.supp"
    export PMIX_MCA_gds TSAN_OPTIONS
    EXTRA="$EXTRA -x PMIX_MCA_gds -x TSAN_OPTIONS"
fi

fallas=0

correr() {
    echo "== $*"
    if ! "$@"; then
        echo "   FALLA: $*"
        fallas=$((fallas + 1))
    fi
}

correr ./$DIR/test_cluster_bitacora
correr $MPIRUN $EXTRA -np 3     ./$DIR/test_telemetry_mpi
correr $MPIRUN $EXTRA -np "$NP" ./$DIR/test_telemetry_mpi --serialized
correr $MPIRUN $EXTRA -np "$NP" ./$DIR/test_telemetry_mpi abort
correr $MPIRUN $EXTRA -np 8     ./$DIR/test_telemetry_mpi

if [ "$fallas" -eq 0 ]; then
    echo "== TELEMETRIA: TODAS LAS PRUEBAS PASARON"
    exit 0
fi
echo "== TELEMETRIA: $fallas prueba(s) con fallas"
exit 1
