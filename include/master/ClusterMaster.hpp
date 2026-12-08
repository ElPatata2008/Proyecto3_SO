#pragma once
#include "mpi/MpiCommunicator.hpp"
#include <string>
#include <utility>

namespace cluster::master {
//Lee el escenario, reparte lotes a los trabajadores bajo demanda y contrtola terminación de cluster
class ClusterMaster {
public:
    ClusterMaster(mpi::MpiCommunicator& comm, std::string workFile)
        : comm_(comm), workFile_(std::move(workFile)) {}

    // Corre hasta que todos los lotes terminan y cada trabajador recibió
    // TAG_STOP. Ante cualquier falla aborta todo el clúster, nunca lanza
    // excepciones hacia afuera.
    void run();

private:
//lee .work y devuelve un workChunk base
    static mpi::WorkChunk loadScenario(const std::string& path);

    mpi::MpiCommunicator& comm_;
    std::string workFile_;
};

} // namespace cluster::master