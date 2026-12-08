// =============================================================================
// test_engine_adapter.cpp  —  Módulo Bastián (Alumno 3): Nodo Trabajador y Adaptador
// ^ EngineAdapter contra la libpipeline_engine.so real (sin MPI)
// =============================================================================
#include "Verificar.hpp"
#include "worker/EngineAdapter.hpp"

#include <stdexcept>

using namespace cluster::mpi;
using namespace cluster::worker;

static WorkChunk lote(int id, int alfa, int paqAlfa, int beta, int paqBeta, int gamma) {
    WorkChunk c;
    c.chunkId = id;
    c.queueCapacity = 4;
    c.gammaThreads = gamma;
    c.gammaDispatchMs = 0;
    c.alfaThreads = alfa;
    c.alfaPacketsPerChunk = paqAlfa;
    c.betaThreads = beta;
    c.betaPacketsPerChunk = paqBeta;
    return c;
}

int main() {
    std::printf("[adapter] pipeline_get_metrics disponible: %s\n",
                EngineAdapter::tieneMetricas() ? "sí" : "no (métricas en 0)");

    EngineAdapter adaptador;

    // * 1) Solo un adaptador por proceso
    bool lanzo = false;
    try { EngineAdapter otro; } catch (const std::logic_error&) { lanzo = true; }
    VERIFICAR(lanzo);

    // * 2) Tres lotes seguidos con el mismo motor
    for (int i = 1; i <= 3; ++i) {
        ResultadoLote r = adaptador.procesar(lote(i, 1, 5, 1, 5, 2));
        std::printf("[adapter] chunk %d -> %d paquetes, estado %d, %.1f ms\n",
                    r.resultado.chunkId, r.resultado.packets, r.resultado.status, r.resultado.elapsedMs);
        VERIFICAR(r.resultado.chunkId == i);
        VERIFICAR(r.resultado.status == 0);
        VERIFICAR(r.resultado.packets == 10);
        VERIFICAR(r.resultado.elapsedMs > 0.0);
    }

    // * 3) Lote inválido (0 Gamma): error sin excepción
    ResultadoLote malo = adaptador.procesar(lote(99, 1, 5, 1, 5, 0));
    std::printf("[adapter] chunk malo -> estado %d (%s)\n", malo.resultado.status, malo.error.c_str());
    VERIFICAR(malo.resultado.status == -2);
    VERIFICAR(!malo.error.empty());

    // * 4) Capacidad 0: se rechaza antes de llamar a la .so
    WorkChunk sinCola = lote(98, 1, 1, 0, 0, 1);
    sinCola.queueCapacity = 0;
    VERIFICAR(adaptador.procesar(sinCola).resultado.status == -2);

    // * 5) Después de los errores el motor sigue funcionando
    ResultadoLote otraVez = adaptador.procesar(lote(4, 0, 0, 2, 3, 1));
    VERIFICAR(otraVez.resultado.status == 0);
    VERIFICAR(otraVez.resultado.packets == 6);

    // * 6) Lote vacío (0 paquetes) también es válido
    ResultadoLote vacio = adaptador.procesar(lote(5, 0, 0, 0, 0, 1));
    VERIFICAR(vacio.resultado.status == 0);
    VERIFICAR(vacio.resultado.packets == 0);

    std::printf("[adapter] %s\n", g_fallas == 0 ? "OK" : "CON FALLAS");
    return g_fallas == 0 ? 0 : 1;
}
