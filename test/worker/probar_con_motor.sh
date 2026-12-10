#!/bin/sh

set -e

MOTOR=$(cd "$1" && pwd)

NP=${NP:-4}

OUT=test/worker/con_motor

mkdir -p "$OUT"

BANDERAS="-std=c++20 -Wall -Wextra -pthread \
-Iinclude \
-I$MOTOR/include \
-Itest/worker \
-DOMPI_SKIP_MPICXX \
-DMPICH_SKIP_MPICXX \
-DPIPELINE_TIENE_METRICAS"

LIB="-L$MOTOR/lib -Wl,-rpath,$MOTOR/lib -lpipeline_engine"


# Compilar adaptador
mpicxx $BANDERAS \
test/worker/test_engine_adapter.cpp \
src/worker/EngineAdapter.cpp \
$LIB \
-o $OUT/test_engine_adapter


# Compilar trabajador
mpicxx $BANDERAS \
-DCON_MOTOR_REAL \
test/worker/test_worker_mpi.cpp \
src/worker/EngineAdapter.cpp \
libworker.a \
libmpitransport.a \
$LIB \
-o $OUT/test_worker_mpi


# Configuracion WSL2
if [ -d /usr/lib/wsl/lib ]; then

    driver=$(ls -t /usr/lib/wsl/drivers/*/libcuda.so.1.1 2>/dev/null | head -n 1)

    rutas="/usr/lib/wsl/lib"

    [ -n "$driver" ] && rutas="$rutas:$(dirname "$driver")"

    export LD_LIBRARY_PATH="$rutas${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

fi


export PMIX_MCA_gds=hash

PASAR="-x PMIX_MCA_gds"

[ -n "$LD_LIBRARY_PATH" ] && PASAR="$PASAR -x LD_LIBRARY_PATH"


# Ejecutar adaptador
$OUT/test_engine_adapter


# Ejecutar trabajador
mpirun --oversubscribe $PASAR -np $NP $OUT/test_worker_mpi


echo "== Integracion con motor heterogeneo completada =="