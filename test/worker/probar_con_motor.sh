
#!/bin/bash

set -e

# Obtener carpeta del proyecto
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"

# Carpeta del motor
MOTOR="${1:-$ROOT}"
MOTOR="$(cd "$MOTOR" && pwd)"

NP=${NP:-4}

# Entrar al proyecto
cd "$ROOT"

mkdir -p test/worker/con_motor

OUT=test/worker/con_motor

# Comprobar biblioteca
if [ ! -f "$MOTOR/lib/libpipeline_engine.so" ]; then
    echo "No existe libpipeline_engine.so"
    exit 1
fi

# Opciones de compilacion
BANDERAS="-std=c++20 -Wall -Wextra -pthread \
-Iinclude \
-Itest/worker \
-DOMPI_SKIP_MPICXX \
-DMPICH_SKIP_MPICXX \
-DPIPELINE_TIENE_METRICAS"

LIB="-L$MOTOR/lib -Wl,-rpath,$MOTOR/lib -lpipeline_engine"


# Compilar prueba del adaptador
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


# Configuracion para WSL2
if [ -d /usr/lib/wsl/lib ]; then

    rutas="/usr/lib/wsl/lib"

    export LD_LIBRARY_PATH="$rutas:${LD_LIBRARY_PATH:-}"

fi

# Ejecutar pruebas
export LD_LIBRARY_PATH="$MOTOR/lib:${LD_LIBRARY_PATH:-}"

export PMIX_MCA_gds=hash

echo "=== PRUEBA DEL ADAPTADOR ==="

$OUT/test_engine_adapter

echo "=== PRUEBA DEL TRABAJADOR MPI ==="

mpirun --oversubscribe -np "$NP" "$OUT/test_worker_mpi"

echo "=== INTEGRACION COMPLETADA ==="
