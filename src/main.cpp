// =============================================================================
// main.cpp  —  render_cluster: Clúster Distribuido de Renderizado y Simulación
// -----------------------------------------------------------------------------
// Une los módulos del equipo según la topología de la sección 2.1:
//
//   Rango 0          ClusterMaster        (Alumno 2)  lee el escenario y reparte lotes
//   Rangos 1..K-2    RenderWorkerNode     (Alumno 3)  procesa lotes con libpipeline_engine.so (Alumno 4)
//   Rango K-1        TelemetryAggregator  (Alumno 5)  recolecta resultados y emite el reporte
//
// Todo sobre la capa de transporte MPI (Alumno 1).
//
// Uso:
//   mpirun -np 4 --hostfile hostfile ./render_cluster test/escenario_global.work
//   Opciones:
//     --base-ms <ms>   tiempo de la misma escena con 1 trabajador (mpirun -np 3),
//                      para calcular el speedup real. Sin esta opción se estima.
//     --csv <archivo>  exporta la bitácora de lotes (la escribe el Colector).
//     --bitacora       imprime la bitácora completa antes del reporte.
// =============================================================================
#include "master/ClusterMaster.hpp"
#include "mpi/MpiCommunicator.hpp"
#include "mpi/MpiEnvironment.hpp"
#include "mpi/PacketSerializer.hpp"
#include "telemetry/TelemetryAggregator.hpp"
#include "worker/CanalMpi.hpp"
#include "worker/EngineAdapter.hpp"
#include "worker/RenderWorkerNode.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <thread>

using namespace cluster;

namespace {

struct Opciones {
    std::string escenario;
    std::string csv;
    double      baseMs   = 0.0;
    bool        bitacora = false;
    bool        valida   = false;
    std::string error;
};

Opciones leerOpciones(int argc, char** argv) {
    Opciones op;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--base-ms" && i + 1 < argc) {
            op.baseMs = std::atof(argv[++i]);
        } else if (a == "--csv" && i + 1 < argc) {
            op.csv = argv[++i];
        } else if (a == "--bitacora") {
            op.bitacora = true;
        } else if (!a.empty() && a[0] == '-') {
            op.error = "opcion desconocida: " + a;
            return op;
        } else if (op.escenario.empty()) {
            op.escenario = a;
        } else {
            op.error = "sobra el argumento: " + a;
            return op;
        }
    }
    if (op.escenario.empty()) {
        op.error = "falta el archivo de escenario";
        return op;
    }
    op.valida = true;
    return op;
}

// Un trabajador que falló ya avisó al Maestro (TAG_ABORT) y el Maestro aborta
// todo el clúster con MPI_Abort. Si por algún motivo eso no ocurre, el
// trabajador aborta por su cuenta para no dejar procesos colgados.
[[noreturn]] void esperarAbortoDelMaestro(int codigo) {
    std::this_thread::sleep_for(std::chrono::seconds(10));
    mpi::MpiEnvironment::abortAll(codigo != 0 ? codigo : 1);
}

} // namespace

int main(int argc, char** argv) {
    mpi::MpiEnvironment env(argc, argv);  // MPI_Init_thread(MPI_THREAD_MULTIPLE) ... MPI_Finalize

    const Opciones op = leerOpciones(argc, argv);
    if (!op.valida) {
        // Todos los rangos reciben los mismos argumentos: todos salen igual, sin colectivas.
        if (env.isMaster()) {
            std::fprintf(stderr, "render_cluster: %s\n", op.error.c_str());
            std::fprintf(stderr, "Uso: mpirun -np K ./render_cluster escenario.work "
                                 "[--base-ms MS] [--csv archivo] [--bitacora]   (K >= 3)\n");
        }
        return 1;
    }
    if (env.size() < 3) {
        if (env.isMaster()) {
            std::fprintf(stderr, "render_cluster: se necesitan al menos 3 procesos MPI "
                                 "(Maestro + Trabajador + Colector); hay %d\n", env.size());
        }
        return 1;
    }

    try {
        mpi::PacketSerializer serializer;
        mpi::MpiCommunicator  comm(env, serializer);

        if (env.isMaster()) {
            std::printf("=== CLUSTER DE RENDERIZADO | %d procesos MPI | %d trabajador(es) | escenario: %s ===\n",
                        env.size(), env.workerCount(), op.escenario.c_str());
            std::printf("Soporte de hilos MPI: %s%s\n",
                        mpi::MpiEnvironment::threadLevelName(env.providedThreadLevel()),
                        comm.serialized() ? " (llamadas MPI serializadas con mutex)" : "");
            std::fflush(stdout);
        }

        telemetry::TelemetryAggregator tele(comm);
        if (op.baseMs > 0.0) {
            tele.fijarTiempoBase(op.baseMs);
        }
        tele.sincronizarInicio();  // barrera: el reloj parte igual en todos

        telemetry::TelemetriaLocal local;

        if (env.isMaster()) {
            master::ClusterMaster maestro(comm, op.escenario);
            maestro.run();  // ante una falla aborta el clúster; no lanza
        } else if (env.isCollector()) {
            tele.recolectar();
        } else {
            worker::EngineAdapter motor;
            worker::CanalMpi      canal(comm, env.collectorRank());
            worker::RenderWorkerNode nodo(canal, motor);

            const auto fin = nodo.ejecutar();
            if (fin != worker::RenderWorkerNode::Final::TERMINADO) {
                esperarAbortoDelMaestro(1);
            }
            const auto& r   = nodo.resumen();
            local.chunks     = r.chunks;
            local.paquetes   = r.paquetes;
            local.normaMalla = r.normaMalla;
            local.energia    = r.energia;
            local.computoMs  = r.tiempoMs;
        }

        // Reducción global (colectiva: participan todos los rangos).
        const auto reporte = tele.reducir(local);
        if (reporte) {
            if (op.bitacora) {
                tele.bitacora().imprimir(stdout, telemetry::ClusterBitacora::Orden::POR_RANGO);
            }
            telemetry::TelemetryAggregator::imprimir(*reporte, stdout);
            if (!op.csv.empty()) {
                if (tele.bitacora().exportarCsv(op.csv)) {
                    std::printf("Bitacora exportada a %s\n", op.csv.c_str());
                } else {
                    std::fprintf(stderr, "No se pudo escribir %s\n", op.csv.c_str());
                }
            }
            if (!reporte->consistente) {
                std::fprintf(stderr, "ADVERTENCIA: la bitacora del Colector no calza con la reduccion global\n");
            }
        }
        comm.barrier();  // nadie llama a MPI_Finalize mientras el Colector imprime
    } catch (const std::exception& e) {
        std::fprintf(stderr, "[Rank %d] Error fatal: %s\n", env.rank(), e.what());
        mpi::MpiEnvironment::abortAll(1);
    }
    return 0;
}
