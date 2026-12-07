// =============================================================================
// MpiEnvironment.cpp  —  Módulo Alumno 1: Transporte y Serialización MPI
// =============================================================================
#include "mpi/MpiEnvironment.hpp"
#include "mpi/MpiError.hpp"

#include <atomic>
#include <cstdlib>
#include <stdexcept>

namespace cluster::mpi {

namespace {
// Impide crear dos MpiEnvironment en el mismo proceso.
std::atomic<bool> g_instanceAlive{false};
} // namespace

MpiEnvironment::MpiEnvironment(int& argc, char**& argv, int requestedThreadLevel) {
    if (g_instanceAlive.exchange(true)) {
        throw std::logic_error("MpiEnvironment: ya existe una instancia en este proceso");
    }

    int alreadyInitialized = 0;
    MPI_Initialized(&alreadyInitialized);
    if (alreadyInitialized) {
        g_instanceAlive = false;
        throw std::logic_error("MpiEnvironment: MPI ya fue inicializado fuera de esta clase");
    }

    int rc = MPI_Init_thread(&argc, &argv, requestedThreadLevel, &provided_);
    if (rc != MPI_SUCCESS) {
        g_instanceAlive = false;
        throw MpiError("MPI_Init_thread", rc);
    }

    // Que los errores MPI se devuelvan como códigos (y los convirtamos en
    // excepciones con checkMpi) en vez de abortar el programa sin explicación.
    MPI_Comm_set_errhandler(MPI_COMM_WORLD, MPI_ERRORS_RETURN);

    MPI_Comm_rank(MPI_COMM_WORLD, &rank_);
    MPI_Comm_size(MPI_COMM_WORLD, &size_);

    char name[MPI_MAX_PROCESSOR_NAME];
    int len = 0;
    MPI_Get_processor_name(name, &len);
    processorName_.assign(name, static_cast<std::size_t>(len));
}

MpiEnvironment::~MpiEnvironment() {
    int finalized = 0;
    MPI_Finalized(&finalized);
    if (!finalized) {
        MPI_Finalize();
    }
    g_instanceAlive = false;
}

const char* MpiEnvironment::threadLevelName(int level) noexcept {
    switch (level) {
        case MPI_THREAD_SINGLE:     return "MPI_THREAD_SINGLE";
        case MPI_THREAD_FUNNELED:   return "MPI_THREAD_FUNNELED";
        case MPI_THREAD_SERIALIZED: return "MPI_THREAD_SERIALIZED";
        case MPI_THREAD_MULTIPLE:   return "MPI_THREAD_MULTIPLE";
        default:                    return "DESCONOCIDO";
    }
}

void MpiEnvironment::requireMinProcesses(int minimum) const {
    if (size_ < minimum) {
        throw std::runtime_error(
            "Se necesitan al menos " + std::to_string(minimum) +
            " procesos MPI (hay " + std::to_string(size_) + "). Use mpirun -np " +
            std::to_string(minimum));
    }
}

void MpiEnvironment::abortAll(int errorCode) noexcept {
    MPI_Abort(MPI_COMM_WORLD, errorCode);
    std::abort();  // MPI_Abort no debería retornar; por si acaso.
}

} // namespace cluster::mpi
