// =============================================================================
// RenderWorkerNode.hpp  —  Módulo Bastián (Alumno 3): Nodo Trabajador y Adaptador
// =============================================================================
#pragma once

#include "worker/CanalTrabajador.hpp"
#include "worker/ProcesadorChunks.hpp"

namespace cluster::worker {

// ^ Bucle de los rangos 1 .. K-2: recibe lotes, los procesa y reporta.
// ^ Termina con TAG_STOP, con TAG_ABORT o cuando falla el motor.
class RenderWorkerNode {
public:
    enum class Final { TERMINADO, ABORTADO_POR_MAESTRO, FALLA_LOCAL };

    // * Totales del nodo, para la reducción del Colector
    struct Resumen {
        int       chunks     = 0;
        long long paquetes   = 0;
        double    normaMalla = 0.0;
        double    energia    = 0.0;
        double    tiempoMs   = 0.0;
    };

    RenderWorkerNode(CanalTrabajador& canal, ProcesadorChunks& motor);

    Final ejecutar();

    const Resumen& resumen() const noexcept { return totales_; }

private:
    ResultadoLote procesarSeguro(const cluster::mpi::WorkChunk& chunk);

    CanalTrabajador&  canal_;
    ProcesadorChunks& motor_;
    Resumen           totales_;
};

} // namespace cluster::worker
