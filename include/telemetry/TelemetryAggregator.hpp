// =============================================================================
// TelemetryAggregator.hpp  —  Módulo Alumno 5: Telemetría y Reducción Global
// -----------------------------------------------------------------------------
// Rol del rango K-1 (Colector). Dos fases:
//
//   1. recolectar()  (solo el Colector)
//      Recibe un ChunkResult (TAG_RESULT) por cada lote terminado y lo anota
//      en la ClusterBitacora. El Maestro le avisa con TAG_STOP (o TAG_ABORT)
//      cuántos lotes hubo en total; recolectar() sigue recibiendo hasta tener
//      todos, aunque el aviso llegue antes que los últimos resultados (MPI no
//      garantiza orden entre emisores distintos).
//
//   2. reducir(local)  (TODOS los rangos, es colectiva)
//      Cada rango aporta sus totales locales. Con MPI_Reduce se suman las
//      métricas globales y con MPI_Gather se arma la tabla por rango. Solo el
//      Colector recibe el ReporteCluster; el resto recibe std::nullopt.
//
// Uso típico en main():
//     TelemetryAggregator tele(comm);
//     tele.sincronizarInicio();                  // todos (barrera + reloj)
//     if (env.isCollector()) tele.recolectar();
//     auto rep = tele.reducir(local);            // todos
//     if (rep) TelemetryAggregator::imprimir(*rep, stdout);
// =============================================================================
#pragma once

#include "mpi/MpiCommunicator.hpp"
#include "telemetry/ClusterBitacora.hpp"

#include <cstdio>
#include <optional>
#include <vector>

namespace cluster::telemetry {

// Lo que cada rango aporta a la reducción (los trabajadores sus lotes;
// Maestro y Colector aportan ceros).
struct TelemetriaLocal {
    int       chunks     = 0;
    long long paquetes   = 0;
    double    normaMalla = 0.0;
    double    energia    = 0.0;
    double    computoMs  = 0.0;  // tiempo de motor acumulado
};

struct ResumenRango {
    int       rango      = -1;
    int       chunks     = 0;
    long long paquetes   = 0;
    double    normaMalla = 0.0;
    double    energia    = 0.0;
    double    computoMs  = 0.0;
    double    paredMs    = 0.0;  // tiempo de pared de ese rango hasta reducir()
};

struct ReporteCluster {
    int       nodos            = 0;  // procesos MPI
    int       trabajadores     = 0;
    int       chunksEsperados  = 0;  // lo que avisó el Maestro
    int       chunksProcesados = 0;  // suma reportada por los trabajadores
    long long paquetes         = 0;
    double    normaMalla       = 0.0;
    double    energia          = 0.0;
    double    computoMs        = 0.0;
    double    tiempoMs         = 0.0;  // tiempo total distribuido (máximo de pared)
    bool      consistente      = false;  // bitácora == reducción, sin duplicados
    bool      abortado         = false;
    bool      speedupMedido    = false;  // true si se dio el tiempo base de 1 trabajador
    double    speedup          = 0.0;
    std::vector<ResumenRango> porRango;
};

class TelemetryAggregator {
public:
    explicit TelemetryAggregator(cluster::mpi::MpiCommunicator& comm);

    // Tiempo (ms) de la misma escena con 1 trabajador, para el speedup.
    // Si no se fija, el speedup se estima como cómputo total / tiempo total.
    void fijarTiempoBase(double ms) noexcept { tiempoBaseMs_ = ms; }

    // Colectiva: barrera y marca el instante 0 en todos los rangos.
    void sincronizarInicio();

    // Solo el Colector. Retorna cuántos resultados recibió.
    // Lanza std::logic_error si se llama desde otro rango.
    int recolectar();

    // Colectiva. Retorna el reporte solo en el Colector.
    std::optional<ReporteCluster> reducir(const TelemetriaLocal& local);

    const ClusterBitacora& bitacora() const noexcept { return bitacora_; }

    static void imprimir(const ReporteCluster& reporte, std::FILE* salida);

private:
    double msDesdeInicio() const;

    cluster::mpi::MpiCommunicator& comm_;
    ClusterBitacora                bitacora_;
    double                         inicio_       = 0.0;  // MPI_Wtime en segundos
    double                         tiempoBaseMs_ = 0.0;
    int                            esperados_    = -1;
    bool                           abortado_     = false;
};

} // namespace cluster::telemetry
