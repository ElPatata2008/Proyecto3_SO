// =============================================================================
// CanalTrabajador.hpp  —  Módulo Bastián (Alumno 3): Nodo Trabajador y Adaptador
// =============================================================================
#pragma once

#include "mpi/Packets.hpp"

#include <string>

namespace cluster::worker {

struct Orden {
    int tag = 0;                       // * TAG_WORK, TAG_STOP o TAG_ABORT
    cluster::mpi::WorkChunk chunk{};   // * solo se usa con TAG_WORK
};

// ^ Lo que el nodo necesita de la red. La versión real es CanalMpi;
// ^ las pruebas usan una falsa (sin MPI).
class CanalTrabajador {
public:
    virtual ~CanalTrabajador() = default;

    virtual int rango() const = 0;

    // * Bloquea hasta que llegue algo del Maestro
    virtual Orden recibirOrden() = 0;

    // * Lote listo: al Colector (TAG_RESULT) y al Maestro (TAG_DONE)
    virtual void enviarResultado(const cluster::mpi::ChunkResult& resultado) = 0;

    // * Falla del nodo: AbortNotice al Maestro (TAG_ABORT)
    virtual void enviarAborto(int codigo, int chunkId, const std::string& texto) = 0;
};

} // namespace cluster::worker
