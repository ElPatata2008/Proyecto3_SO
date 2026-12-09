// =============================================================================
// test_telemetry_mpi.cpp  —  Módulo Diego (Alumno 5): Telemetría y Reducción Global
// ^ Con MPI real: rango 0 = maestro de prueba, rangos 1..K-2 = trabajadores de
// ^ prueba, rango K-1 = TelemetryAggregator de verdad.
// ^   mpirun -np 4 ./test_telemetry_mpi                 caso normal
// ^   mpirun -np 4 ./test_telemetry_mpi --serialized    fuerza el modo mutex
// ^   mpirun -np 4 ./test_telemetry_mpi abort           el maestro avisa aborto
// * El maestro avisa el total al Colector ANTES de que lleguen los resultados,
// * para probar que recolectar() no termina antes de tiempo.
// =============================================================================
#include "mpi/MpiCommunicator.hpp"
#include "telemetry/TelemetryAggregator.hpp"
#include "Verificar.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>

using namespace cluster::mpi;
using namespace cluster::telemetry;

static const int LOTES_POR_TRABAJADOR = 5;
static const int PAQUETES_POR_LOTE    = 20;

// * Valores distintos por lote, para que un error de suma se note
static double normaDe(int chunk)   { return 1.0 + 0.001 * chunk; }
static double energiaDe(int chunk) { return 480.0 + 0.5 * chunk; }

static void maestroDePrueba(MpiCommunicator& comm, int trabajadores, bool abortar) {
    const int total = trabajadores * LOTES_POR_TRABAJADOR;
    // ! Aviso adelantado: los trabajadores todavía no mandan nada
    comm.send(total, comm.size() - 1, abortar ? TAG_ABORT : TAG_STOP);
    // * Los trabajadores esperan este permiso para empezar
    for (int w = 1; w <= trabajadores; ++w) {
        comm.sendSignal(w, TAG_WORK);
    }
    for (int i = 0; i < total; ++i) {
        ChunkResult r;
        comm.recv(r, MPI_ANY_SOURCE, TAG_DONE);
    }
}

static TelemetriaLocal trabajadorDePrueba(MpiCommunicator& comm, int collector) {
    comm.recvSignal(MASTER_RANK, TAG_WORK);
    TelemetriaLocal local;
    for (int i = 0; i < LOTES_POR_TRABAJADOR; ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        ChunkResult r;
        r.chunkId       = (comm.rank() - 1) * LOTES_POR_TRABAJADOR + i;
        r.workerRank    = comm.rank();
        r.packets       = PAQUETES_POR_LOTE;
        r.meshNorm      = normaDe(r.chunkId);
        r.kineticEnergy = energiaDe(r.chunkId);
        r.elapsedMs     = 5.0;
        comm.send(r, collector, TAG_RESULT);
        comm.send(r, MASTER_RANK, TAG_DONE);

        local.chunks     += 1;
        local.paquetes   += r.packets;
        local.normaMalla += r.meshNorm;
        local.energia    += r.kineticEnergy;
        local.computoMs  += r.elapsedMs;
    }
    return local;
}

static void verificarReporte(const ReporteCluster& rep, const TelemetryAggregator& tele,
                             int trabajadores, bool abortar) {
    const int total = trabajadores * LOTES_POR_TRABAJADOR;
    double norma = 0.0, energia = 0.0;
    for (int c = 0; c < total; ++c) {
        norma   += normaDe(c);
        energia += energiaDe(c);
    }
    VERIFICAR(tele.bitacora().cantidad() == static_cast<std::size_t>(total));
    VERIFICAR(rep.chunksEsperados == total);
    VERIFICAR(rep.chunksProcesados == total);
    VERIFICAR(rep.paquetes == static_cast<long long>(total) * PAQUETES_POR_LOTE);
    VERIFICAR(std::fabs(rep.normaMalla - norma) < 1e-9);
    VERIFICAR(std::fabs(rep.energia - energia) < 1e-6);
    VERIFICAR(std::fabs(rep.computoMs - 5.0 * total) < 1e-9);
    VERIFICAR(rep.consistente);
    VERIFICAR(rep.abortado == abortar);
    VERIFICAR(rep.trabajadores == trabajadores);
    VERIFICAR(static_cast<int>(rep.porRango.size()) == rep.nodos);
    VERIFICAR(rep.tiempoMs > 0.0);
    VERIFICAR(rep.speedupMedido);
    VERIFICAR(std::fabs(rep.speedup - 1000.0 / rep.tiempoMs) < 1e-9);

    for (const ResumenRango& f : rep.porRango) {
        VERIFICAR(f.paredMs > 0.0 && f.paredMs <= rep.tiempoMs);
        if (f.rango == 0 || f.rango == rep.nodos - 1) {
            VERIFICAR(f.chunks == 0 && f.paquetes == 0);
        } else {
            VERIFICAR(f.chunks == LOTES_POR_TRABAJADOR);
            VERIFICAR(f.paquetes == LOTES_POR_TRABAJADOR * PAQUETES_POR_LOTE);
        }
    }

    // * La bitácora por rango queda agrupada y, dentro de cada rango, en orden de llegada
    auto lista = tele.bitacora().ordenadas(ClusterBitacora::Orden::POR_RANGO);
    for (std::size_t i = 1; i < lista.size(); ++i) {
        VERIFICAR(lista[i - 1].rango < lista[i].rango ||
                  (lista[i - 1].rango == lista[i].rango && lista[i - 1].llegadaMs <= lista[i].llegadaMs));
    }
}

int main(int argc, char** argv) {
    bool serializado = false, abortar = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--serialized") == 0) serializado = true;
        if (std::strcmp(argv[i], "abort") == 0)        abortar = true;
    }
    MpiEnvironment env(argc, argv, serializado ? MPI_THREAD_SERIALIZED : MPI_THREAD_MULTIPLE);
    env.requireMinProcesses(3);
    PacketSerializer serializer;
    MpiCommunicator comm(env, serializer);

    TelemetryAggregator tele(comm);
    tele.fijarTiempoBase(1000.0);
    tele.sincronizarInicio();

    // * Probar que recolectar() rechaza rangos que no son el Colector
    if (!env.isCollector()) {
        bool lanzo = false;
        try { tele.recolectar(); } catch (const std::logic_error&) { lanzo = true; }
        VERIFICAR(lanzo);
    }

    TelemetriaLocal local;
    if (env.isMaster()) {
        maestroDePrueba(comm, env.workerCount(), abortar);
    } else if (env.isCollector()) {
        const int recibidos = tele.recolectar();
        VERIFICAR(recibidos == env.workerCount() * LOTES_POR_TRABAJADOR);
    } else {
        local = trabajadorDePrueba(comm, env.collectorRank());
    }

    std::optional<ReporteCluster> rep = tele.reducir(local);
    if (env.isCollector()) {
        VERIFICAR(rep.has_value());
        if (rep) {
            tele.bitacora().imprimir(stdout, ClusterBitacora::Orden::POR_RANGO);
            TelemetryAggregator::imprimir(*rep, stdout);
            verificarReporte(*rep, tele, env.workerCount(), abortar);
        }
    } else {
        VERIFICAR(!rep.has_value());
    }

    const int fallas = comm.reduceSum(g_fallas, MASTER_RANK);
    if (env.isMaster()) {
        std::printf("[test_telemetry_mpi %d procesos%s%s] %s\n", env.size(),
                    comm.serialized() ? " mutex" : "", abortar ? " abort" : "",
                    fallas == 0 ? "OK" : "CON FALLAS");
    }
    return env.isMaster() ? (fallas == 0 ? 0 : 1) : 0;
}
