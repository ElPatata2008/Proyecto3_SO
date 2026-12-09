// =============================================================================
// TelemetryAggregator.cpp  —  Módulo Alumno 5: Telemetría y Reducción Global
// =============================================================================
#include "telemetry/TelemetryAggregator.hpp"

#include "mpi/MpiEnvironment.hpp"
#include "mpi/MpiTags.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

namespace cluster::telemetry {

using namespace cluster::mpi;

TelemetryAggregator::TelemetryAggregator(MpiCommunicator& comm) : comm_(comm) {
    inicio_ = MpiEnvironment::wtime();
}

void TelemetryAggregator::sincronizarInicio() {
    comm_.barrier();
    inicio_ = MpiEnvironment::wtime();
}

double TelemetryAggregator::msDesdeInicio() const {
    return (MpiEnvironment::wtime() - inicio_) * 1000.0;
}

int TelemetryAggregator::recolectar() {
    const int colector = comm_.size() - 1;
    if (comm_.rank() != colector) {
        throw std::logic_error("TelemetryAggregator::recolectar: solo lo puede llamar el Colector (rango " +
                               std::to_string(colector) + ")");
    }

    int recibidos = 0;
    // Mientras no se sepa el total (esperados_ < 0) se sigue recibiendo.
    while (esperados_ < 0 || recibidos < esperados_) {
        Message msg = comm_.probe(MPI_ANY_SOURCE, MPI_ANY_TAG);

        if (msg.tag == TAG_RESULT) {
            ChunkResult r;
            comm_.receive(msg, r);
            bitacora_.registrar(r, msDesdeInicio());
            ++recibidos;
        } else if ((msg.tag == TAG_STOP || msg.tag == TAG_ABORT) && msg.source == MASTER_RANK) {
            int total = 0;
            comm_.receive(msg, total);
            esperados_ = total;
            abortado_  = abortado_ || msg.tag == TAG_ABORT;
        } else {
            throw std::runtime_error("Colector: mensaje inesperado (etiqueta " + std::to_string(msg.tag) +
                                     ", origen " + std::to_string(msg.source) + ")");
        }
    }
    return recibidos;
}

std::optional<ReporteCluster> TelemetryAggregator::reducir(const TelemetriaLocal& local) {
    const int colector = comm_.size() - 1;
    const double paredMs = msDesdeInicio();

    // --- MPI_Reduce: totales globales ------------------------------------------
    const int       chunks    = comm_.reduceSum(local.chunks, colector);
    const long long paquetes  = comm_.reduceSum(local.paquetes, colector);
    const double    norma     = comm_.reduceSum(local.normaMalla, colector);
    const double    energia   = comm_.reduceSum(local.energia, colector);
    const double    computoMs = comm_.reduceSum(local.computoMs, colector);

    // --- MPI_Gather: tabla por rango -------------------------------------------
    const std::vector<int>       chunksPor   = comm_.gather(local.chunks, colector);
    const std::vector<long long> paquetesPor = comm_.gather(local.paquetes, colector);
    const std::vector<double>    normaPor    = comm_.gather(local.normaMalla, colector);
    const std::vector<double>    energiaPor  = comm_.gather(local.energia, colector);
    const std::vector<double>    computoPor  = comm_.gather(local.computoMs, colector);
    const std::vector<double>    paredPor    = comm_.gather(paredMs, colector);

    if (comm_.rank() != colector) {
        return std::nullopt;
    }

    ReporteCluster rep;
    rep.nodos            = comm_.size();
    rep.trabajadores     = std::max(0, comm_.size() - 2);
    rep.chunksEsperados  = esperados_ < 0 ? 0 : esperados_;
    rep.chunksProcesados = chunks;
    rep.paquetes         = paquetes;
    rep.normaMalla       = norma;
    rep.energia          = energia;
    rep.computoMs        = computoMs;
    rep.abortado         = abortado_;

    for (int r = 0; r < comm_.size(); ++r) {
        ResumenRango fila;
        fila.rango      = r;
        fila.chunks     = chunksPor[r];
        fila.paquetes   = paquetesPor[r];
        fila.normaMalla = normaPor[r];
        fila.energia    = energiaPor[r];
        fila.computoMs  = computoPor[r];
        fila.paredMs    = paredPor[r];
        rep.porRango.push_back(fila);
        rep.tiempoMs = std::max(rep.tiempoMs, fila.paredMs);
    }

    // Lo que reportan los trabajadores debe calzar con lo que anotó el Colector.
    const TotalesBitacora t = bitacora_.totales();
    const double tolerancia = 1e-9 * std::max(1.0, std::fabs(norma) + std::fabs(energia));
    rep.consistente = t.chunks == chunks && t.paquetes == paquetes &&
                      std::fabs(t.normaMalla - norma) <= tolerancia &&
                      std::fabs(t.energia - energia) <= tolerancia &&
                      chunks == rep.chunksEsperados && !bitacora_.hayDuplicados();

    if (tiempoBaseMs_ > 0.0 && rep.tiempoMs > 0.0) {
        rep.speedupMedido = true;
        rep.speedup       = tiempoBaseMs_ / rep.tiempoMs;
    } else if (rep.tiempoMs > 0.0) {
        rep.speedup = rep.computoMs / rep.tiempoMs;  // estimación
    }
    return rep;
}

void TelemetryAggregator::imprimir(const ReporteCluster& rep, std::FILE* salida) {
    std::fprintf(salida, "\n=== REPORTE CONSOLIDADO CLUSTER (%d NODOS MPI) ===\n", rep.nodos);
    std::fprintf(salida, "Chunks procesados : %d / %d | Paquetes totales : %lld\n", rep.chunksProcesados,
                 rep.chunksEsperados, rep.paquetes);
    std::fprintf(salida, "Norma Geometrica Global (CUDA) : %.3f | Energia Cinetica Global (OpenMP) : %.2f\n",
                 rep.normaMalla, rep.energia);
    if (rep.speedupMedido) {
        std::fprintf(salida, "Tiempo total distribuido : %.0f ms (Speedup vs 1 Trabajador : %.2fx)\n",
                     rep.tiempoMs, rep.speedup);
    } else {
        std::fprintf(salida,
                     "Tiempo total distribuido : %.0f ms (Speedup vs 1 Trabajador : %.2fx estimado; "
                     "use --base-ms para medirlo)\n",
                     rep.tiempoMs, rep.speedup);
    }

    std::fprintf(salida, "\n%6s %-10s %7s %9s %12s %12s %11s %10s\n", "rango", "rol", "chunks", "paquetes",
                 "norma_malla", "energia", "computo_ms", "pared_ms");
    for (const ResumenRango& f : rep.porRango) {
        const char* rol = f.rango == 0 ? "maestro" : (f.rango == rep.nodos - 1 ? "colector" : "trabajador");
        std::fprintf(salida, "%6d %-10s %7d %9lld %12.3f %12.2f %11.1f %10.1f\n", f.rango, rol, f.chunks,
                     f.paquetes, f.normaMalla, f.energia, f.computoMs, f.paredMs);
    }
    std::fprintf(salida, "Consistencia bitacora/reduccion : %s%s\n", rep.consistente ? "OK" : "ERROR",
                 rep.abortado ? " | EJECUCION ABORTADA" : "");
    std::fflush(salida);
}

} // namespace cluster::telemetry
