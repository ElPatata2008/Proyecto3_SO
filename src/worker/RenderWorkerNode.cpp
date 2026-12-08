// =============================================================================
// RenderWorkerNode.cpp  —  Módulo Bastián (Alumno 3): Nodo Trabajador y Adaptador
// =============================================================================
#include "worker/RenderWorkerNode.hpp"
#include "mpi/MpiTags.hpp"

#include <exception>
#include <string>

namespace cluster::worker {

using namespace cluster::mpi;

namespace {
constexpr int ERROR_INTERNO = -5;   // * mismo valor que PIPELINE_ERR_INTERNO
constexpr int ERROR_ESTADO  = -1;   // * mismo valor que PIPELINE_ERR_ESTADO
} // namespace

RenderWorkerNode::RenderWorkerNode(CanalTrabajador& canal, ProcesadorChunks& motor)
    : canal_(canal), motor_(motor) {}

// ! Una excepción sin atrapar dejaría al Maestro esperando un DONE que nunca llega
ResultadoLote RenderWorkerNode::procesarSeguro(const WorkChunk& chunk) {
    ResultadoLote r;
    r.resultado.chunkId = chunk.chunkId;
    try {
        return motor_.procesar(chunk);
    } catch (const std::exception& e) {
        r.error = std::string("excepción en el nodo: ") + e.what();
    } catch (...) {
        r.error = "excepción desconocida en el nodo";
    }
    r.resultado.status = ERROR_INTERNO;
    return r;
}

RenderWorkerNode::Final RenderWorkerNode::ejecutar() {
    for (;;) {
        Orden orden = canal_.recibirOrden();

        switch (orden.tag) {
        case TAG_WORK: {
            ResultadoLote lote = procesarSeguro(orden.chunk);
            lote.resultado.workerRank = canal_.rango();

            // ! Si el motor falla se avisa al Maestro y se sale: no se vuelve a esperar mensajes
            if (lote.resultado.status != 0) {
                canal_.enviarAborto(lote.resultado.status, orden.chunk.chunkId, lote.error);
                return Final::FALLA_LOCAL;
            }

            totales_.chunks     += 1;
            totales_.paquetes   += lote.resultado.packets;
            totales_.normaMalla += lote.resultado.meshNorm;
            totales_.energia    += lote.resultado.kineticEnergy;
            totales_.tiempoMs   += lote.resultado.elapsedMs;

            canal_.enviarResultado(lote.resultado);
            break;
        }
        case TAG_STOP:
            return Final::TERMINADO;

        case TAG_ABORT:
            return Final::ABORTADO_POR_MAESTRO;

        default:
            canal_.enviarAborto(ERROR_ESTADO, -1,
                                "etiqueta MPI desconocida: " + std::to_string(orden.tag));
            return Final::FALLA_LOCAL;
        }
    }
}

} // namespace cluster::worker
