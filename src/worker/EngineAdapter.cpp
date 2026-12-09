// =============================================================================
// EngineAdapter.cpp  —  Módulo Bastián (Alumno 3): Nodo Trabajador y Adaptador
// =============================================================================
#include "worker/EngineAdapter.hpp"
#include "pipeline_api.h"

#include <chrono>
#include <stdexcept>
#include <string>

// * pipeline_get_metrics() y pipeline_metrics_t vienen de pipeline_api.h (Alumno 4)

namespace cluster::worker {

using cluster::mpi::ChunkResult;
using cluster::mpi::WorkChunk;

std::atomic<bool> EngineAdapter::hayInstancia_{false};

namespace {
double msDesde(std::chrono::steady_clock::time_point inicio) {
    using namespace std::chrono;
    return duration<double, std::milli>(steady_clock::now() - inicio).count();
}
} // namespace

EngineAdapter::EngineAdapter() {
    bool esperado = false;
    if (!hayInstancia_.compare_exchange_strong(esperado, true)) {
        throw std::logic_error("EngineAdapter: ya existe otro adaptador en este proceso");
    }
}

EngineAdapter::~EngineAdapter() {
    hayInstancia_.store(false);
}

bool EngineAdapter::tieneMetricas() {
    return true;  // * la .so ya exporta pipeline_get_metrics()
}

ResultadoLote EngineAdapter::procesar(const WorkChunk& chunk) {
    ResultadoLote salida;
    ChunkResult& r = salida.resultado;
    r.chunkId = chunk.chunkId;
    const auto inicio = std::chrono::steady_clock::now();

    // * Si falla después de init, igual se llama a wait_and_destroy para dejar el motor limpio
    auto fallar = [&](int codigo, bool destruir) {
        salida.error = pipeline_last_error();
        if (destruir) pipeline_wait_and_destroy();
        r.status    = codigo;
        r.packets   = 0;
        r.elapsedMs = msDesde(inicio);
        return salida;
    };

    if (chunk.queueCapacity <= 0) {
        r.status = PIPELINE_ERR_PARAM;
        salida.error = "la capacidad de la cola local debe ser mayor que 0";
        return salida;
    }

    int codigo = pipeline_init(static_cast<size_t>(chunk.queueCapacity));
    if (codigo != PIPELINE_OK) return fallar(codigo, false);

    // * gammaDispatchMs va tal cual: la .so lo interpreta en sus unidades de tiempo
    codigo = pipeline_set_dispatch_time(chunk.gammaDispatchMs);
    if (codigo != PIPELINE_OK) return fallar(codigo, true);

    codigo = pipeline_start(chunk.alfaThreads, chunk.alfaPacketsPerChunk,
                            chunk.betaThreads, chunk.betaPacketsPerChunk,
                            chunk.gammaThreads);
    if (codigo != PIPELINE_OK) return fallar(codigo, true);

    // * Bloquea mientras corren las hebras Alfa, Beta y Gamma
    const int despachados = pipeline_wait_and_destroy();
    if (despachados < 0) return fallar(despachados, false);

    r.packets = despachados;
    pipeline_metrics_t m{};
    if (pipeline_get_metrics(&m) == PIPELINE_OK) {
        r.meshNorm      = m.norma_malla;
        r.kineticEnergy = m.energia_cinetica;
    }
    r.elapsedMs = msDesde(inicio);
    return salida;
}

} // namespace cluster::worker
