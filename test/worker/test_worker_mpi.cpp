// =============================================================================
// test_worker_mpi.cpp  —  Módulo Bastián (Alumno 3): Nodo Trabajador y Adaptador
// ^ Prueba con MPI real: rango 0 = maestro de prueba, rango K-1 = colector de
// ^ prueba, rangos del medio = RenderWorkerNode de verdad.
// ^   mpirun -np 4 ./test/worker/test_worker_mpi          caso normal
// ^   mpirun -np 4 ./test/worker/test_worker_mpi falla    el lote 3 viene malo
// * Usa un motor falso; con -DCON_MOTOR_REAL usa EngineAdapter y la .so
// =============================================================================
#include "mpi/MpiCommunicator.hpp"
#include "worker/CanalMpi.hpp"
#include "worker/RenderWorkerNode.hpp"
#ifdef CON_MOTOR_REAL
#include "worker/EngineAdapter.hpp"
#endif

#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>

using namespace cluster::mpi;
using namespace cluster::worker;

static const int LOTES = 8;
static const int PAQUETES_POR_LOTE = 10;   // 1x5 Alfa + 1x5 Beta

static WorkChunk lote(int id, bool malo) {
    WorkChunk c;
    c.chunkId = id;
    c.totalChunks = LOTES;
    c.queueCapacity = 4;
    c.gammaThreads = malo ? 0 : 2;
    c.gammaDispatchMs = 0;
    c.alfaThreads = 1; c.alfaPacketsPerChunk = 5;
    c.betaThreads = 1; c.betaPacketsPerChunk = 5;
    return c;
}

#ifndef CON_MOTOR_REAL
// * Motor falso: tarda un poco, devuelve 10 paquetes y falla si no hay Gamma
class MotorFalso : public ProcesadorChunks {
public:
    ResultadoLote procesar(const WorkChunk& c) override {
        ResultadoLote r;
        r.resultado.chunkId = c.chunkId;
        if (c.gammaThreads < 1) {
            r.resultado.status = -2;
            r.error = "parámetros inválidos (motor de prueba)";
            return r;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        r.resultado.packets = c.alfaThreads * c.alfaPacketsPerChunk + c.betaThreads * c.betaPacketsPerChunk;
        r.resultado.meshNorm = 1.0;
        r.resultado.kineticEnergy = 2.0;
        r.resultado.elapsedMs = 20.0;
        return r;
    }
};
#endif

static int maestroDePrueba(MpiCommunicator& comm, int trabajadores, bool conFalla) {
    int siguiente = 0, activos = trabajadores, completados = 0;
    bool abortado = false;

    // * Reparto inicial: un lote a cada trabajador
    for (int w = 1; w <= trabajadores; ++w) {
        if (siguiente < LOTES) {
            comm.send(lote(siguiente, conFalla && siguiente == 3), w, TAG_WORK);
            ++siguiente;
        } else {
            comm.sendSignal(w, TAG_STOP);
            --activos;
        }
    }

    while (activos > 0) {
        Message msg = comm.probe();
        if (msg.tag == TAG_ABORT) {
            AbortNotice n;
            comm.receive(msg, n);
            std::printf("[maestro] el rango %d falló en el chunk %d: %s\n", n.rank, n.chunkId, n.message);
            abortado = true;
            --activos;   // * ese nodo ya salió de su bucle
            continue;
        }
        ChunkResult r;
        comm.receive(msg, r);
        ++completados;
        if (!abortado && siguiente < LOTES) {
            comm.send(lote(siguiente, conFalla && siguiente == 3), msg.source, TAG_WORK);
            ++siguiente;
        } else {
            comm.sendSignal(msg.source, abortado ? TAG_ABORT : TAG_STOP);
            --activos;
        }
    }
    // * Al colector se le dice cuántos resultados esperar (MPI no ordena mensajes de procesos distintos)
    comm.send(completados, comm.size() - 1, abortado ? TAG_ABORT : TAG_STOP);
    std::printf("[maestro] %s, %d chunks completados\n", abortado ? "ABORTADO" : "terminado", completados);
    if (conFalla) return abortado ? 0 : 1;
    return (!abortado && completados == LOTES) ? 0 : 1;
}

static int colectorDePrueba(MpiCommunicator& comm, bool conFalla) {
    int recibidos = 0, esperados = -1;
    long long paquetes = 0;
    bool avisoAbort = false;

    while (esperados < 0 || recibidos < esperados) {
        Message msg = comm.probe();
        if (msg.source == MASTER_RANK) {
            comm.receive(msg, esperados);
            avisoAbort = (msg.tag == TAG_ABORT);
        } else {
            ChunkResult r;
            comm.receive(msg, r);
            std::printf("[Rank %d] Chunk %d completado: %d paquetes | Norma Malla: %.3f | Energia: %.2f\n",
                        r.workerRank, r.chunkId, r.packets, r.meshNorm, r.kineticEnergy);
            ++recibidos;
            paquetes += r.packets;
        }
    }
    std::printf("[colector] %d resultados, %lld paquetes%s\n", recibidos, paquetes,
                avisoAbort ? " (clúster abortado)" : "");
    if (conFalla) return avisoAbort ? 0 : 1;
    return (recibidos == LOTES && paquetes == LOTES * PAQUETES_POR_LOTE) ? 0 : 1;
}

static const char* nombreFinal(RenderWorkerNode::Final fin) {
    switch (fin) {
    case RenderWorkerNode::Final::TERMINADO:            return "terminado";
    case RenderWorkerNode::Final::ABORTADO_POR_MAESTRO: return "abortado por el maestro";
    case RenderWorkerNode::Final::FALLA_LOCAL:          return "falla local";
    }
    return "?";
}

int main(int argc, char** argv) {
    MpiEnvironment env(argc, argv);
    env.requireMinProcesses(3);
    PacketSerializer serializer;
    MpiCommunicator comm(env, serializer);
    const bool conFalla = (argc > 1 && std::strcmp(argv[1], "falla") == 0);

    int resultado = 0;
    if (env.isMaster()) {
        resultado = maestroDePrueba(comm, env.workerCount(), conFalla);
    } else if (env.isCollector()) {
        resultado = colectorDePrueba(comm, conFalla);
    } else {
        CanalMpi canal(comm, env.collectorRank());
#ifdef CON_MOTOR_REAL
        EngineAdapter motor;
#else
        MotorFalso motor;
#endif
        RenderWorkerNode nodo(canal, motor);
        RenderWorkerNode::Final fin = nodo.ejecutar();
        std::printf("[nodo %d @ %s] %s, %d chunks, %lld paquetes\n", env.rank(),
                    env.processorName().c_str(), nombreFinal(fin),
                    nodo.resumen().chunks, nodo.resumen().paquetes);
    }

    // * Todos se enteran si alguna verificación falló
    const int fallas = comm.reduceSum(resultado, MASTER_RANK);
    if (env.isMaster()) {
        std::printf("[test_worker_mpi %s] %s\n", conFalla ? "falla" : "normal", fallas == 0 ? "OK" : "CON FALLAS");
    }
    return env.isMaster() ? (fallas == 0 ? 0 : 1) : 0;
}
