// =============================================================================
// MpiEnvironment.hpp  —  Módulo Alumno 1: Transporte y Serialización MPI
// -----------------------------------------------------------------------------
// Encapsula el ciclo de vida de MPI con RAII (Resource Acquisition Is
// Initialization):
//   * El constructor llama a MPI_Init_thread pidiendo MPI_THREAD_MULTIPLE.
//   * El destructor llama a MPI_Finalize automáticamente.
// Así es imposible olvidar MPI_Finalize, incluso si el programa sale por una
// excepción.
//
// Debe existir UN SOLO objeto MpiEnvironment por proceso, creado al inicio de
// main() y antes que cualquier otro objeto que use MPI:
//
//     int main(int argc, char** argv) {
//         cluster::mpi::MpiEnvironment env(argc, argv);
//         ...
//     }   // <- aquí se llama MPI_Finalize
// =============================================================================
#pragma once

#include <mpi.h>
#include <string>

namespace cluster::mpi {

class MpiEnvironment {
public:
    // Inicializa MPI. Lanza std::logic_error si ya existe otro MpiEnvironment
    // y MpiError si MPI_Init_thread falla.
    MpiEnvironment(int& argc, char**& argv,
                   int requestedThreadLevel = MPI_THREAD_MULTIPLE);

    // Finaliza MPI (si nadie lo hizo antes). Nunca lanza excepciones.
    ~MpiEnvironment();

    // No se puede copiar ni mover: solo debe existir un "dueño" de MPI.
    MpiEnvironment(const MpiEnvironment&)            = delete;
    MpiEnvironment& operator=(const MpiEnvironment&) = delete;
    MpiEnvironment(MpiEnvironment&&)                 = delete;
    MpiEnvironment& operator=(MpiEnvironment&&)      = delete;

    // --- Información del proceso ------------------------------------------
    int rank() const noexcept { return rank_; }
    int size() const noexcept { return size_; }
    const std::string& processorName() const noexcept { return processorName_; }

    // --- Roles según la topología del enunciado (sección 2.1) --------------
    bool isMaster()    const noexcept { return rank_ == 0; }
    bool isCollector() const noexcept { return rank_ == size_ - 1; }
    bool isWorker()    const noexcept { return !isMaster() && !isCollector(); }
    int  collectorRank() const noexcept { return size_ - 1; }
    int  workerCount()   const noexcept { return size_ >= 3 ? size_ - 2 : 0; }

    // --- Soporte multihilo ---------------------------------------------------
    int  providedThreadLevel() const noexcept { return provided_; }
    // true si MPI permite que varios hilos hagan llamadas MPI a la vez.
    // Si es false, MpiCommunicator serializa las llamadas con un std::mutex.
    bool threadMultipleSupported() const noexcept {
        return provided_ >= MPI_THREAD_MULTIPLE;
    }
    static const char* threadLevelName(int level) noexcept;

    // Lanza std::runtime_error si hay menos procesos que los necesarios
    // (el enunciado exige K >= 3: Maestro + al menos 1 Trabajador + Colector).
    void requireMinProcesses(int minimum) const;

    // Reloj de alta resolución de MPI, en segundos.
    static double wtime() noexcept { return MPI_Wtime(); }

    // Termina TODOS los procesos del clúster (uso ante fallas irrecuperables).
    [[noreturn]] static void abortAll(int errorCode) noexcept;

private:
    int provided_ = MPI_THREAD_SINGLE;
    int rank_     = 0;
    int size_     = 1;
    std::string processorName_;
};

} // namespace cluster::mpi
