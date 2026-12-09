// =============================================================================
// TelemetryAggregator.cpp  —  Módulo Diego (Alumno 5): Telemetría y Reducción Global
// =============================================================================
#include "telemetry/TelemetryAggregator.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

using namespace std;

namespace cluster::telemetry {

    
using namespace cluster::mpi;

namespace {
// * Tolerancia relativa para comparar sumas de double (el orden de suma cambia)
bool casiIgual(double a, double b) {
    return fabs(a - b) <= 1e-9 * max({1.0, fabs(a), fabs(b)});
}
} // namespace

TelemetryAggregator::TelemetryAggregator(MpiCommunicator& comm)
    : TelemetryAggregator(comm, comm.size() - 1) {}

TelemetryAggregator::TelemetryAggregator(MpiCommunicator& comm, int rangoColector)
    : comm_(comm), rangoColector_(rangoColector), inicio_(MPI_Wtime()) {
    if (rangoColector_ < 0 || rangoColector_ >= comm_.size()) {
        throw invalid_argument("TelemetryAggregator: rango de colector fuera de rango");
    }
}

void TelemetryAggregator::sincronizarInicio() {
    comm_.barrier();
    inicio_ = MPI_Wtime();
}

double TelemetryAggregator::msDesdeInicio() const {
    return (MPI_Wtime() - inicio_) * 1000.0;
}

int TelemetryAggregator::recolectar() {
    if (!esColector()) {
        throw logic_error("TelemetryAggregator::recolectar: solo lo llama el Colector");
    }
    int recibidos = 0;

    // ^ Se sale solo cuando el Maestro avisó el total Y llegaron todos
    while (esperados_ < 0 || recibidos < esperados_) {
        Message msg = comm_.probe();

        if (msg.tag == TAG_RESULT) {
            ChunkResult r;
            comm_.receive(msg, r);
            bitacora_.registrar(r, msDesdeInicio());
            ++recibidos;
            if (verbose_) {
                printf("[Colector] %d/%s resultados (rank %d, chunk %d)\n", recibidos,
                            esperados_ < 0 ? "?" : to_string(esperados_).c_str(),
                            r.workerRank, r.chunkId + 1);
                fflush(stdout);
            }
        } else if (msg.source == MASTER_RANK && (msg.tag == TAG_STOP || msg.tag == TAG_ABORT)) {
            // * El Maestro manda la cantidad de lotes terminados (int)
            int total = 0;
            comm_.receive(msg, total);
            esperados_ = total;
            abortado_  = abortado_ || (msg.tag == TAG_ABORT);
        } else if (msg.tag == TAG_ABORT) {
            // * Un trabajador avisó directo al Colector: se anota y se sigue
            // * esperando el total del Maestro
            AbortNotice n;
            comm_.receive(msg, n);
            abortado_ = true;
            fprintf(stderr, "[Colector] aviso de falla del rank %d (chunk %d): %s\n",
                         n.rank, n.chunkId, n.message);
        } else {
            // ! Se saca de la cola antes de lanzar, para no dejar basura
            try { comm_.receiveSignal(msg); } catch (const exception&) {}
            throw runtime_error("Colector: etiqueta inesperada " + to_string(msg.tag) +
                                     " desde el rank " + to_string(msg.source));
        }
    }
    return recibidos;
}

optional<ReporteCluster> TelemetryAggregator::reducir(const TelemetriaLocal& local) {
    const int    root  = rangoColector_;
    const double pared = msDesdeInicio();

    // ! Mismo orden en todos los rangos: son operaciones colectivas
    // ^ MPI_Reduce de los totales
    const int       chunks    = comm_.reduceSum(local.chunks, root);
    const long long paquetes  = comm_.reduceSum(local.paquetes, root);
    const double    norma     = comm_.reduceSum(local.normaMalla, root);
    const double    energia   = comm_.reduceSum(local.energia, root);
    const double    computoMs = comm_.reduceSum(local.computoMs, root);

    // ^ MPI_Gather del detalle (vector vacío fuera del root)
    const vector<int>       chunksR   = comm_.gather(local.chunks, root);
    const vector<long long> paquetesR = comm_.gather(local.paquetes, root);
    const vector<double>    computoR  = comm_.gather(local.computoMs, root);
    const vector<double>    paredR    = comm_.gather(pared, root);

    if (!esColector()) {
        return nullopt;
    }

    ReporteCluster rep;
    rep.nodos            = comm_.size();
    rep.trabajadores     = max(0, comm_.size() - 2);
    rep.chunksEsperados  = esperados_ >= 0 ? esperados_ : chunks;
    rep.chunksProcesados = chunks;
    rep.paquetes         = paquetes;
    rep.normaMalla       = norma;
    rep.energia          = energia;
    rep.computoMs        = computoMs;
    rep.abortado         = abortado_;

    for (int r = 0; r < comm_.size(); ++r) {
        ResumenRango fila;
        fila.rango     = r;
        fila.chunks    = chunksR[r];
        fila.paquetes  = paquetesR[r];
        fila.computoMs = computoR[r];
        fila.paredMs   = paredR[r];
        rep.porRango.push_back(fila);
        rep.tiempoMs = max(rep.tiempoMs, fila.paredMs);
    }

    if (rep.tiempoMs > 0.0) {
        if (tiempoBaseMs_ > 0.0) {
            rep.speedup       = tiempoBaseMs_ / rep.tiempoMs;
            rep.speedupMedido = true;
        } else {
            rep.speedup = rep.computoMs / rep.tiempoMs;
        }
    }
    rep.eficiencia = rep.trabajadores > 0 ? rep.speedup / rep.trabajadores : 0.0;

    // ^ Doble verificación: lo reducido debe coincidir con lo que llegó por TAG_RESULT
    const TotalesBitacora b = bitacora_.totales();
    rep.consistente = b.chunks == rep.chunksProcesados
                   && b.paquetes == rep.paquetes
                   && casiIgual(b.normaMalla, rep.normaMalla)
                   && casiIgual(b.energia, rep.energia)
                   && !bitacora_.hayDuplicados();
    return rep;
}

void TelemetryAggregator::imprimir(const ReporteCluster& rep, FILE* salida) {
    fprintf(salida, "--- Detalle por rango (MPI_Gather) ---\n");
    fprintf(salida, "%6s %-11s %7s %9s %11s %10s\n",
                 "Rank", "Rol", "Chunks", "Paquetes", "Motor(ms)", "Pared(ms)");
    for (const ResumenRango& f : rep.porRango) {
        const char* rol = f.rango == 0 ? "Maestro"
                        : f.rango == rep.nodos - 1 ? "Colector" : "Trabajador";
        fprintf(salida, "%6d %-11s %7d %9lld %11.1f %10.1f\n",
                     f.rango, rol, f.chunks, f.paquetes, f.computoMs, f.paredMs);
    }

    fprintf(salida, "=== REPORTE CONSOLIDADO CLUSTER (%d NODOS MPI) ===\n", rep.nodos);
    fprintf(salida, "Chunks procesados : %d / %d | Paquetes totales : %lld\n",
                 rep.chunksProcesados, rep.chunksEsperados, rep.paquetes);
    fprintf(salida, "Norma Geometrica Global (CUDA) : %.3f | Energia Cinetica Global (OpenMP) : %.2f\n",
                 rep.normaMalla, rep.energia);
    fprintf(salida, "Tiempo total distribuido : %.0f ms (Speedup vs 1 Trabajador : %.2f x%s)\n",
                 rep.tiempoMs, rep.speedup, rep.speedupMedido ? "" : ", estimado");
    fprintf(salida, "Eficiencia : %.1f %% sobre %d trabajador(es)\n",
                 rep.eficiencia * 100.0, rep.trabajadores);
    if (rep.abortado) {
        fprintf(salida, "ATENCION: el cluster fue abortado, los totales son parciales\n");
    }
    if (!rep.consistente) {
        fprintf(salida, "ATENCION: la reduccion no coincide con la bitacora del Colector\n");
    }
    fflush(salida);
}

} // namespace cluster::telemetry
