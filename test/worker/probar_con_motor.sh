#!/bin/sh
# Prueba el nodo trabajador con la libpipeline_engine.so de verdad.
# Sirve mientras el motor de Benja no esté en el Makefile.am.
#
#   ./test/worker/probar_con_motor.sh /ruta/al/motor
#
# /ruta/al/motor necesita include/pipeline_api.h y lib/libpipeline_engine.so.
# Se corre desde la raíz, después de ./configure && make.
set -e
MOTOR=$(cd "$1" && pwd)
NP=${NP:-4}
OUT=test/worker/con_motor
mkdir -p "$OUT"

BANDERAS="-std=c++20 -Wall -Wextra -pthread -Iinclude -I$MOTOR/include -Itest/worker -DOMPI_SKIP_MPICXX -DMPICH_SKIP_MPICXX"
LIB="-L$MOTOR/lib -Wl,-rpath,$MOTOR/lib -lpipeline_engine"

mpicxx $BANDERAS test/worker/test_engine_adapter.cpp src/worker/EngineAdapter.cpp $LIB -o $OUT/test_engine_adapter
mpicxx $BANDERAS -DCON_MOTOR_REAL test/worker/test_worker_mpi.cpp src/worker/EngineAdapter.cpp \
       libworker.a libmpitransport.a $LIB -o $OUT/test_worker_mpi

# WSL2: el driver NVIDIA de Windows va primero o CUDA se cae con SEGV
if [ -d /usr/lib/wsl/lib ]; then
    driver=$(ls -t /usr/lib/wsl/drivers/*/libcuda.so.1.1 2>/dev/null | head -n 1)
    rutas="/usr/lib/wsl/lib"
    [ -n "$driver" ] && rutas="$rutas:$(dirname "$driver")"
    export LD_LIBRARY_PATH="$rutas${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi
export PMIX_MCA_gds=hash
PASAR="-x PMIX_MCA_gds"
[ -n "$LD_LIBRARY_PATH" ] && PASAR="$PASAR -x LD_LIBRARY_PATH"

# Se filtran las líneas "G1 B 3 2" que imprime la .so
$OUT/test_engine_adapter | grep -v '^G[0-9]'
mpirun --oversubscribe $PASAR -np $NP $OUT/test_worker_mpi | grep -v '^G[0-9]'
mpirun --oversubscribe $PASAR -np $NP $OUT/test_worker_mpi falla | grep -v '^G[0-9]'
echo "== nodo trabajador con motor real: OK =="
