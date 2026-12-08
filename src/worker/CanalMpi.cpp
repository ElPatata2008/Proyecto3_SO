// =============================================================================
// CanalMpi.cpp  —  Módulo Bastián (Alumno 3): Nodo Trabajador y Adaptador
// =============================================================================
#include "worker/CanalMpi.hpp"

#include <stdexcept>

namespace cluster::worker {

using namespace cluster::mpi;

CanalMpi::CanalMpi(MpiCommunicator& comm, int rangoColector)
    : comm_(comm), rangoColector_(rangoColector) {}

Orden CanalMpi::recibirOrden() {
    Message msg = comm_.probe(MASTER_RANK);

    Orden orden;
    orden.tag = msg.tag;
    switch (msg.tag) {
    case TAG_WORK:
        comm_.receive(msg, orden.chunk);
        break;
    case TAG_STOP:
        comm_.receiveSignal(msg);
        break;
    case TAG_ABORT:
        // * Puede venir con AbortNotice o vacío; si viene vacío, receive() lo saca igual y lanza
        try {
            AbortNotice aviso;
            comm_.receive(msg, aviso);
        } catch (const std::runtime_error&) {}
        break;
    default:
        // * Etiqueta desconocida: se saca de la cola y el nodo la trata como error
        try { comm_.receiveSignal(msg); } catch (const std::runtime_error&) {}
        break;
    }
    return orden;
}

void CanalMpi::enviarResultado(const ChunkResult& resultado) {
    // * Primero al Colector: cuando el Maestro ve el último DONE, el resultado ya va en camino
    comm_.send(resultado, rangoColector_, TAG_RESULT);
    comm_.send(resultado, MASTER_RANK, TAG_DONE);
}

void CanalMpi::enviarAborto(int codigo, int chunkId, const std::string& texto) {
    comm_.sendAbort(MASTER_RANK, codigo, chunkId, texto);
}

} // namespace cluster::worker
