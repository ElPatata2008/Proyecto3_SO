// =============================================================================
// ProcesadorChunks.hpp  —  Módulo Bastián (Alumno 3): Nodo Trabajador y Adaptador
// =============================================================================
#pragma once

#include "mpi/Packets.hpp"

#include <string>

namespace cluster::worker {

// * Resultado de un lote. Si resultado.status != 0, en error va el motivo
struct ResultadoLote {
    cluster::mpi::ChunkResult resultado;
    std::string error;
};

// ^ Lo que el nodo necesita para procesar un lote.
// ^ La versión real es EngineAdapter; las pruebas usan una falsa (sin GPU).
class ProcesadorChunks {
public:
    virtual ~ProcesadorChunks() = default;

    // ! No debe lanzar excepciones: las fallas van en status y error
    virtual ResultadoLote procesar(const cluster::mpi::WorkChunk& chunk) = 0;
};

} // namespace cluster::worker
