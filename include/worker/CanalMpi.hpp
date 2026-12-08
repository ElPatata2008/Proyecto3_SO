// =============================================================================
// CanalMpi.hpp  —  Módulo Bastián (Alumno 3): Nodo Trabajador y Adaptador
// =============================================================================
#pragma once

#include "mpi/MpiCommunicator.hpp"
#include "worker/CanalTrabajador.hpp"

namespace cluster::worker {

// ^ CanalTrabajador sobre el MpiCommunicator de Pedro
class CanalMpi : public CanalTrabajador {
public:
    CanalMpi(cluster::mpi::MpiCommunicator& comm, int rangoColector);

    int rango() const override { return comm_.rank(); }
    Orden recibirOrden() override;
    void enviarResultado(const cluster::mpi::ChunkResult& resultado) override;
    void enviarAborto(int codigo, int chunkId, const std::string& texto) override;

private:
    cluster::mpi::MpiCommunicator& comm_;
    int rangoColector_;
};

} // namespace cluster::worker
