# Proyecto 3 — Clúster Distribuido de Renderizado y Simulación Física

Arquitectura híbrida MPI + CUDA + OpenMP + Pthreads + C++ Threads (Sistemas Operativos 2026-2, U. de Talca).

| Rango MPI | Rol | Módulo |
| --- | --- | --- |
| 0 | Maestro: lee el escenario, reparte lotes bajo demanda | `src/master` (Alumno 2) |
| 1 .. K-2 | Trabajadores: procesan lotes con `libpipeline_engine.so` | `src/worker` (Alumno 3), `src/engine` (Alumno 4) |
| K-1 | Colector: recibe resultados, reduce métricas y emite el reporte | `src/telemetry` (Alumno 5) |

Todos se comunican a través de la capa `src/mpi` (Alumno 1). El programa
principal que los une es `src/main.cpp` (ejecutable `render_cluster`).

## Compilar

El proyecto utiliza GNU Autotools para configurar, compilar y ejecutar las pruebas automatizadas.

### Compilación normal (MPI + CUDA + OpenMP)

```bash
autoreconf -fi
./configure
make
make check
```

Esta configuración detecta las herramientas y dependencias disponibles, incluyendo `mpicxx` y `nvcc`. Cuando CUDA está disponible, se compila el motor utilizando CUDA.

### Compilación con ThreadSanitizer

Para realizar las pruebas de concurrencia con ThreadSanitizer se utiliza el motor CPU, deshabilitando CUDA:

```bash
make clean
autoreconf -fi
./configure --enable-tsan --disable-cuda
make
make check
```

La configuración TSan utiliza las opciones de compilación `-fsanitize=thread` y las variables de entorno configuradas en `Makefile.am` para las pruebas MPI.

Las pruebas con TSan y la compilación normal con CUDA se realizan por separado.

### Resultados de las pruebas

La suite automatizada contiene 7 pruebas.

Resultado obtenido con ThreadSanitizer:

```text
# TOTAL: 7
# PASS: 7
# SKIP: 0
# FAIL: 0
# ERROR: 0
```

Resultado obtenido con la compilación normal:

```text
# TOTAL: 7
# PASS: 7
# SKIP: 0
# FAIL: 0
# ERROR: 0
```


## Ejecutar

```bash
mpirun -np 4 --hostfile hostfile ./render_cluster test/escenario_global.work
```

El ejecutable y `lib/libpipeline_engine.so` deben estar en la **misma ruta** en
todos los equipos (por ejemplo, cada uno hace `git pull` y `make` en `~/proyecto3`).
El archivo de escenario solo lo lee el Maestro.

Opciones:

| Opción | Efecto |
| --- | --- |
| `--base-ms <ms>` | Tiempo de la escena con 1 trabajador, para el speedup real |
| `--csv <archivo>` | Exporta la bitácora de lotes (llegada, rango, métricas) |
| `--bitacora` | Imprime la bitácora completa antes del reporte |

Formato de `escenario_global.work` (sección 4.3 del enunciado):

```
<Total_Chunks_Escena> <Capacidad_Queue_Local>
<Num_Gamma_Threads>   <Tiempo_Despacho_Gamma>
<Num_Alfa_Threads>    <Paquetes_Alfa_Por_Chunk>
<Num_Beta_Threads>    <Paquetes_Beta_Por_Chunk>
```

Cada lote procesa `Alfa_Threads × Paquetes_Alfa + Beta_Threads × Paquetes_Beta`
paquetes (20 con el escenario de ejemplo: 16 lotes → 320 paquetes).

## Estudio de escalabilidad (1, 2, 4 y 8 procesos MPI)

Con `-np K` hay `K - 2` trabajadores; el enunciado exige `K >= 3`, así que con
1 o 2 procesos el programa se niega a correr (no hay Maestro + Trabajador + Colector).
Para la tabla de 1, 2, 4 y 8 se puede medir con 1, 2, 4 y 8 **trabajadores**
(`-np 3`, `4`, `6` y `10`) y explicarlo en el informe. Para medir:

```bash
# 1) Base: 1 trabajador
mpirun -np 3 --hostfile hostfile ./render_cluster test/escenario_global.work
#    anotar "Tiempo total distribuido" (por ejemplo 950 ms)

# 2) Con más procesos, pasando la base para el speedup real
mpirun -np 4 --hostfile hostfile ./render_cluster test/escenario_global.work --base-ms 950
mpirun -np 8 --hostfile hostfile ./render_cluster test/escenario_global.work --base-ms 950
```

Para 8 procesos con 4 equipos, usar `slots=2` en el hostfile.

## Verificación de enlace

```bash
ldd render_cluster lib/libpipeline_engine.so
```

Debe mostrar `libpipeline_engine.so`, `libmpi.so`, `libgomp.so`, `libstdc++.so` y,
si se compiló con CUDA, `libcudart.so`. En glibc 2.34 o superior (Ubuntu 22.04+)
`libpthread` ya forma parte de `libc.so.6`, por eso puede no aparecer por separado.

---

# Módulo Alumno 5 — Telemetría y Reducción Global

`TelemetryAggregator` (rango K-1) recibe un `ChunkResult` por lote (`TAG_RESULT`) y lo
anota en `ClusterBitacora`. El Maestro le avisa con `TAG_STOP` cuántos lotes hubo, y el
Colector sigue recibiendo hasta tenerlos todos (MPI no garantiza orden entre emisores
distintos). Después `reducir()` (colectiva) suma las métricas con `MPI_Reduce`, arma la
tabla por rango con `MPI_Gather` y verifica que la bitácora calce con la reducción.

---

# Módulo Alumno 1 — Transporte y Serialización MPI

Capa de comunicación del clúster. Los demás módulos (Maestro, Trabajador, Colector)
no llaman a `MPI_Send` / `MPI_Recv` directamente: usan estas clases.

## Archivos

```
include/mpi/
  MpiTags.hpp            Etiquetas del protocolo (TAG_WORK, TAG_DONE, TAG_ABORT, TAG_STOP)
  MpiError.hpp           Excepción MpiError y checkMpi()
  MpiEnvironment.hpp     RAII de MPI_Init_thread / MPI_Finalize
  Packets.hpp            Structs que viajan por la red (WorkChunk, ChunkResult, AbortNotice)
  PacketSerializer.hpp   Tipos derivados MPI_Datatype para esos structs
  MpiCommunicator.hpp    Envío/recepción seguros (también entre hilos)
src/mpi/
  MpiEnvironment.cpp  PacketSerializer.cpp  MpiCommunicator.cpp
test/
  test_mpi_transport.cpp   Pruebas unitarias (7 grupos)
  tsan.supp                Supresiones de ThreadSanitizer para las bibliotecas de MPI

```

## Pruebas

`make check` ejecuta `test/run_tests.sh`: 3 procesos (THREAD_MULTIPLE) y 4 procesos (modo mutex).
Resultado esperado: `== TODAS LAS PRUEBAS PASARON` en cada ejecución.

Para probar entre equipos: `mpirun -np 3 --hostfile hosts ./test/test_mpi_transport`
(el ejecutable debe estar en la misma ruta en todos los equipos).

## Cómo se usa (para los demás integrantes)

```cpp
#include "mpi/MpiCommunicator.hpp"
using namespace cluster::mpi;

int main(int argc, char** argv) {
    MpiEnvironment   env(argc, argv);        // 1º: inicia MPI (MPI_THREAD_MULTIPLE)
    env.requireMinProcesses(3);
    PacketSerializer serializer;             // 2º: crea los MPI_Datatype
    MpiCommunicator  comm(env, serializer);  // 3º: wrapper de envío/recepción

    if (env.isMaster())    { /* ClusterMaster (Alumno 2)       */ }
    if (env.isWorker())    { /* RenderWorkerNode (Alumno 3)    */ }
    if (env.isCollector()) { /* TelemetryAggregator (Alumno 5) */ }
}   // se destruyen en orden inverso: tipos MPI liberados, luego MPI_Finalize
```

**Maestro (Alumno 2): balanceo dinámico**

```cpp
comm.send(chunk, worker, TAG_WORK);            // o: auto h = comm.isend(chunk, worker, TAG_WORK);
Message msg = comm.probe();                    // MPI_ANY_SOURCE, MPI_ANY_TAG
if (msg.tag == TAG_DONE) {
    ChunkResult r;  comm.receive(msg, r);
    // asignar siguiente lote a msg.source, o comm.sendSignal(msg.source, TAG_STOP);
} else if (msg.tag == TAG_ABORT) {
    AbortNotice n;  comm.receive(msg, n);
    comm.abort(n.errorCode);
}
```

**Trabajador (Alumno 3)**

```cpp
for (;;) {
    Message msg = comm.probe(MASTER_RANK);
    if (msg.tag == TAG_STOP) { comm.receiveSignal(msg); break; }
    WorkChunk chunk;  comm.receive(msg, chunk);
    ChunkResult r = /* invocar libpipeline_engine.so */;
    comm.send(r, MASTER_RANK, TAG_DONE);
    comm.send(r, env.collectorRank(), TAG_RESULT);
    // ante una falla: comm.sendAbort(MASTER_RANK, codigo, chunk.chunkId, "descripción");
}
```

**Colector (Alumno 5)**: `comm.reduceSum(valor, root)` y `comm.gather(dato, root)`.
Son colectivas: **todos** los rangos (incluido el Maestro) deben llamarlas en el mismo orden.

## Decisiones de diseño (para la defensa)

| Decisión | Por qué |
| --- | --- |
| RAII en `MpiEnvironment` | `MPI_Finalize` se llama siempre en el destructor, incluso si el programa sale por una excepción. Una sola instancia por proceso (copia y movimiento prohibidos, chequeo con `std::atomic<bool>`). |
| `MPI_ERRORS_RETURN` + `MpiError` | Por defecto MPI aborta ante un error sin explicación. Así cada falla se convierte en una excepción con el texto de `MPI_Error_string` y el nombre de la llamada. |
| `MPI_Type_create_struct` + `MPI_Type_create_resized` | Los structs mezclan `int` y `double`, con relleno (padding) entre campos. `offsetof` da la posición real de cada campo; `resized` ajusta la extensión a `sizeof(T)` para que funcionen arreglos de structs (por ejemplo en `gather`). |
| `static_assert(is_trivially_copyable)` | Garantiza en compilación que los paquetes no tengan punteros ni `std::string`, que no se pueden enviar tal cual. |
| `typeOf<T>()` con especializaciones | `send(chunk, …)` elige el `MPI_Datatype` correcto automáticamente; no se puede enviar un tipo no registrado (error de compilación). |
| Validación de cantidad al recibir | `MPI_Get_count` comprueba que llegó exactamente un elemento del tipo esperado. Si no, el mensaje se descarta y se lanza excepción (detecta etiquetas o tipos mal usados). |
| `MPI_Mprobe` / `MPI_Mrecv` | Con varios hilos, `MPI_Probe` + `MPI_Recv` tiene una carrera: dos hilos pueden sondear el mismo mensaje. El "matched probe" reserva el mensaje para quien lo sondeó. |
| Modo mutex si `provided < MPI_THREAD_MULTIPLE` | Exigido en la sección 4.1. El mutex se toma solo durante cada llamada MPI corta; las esperas usan operaciones no bloqueantes + `MPI_Test` en bucle, para que un hilo esperando no bloquee a los demás. |
| Colectivas no bloqueantes (`MPI_Ireduce`, `MPI_Igather`, `MPI_Ibarrier`) | Mismo motivo: en modo mutex no se retiene el candado mientras se espera a los otros procesos. |
| `SendHandle<T>` para `isend` | MPI exige que el búfer exista hasta que termine el envío. El handle guarda una copia y su destructor espera si nadie llamó a `wait()`. |

## Pruebas incluidas

1. Roles y nivel de hilos de `MpiEnvironment`.
2. Extensión y tamaño de los tipos derivados (`== sizeof`).
3. Protocolo WORK / DONE / STOP con `send`, `isend`, `probe`, `receive` y señales vacías.
4. `TAG_ABORT` con texto.
5. Recepción con tipo equivocado → excepción, y el mensaje no queda en la cola.
6. `reduceSum` y `gather` de structs.
7. Concurrencia: 4 hilos por trabajador envían y 3 hilos del colector reciben a la vez
   sobre el mismo `MpiCommunicator`; se verifica que no se pierda ni duplique ningún mensaje.

Verificado con 3, 5 y 8 procesos en ambos modos (60 ejecuciones sin fallas) y con
ThreadSanitizer sin carreras de datos en el código del módulo.

---

# Módulo Alumno 6 — Build Distribuido y Testing

Responsable de la configuración del sistema de compilación mediante GNU Autotools, integración de MPI y CUDA, configuración de las pruebas automatizadas y validación con ThreadSanitizer.

## Archivos de configuración

| Archivo | Responsabilidad |
|---|---|
| `configure.ac` | Configuración y detección de herramientas de compilación MPI y CUDA. |
| `Makefile.am` | Definición de compilación, bibliotecas, ejecutables y pruebas automatizadas. |
| `hostfile` | Configuración de los equipos utilizados por MPI. |
| `test/tsan.supp` | Supresiones utilizadas durante las pruebas ThreadSanitizer. |

## ThreadSanitizer y MPI

Para ejecutar las pruebas con ThreadSanitizer se utiliza la configuración CPU, deshabilitando CUDA.

En `Makefile.am` se configuran las variables de entorno utilizadas durante las pruebas:

- `TSAN=1`
- `TSAN_OPTIONS`
- `PMIX_MCA_gds=hash`
- `OMPI_MCA_pml=ob1`
- `OMPI_MCA_btl=^uct`
- `OMPI_MCA_osc=^ucx`
- `OMPI_MCA_coll=^ucc`

Esta configuración permite ejecutar las pruebas MPI con los componentes seleccionados de OpenMPI y PMIx.

## Validaciones realizadas

- Compilación normal del proyecto con MPI y CUDA.
- Compilación instrumentada con ThreadSanitizer.
- Ejecución de las 7 pruebas automatizadas mediante `make check`.
- Verificación de bibliotecas dinámicas mediante `ldd`.
- Ejecución distribuida mediante MPI utilizando cuatro procesos.
- Verificación de los resultados consolidados del clúster.

## Resultado de ejecución distribuida

Con cuatro procesos MPI se obtuvo la siguiente distribución:

| Rank | Rol | Chunks procesados | Paquetes |
|---:|---|---:|---:|
| 0 | Maestro | 0 | 0 |
| 1 | Trabajador | 1 | 20 |
| 2 | Trabajador | 15 | 300 |
| 3 | Colector | 0 | 0 |

Resultado consolidado:

```text
Chunks procesados : 16 / 16
Paquetes totales  : 320
Consistencia bitacora/reduccion : OK
```

---

# Módulo Alumno 3 — Nodo Trabajador y Adaptador

Corre en los rangos 1 .. K-2. Recibe lotes del Maestro, los procesa con
`libpipeline_engine.so` y manda el resultado al Colector y al Maestro.
Todo lo de red pasa por el `MpiCommunicator` de Pedro.

## Archivos

```
include/worker/   src/worker/
  EngineAdapter      Adapter sobre la API en C de libpipeline_engine.so
  RenderWorkerNode   Bucle del nodo trabajador
  CanalMpi           Envío y recepción sobre MpiCommunicator
  CanalTrabajador    Interfaz de red del nodo (para probarlo sin MPI)
  ProcesadorChunks   Interfaz del motor (para probarlo sin GPU)
test/worker/
  test_worker_falso.cpp     Bucle del nodo con red y motor falsos
  test_worker_mpi.cpp       Con mpirun: maestro y colector de prueba + nodos reales
  test_engine_adapter.cpp   EngineAdapter contra la .so real
  run_worker_tests.sh       Lo que corre make check
  probar_con_motor.sh       Pruebas con la .so real
```

## Uso en el main

```cpp
if (env.isWorker()) {
    cluster::worker::CanalMpi canal(comm, env.collectorRank());
    cluster::worker::EngineAdapter motor;
    cluster::worker::RenderWorkerNode nodo(canal, motor);
    nodo.ejecutar();              // vuelve con STOP, ABORT o falla del motor
    auto totales = nodo.resumen();
}
```

## Protocolo

| Llega del Maestro | El nodo hace |
| --- | --- |
| `TAG_WORK` + `WorkChunk` | Procesa el lote. Manda `ChunkResult` al Colector (`TAG_RESULT`) y después al Maestro (`TAG_DONE`). |
| `TAG_STOP` | Termina. |
| `TAG_ABORT` (con o sin `AbortNotice`) | Termina. |
| (el motor falla) | Manda `AbortNotice` al Maestro con el error de `pipeline_last_error()` y termina sin esperar más mensajes. |

## Decisiones de diseño

| Decisión | Por qué |
| --- | --- |
| Patrón Adapter | El clúster no conoce la API en C ni sus códigos. Si cambia el motor, solo cambia `EngineAdapter`. |
| Un `EngineAdapter` por proceso | La .so tiene un solo motor global. Se controla con un `std::atomic<bool>`. Calza con 1 proceso MPI por GPU. |
| `wait_and_destroy` también si falla `start` | El motor queda limpio para el siguiente lote. |
| Interfaces `CanalTrabajador` y `ProcesadorChunks` | El bucle se prueba sin MPI y sin GPU. |
| No esperar después de una falla | El nodo nunca queda bloqueado en un `probe`. |
| `try/catch` alrededor del motor | Una excepción no deja al Maestro esperando un `TAG_DONE`. |
| Solo el hilo principal usa MPI | Las hebras de la .so no tocan MPI; el nodo espera en `wait_and_destroy` y después reporta. |

## Pruebas

```bash
make check                                       # incluye test/worker/run_worker_tests.sh
./test/worker/probar_con_motor.sh /ruta/motor    # con la .so real (include/ y lib/)
```

