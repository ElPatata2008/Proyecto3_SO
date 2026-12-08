// =============================================================================
// EngineAdapter.cpp  —  Módulo Bastián (Alumno 3): Nodo Trabajador y Adaptador
// =============================================================================
#include "worker/EngineAdapter.hpp"
#include "pipeline_api.h"

#include <chrono>
#include <stdexcept>
#include <string>

// ! Provisorio hasta que Benja agregue pipeline_get_metrics() a pipeline_api.h.
// ! Símbolo débil: si la .so no la trae, queda en nullptr y las métricas salen en 0.
// ! Cuando exista, compilar con -DPIPELINE_TIENE_METRICAS (y este bloque deja de usarse).
#ifndef PIPELINE_TIENE_METRICAS
extern "C" {
typedef struct {
    int    paquetes;
    double norma_malla;       /* acumulado de Alfa (CUDA) */
    double energia_cinetica;  /* acumulado de Beta (OpenMP) */
} pipeline_metrics_t;

int pipeline_get_metrics(pipeline_metrics_t* salida) __attribute__((weak));
}
#endif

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
    return pipeline_get_metrics != nullptr;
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
    if (pipeline_get_metrics != nullptr) {
        pipeline_metrics_t m{};
        if (pipeline_get_metrics(&m) == PIPELINE_OK) {
            r.meshNorm      = m.norma_malla;
            r.kineticEnergy = m.energia_cinetica;
        }
    }
    r.elapsedMs = msDesde(inicio);
    return salida;
}

} // namespace cluster::worker
