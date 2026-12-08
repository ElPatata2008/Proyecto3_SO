// =============================================================================
// EngineAdapter.hpp  —  Módulo Bastián (Alumno 3): Nodo Trabajador y Adaptador
// =============================================================================
#pragma once

#include "worker/ProcesadorChunks.hpp"

#include <atomic>

namespace cluster::worker {

// ^ Adapter sobre la API en C de libpipeline_engine.so:
// ^ init -> set_dispatch_time -> start -> wait_and_destroy -> get_metrics
// ! La .so tiene un solo motor por proceso: solo puede existir un EngineAdapter a la vez
class EngineAdapter : public ProcesadorChunks {
public:
    EngineAdapter();   // * lanza std::logic_error si ya hay otro
    ~EngineAdapter() override;

    EngineAdapter(const EngineAdapter&)            = delete;
    EngineAdapter& operator=(const EngineAdapter&) = delete;

    ResultadoLote procesar(const cluster::mpi::WorkChunk& chunk) override;

    // * true si la .so ya trae pipeline_get_metrics()
    static bool tieneMetricas();

private:
    static std::atomic<bool> hayInstancia_;
};

} // namespace cluster::worker
