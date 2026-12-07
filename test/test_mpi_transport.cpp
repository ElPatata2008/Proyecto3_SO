// =============================================================================
// test_mpi_transport.cpp  —  Pruebas del módulo Alumno 1
// -----------------------------------------------------------------------------
// Ejecutar con al menos 3 procesos (Maestro + Trabajador(es) + Colector):
//
//     mpirun -np 3 ./test_mpi_transport               # MPI_THREAD_MULTIPLE
//     mpirun -np 4 ./test_mpi_transport --serialized  # fuerza el modo mutex
//
// Cada proceso cuenta sus fallas; el programa termina con código 1 si alguna
// prueba falló en cualquier proceso (mpirun devuelve ese código).
// =============================================================================
#include "mpi/MpiCommunicator.hpp"
#include "mpi/MpiEnvironment.hpp"
#include "mpi/MpiTags.hpp"
#include "mpi/PacketSerializer.hpp"

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

using namespace cluster::mpi;

namespace {

int g_failures = 0;
int g_rank     = -1;

void check(bool condition, const char* what) {
    if (!condition) {
        ++g_failures;
        std::printf("  [Rank %d] FALLA: %s\n", g_rank, what);
        std::fflush(stdout);
    }
}

void title(const MpiEnvironment& env, const char* name) {
    if (env.isMaster()) {
        std::printf("-- %s\n", name);
        std::fflush(stdout);
    }
}

WorkChunk makeChunk(int id) {
    WorkChunk c;
    c.chunkId = id;          c.totalChunks = 16;   c.queueCapacity = 8;
    c.gammaThreads = 2;      c.gammaDispatchMs = 5;
    c.alfaThreads = 3;       c.alfaPacketsPerChunk = 10 + id;
    c.betaThreads = 4;       c.betaPacketsPerChunk = 20 + id;
    return c;
}

// ---------------------------------------------------------------------------
void testEnvironment(const MpiEnvironment& env) {
    title(env, "MpiEnvironment: roles y nivel de hilos");
    check(env.size() >= 3, "se necesitan al menos 3 procesos");
    check(env.isMaster() + env.isWorker() + env.isCollector() == 1, "cada rango tiene exactamente un rol");
    check(env.collectorRank() == env.size() - 1, "el colector es el último rango");
    check(env.workerCount() == env.size() - 2, "cantidad de trabajadores");
    check(env.providedThreadLevel() >= MPI_THREAD_SINGLE, "nivel de hilos válido");
}

void testSerializerLayout(const MpiEnvironment& env, const PacketSerializer& ser) {
    title(env, "PacketSerializer: tamaño y extensión de los tipos derivados");
    auto extentOk = [](MPI_Datatype t, std::size_t expected) {
        MPI_Aint lb = 0, extent = 0;
        MPI_Type_get_extent(t, &lb, &extent);
        return lb == 0 && extent == static_cast<MPI_Aint>(expected);
    };
    auto sizeOf = [](MPI_Datatype t) { int s = 0; MPI_Type_size(t, &s); return s; };

    check(extentOk(ser.workChunkType(), sizeof(WorkChunk)), "extensión WorkChunk == sizeof");
    check(extentOk(ser.chunkResultType(), sizeof(ChunkResult)), "extensión ChunkResult == sizeof");
    check(extentOk(ser.abortNoticeType(), sizeof(AbortNotice)), "extensión AbortNotice == sizeof");
    check(sizeOf(ser.workChunkType()) == 9 * static_cast<int>(sizeof(int)), "datos útiles WorkChunk");
    check(sizeOf(ser.chunkResultType()) == 4 * static_cast<int>(sizeof(int)) + 3 * static_cast<int>(sizeof(double)),
          "datos útiles ChunkResult");
}

// Maestro reparte un lote a cada trabajador; el trabajador responde TAG_DONE;
// luego el Maestro manda TAG_STOP. Ejercita send, isend, probe, receive y
// señales vacías.
void testMasterWorkerProtocol(const MpiEnvironment& env, MpiCommunicator& comm) {
    title(env, "MpiCommunicator: protocolo WORK / DONE / STOP");
    if (env.isMaster()) {
        std::vector<SendHandle<WorkChunk>> pending;
        for (int w = 1; w <= env.workerCount(); ++w) {
            if (w % 2 == 0) {
                pending.push_back(comm.isend(makeChunk(w), w, TAG_WORK));  // no bloqueante
            } else {
                comm.send(makeChunk(w), w, TAG_WORK);                     // bloqueante
            }
        }
        for (auto& h : pending) h.wait();

        for (int received = 0; received < env.workerCount(); ++received) {
            Message msg = comm.probe(MPI_ANY_SOURCE, MPI_ANY_TAG);
            check(msg.tag == TAG_DONE, "el maestro recibe TAG_DONE");
            ChunkResult r;
            comm.receive(msg, r);
            check(!msg.pending(), "el mensaje queda consumido después de receive");
            check(r.chunkId == msg.source, "chunkId corresponde al trabajador");
            check(r.workerRank == msg.source, "workerRank correcto");
            check(r.packets == (10 + r.chunkId) + (20 + r.chunkId), "paquetes calculados");
            check(std::fabs(r.meshNorm - r.chunkId * 0.5) < 1e-12, "double meshNorm intacto");
            check(std::fabs(r.kineticEnergy - (100.25 + r.chunkId)) < 1e-12, "double kineticEnergy intacto");
            comm.sendSignal(msg.source, TAG_STOP);
        }
    } else if (env.isWorker()) {
        WorkChunk c;
        Message info = comm.recv(c, MASTER_RANK, TAG_WORK);
        check(info.source == MASTER_RANK && info.tag == TAG_WORK, "origen y etiqueta del lote");
        WorkChunk expected = makeChunk(env.rank());
        check(std::memcmp(&c, &expected, sizeof c) == 0, "WorkChunk llega idéntico");

        ChunkResult r;
        r.chunkId = c.chunkId;
        r.workerRank = env.rank();
        r.packets = c.alfaPacketsPerChunk + c.betaPacketsPerChunk;
        r.meshNorm = c.chunkId * 0.5;
        r.kineticEnergy = 100.25 + c.chunkId;
        r.elapsedMs = 1.0;
        comm.send(r, MASTER_RANK, TAG_DONE);

        Message stop = comm.probe(MASTER_RANK, MPI_ANY_TAG);
        check(stop.tag == TAG_STOP, "el trabajador recibe TAG_STOP");
        comm.receiveSignal(stop);
    }
    comm.barrier();
}

// Un trabajador reporta una falla; el maestro la recibe con el texto completo.
void testAbortNotice(const MpiEnvironment& env, MpiCommunicator& comm) {
    title(env, "MpiCommunicator: notificación TAG_ABORT");
    if (env.rank() == 1) {
        comm.sendAbort(MASTER_RANK, 42, 7, "fallo de memoria GPU en MotorMallaCUDA");
    } else if (env.isMaster()) {
        Message msg = comm.probe(MPI_ANY_SOURCE, TAG_ABORT);
        AbortNotice n;
        comm.receive(msg, n);
        check(n.rank == 1 && n.errorCode == 42 && n.chunkId == 7, "campos del AbortNotice");
        check(std::strcmp(n.message, "fallo de memoria GPU en MotorMallaCUDA") == 0, "texto del AbortNotice");
    }
    comm.barrier();
}

// Recibir con el tipo equivocado debe lanzar excepción, no corromper datos.
void testTypeMismatch(const MpiEnvironment& env, MpiCommunicator& comm) {
    title(env, "MpiCommunicator: detecta tipo equivocado");
    if (env.rank() == 1) {
        comm.send(123, MASTER_RANK, TAG_WORK);  // un int con etiqueta de lote
    } else if (env.isMaster()) {
        Message msg = comm.probe(1, TAG_WORK);
        WorkChunk wrong;
        bool threw = false;
        try {
            comm.receive(msg, wrong);
        } catch (const std::runtime_error&) {
            threw = true;
        }
        check(threw, "receive lanza excepción si el tipo no calza");
        check(!comm.tryProbe(1, TAG_WORK).has_value(), "el mensaje erróneo no queda en la cola");
    }
    comm.barrier();
}

void testCollectives(const MpiEnvironment& env, MpiCommunicator& comm) {
    title(env, "MpiCommunicator: reduceSum y gather");
    const int root = env.collectorRank();

    double total = comm.reduceSum(static_cast<double>(env.rank() + 1), root);
    if (env.isCollector()) {
        double expected = env.size() * (env.size() + 1) / 2.0;
        check(std::fabs(total - expected) < 1e-12, "reduceSum de doubles");
    }

    ChunkResult mine;
    mine.workerRank = env.rank();
    mine.kineticEnergy = 10.0 * env.rank();
    std::vector<ChunkResult> all = comm.gather(mine, root);
    if (env.isCollector()) {
        check(static_cast<int>(all.size()) == env.size(), "gather trae un elemento por rango");
        for (int r = 0; r < static_cast<int>(all.size()); ++r) {
            check(all[r].workerRank == r && std::fabs(all[r].kineticEnergy - 10.0 * r) < 1e-12,
                  "gather ordenado por rango con structs");
        }
    } else {
        check(all.empty(), "gather devuelve vector vacío fuera de root");
    }
    comm.barrier();
}

// Varios hilos por proceso envían y reciben a la vez sobre el MISMO
// MpiCommunicator (sección 4.1: MPI_THREAD_MULTIPLE o mutex).
void testConcurrentThreads(const MpiEnvironment& env, MpiCommunicator& comm) {
    title(env, "MpiCommunicator: envíos y recepciones desde varios hilos");
    constexpr int SENDER_THREADS   = 4;
    constexpr int MSGS_PER_THREAD  = 50;
    constexpr int RECEIVER_THREADS = 3;
    const int collector = env.collectorRank();

    if (env.isWorker()) {
        std::vector<std::jthread> threads;
        for (int t = 0; t < SENDER_THREADS; ++t) {
            threads.emplace_back([&comm, t, collector] {
                for (int i = 0; i < MSGS_PER_THREAD; ++i) {
                    comm.send(t * 1000 + i, collector, TAG_RESULT);
                }
            });
        }
    } else if (env.isCollector()) {
        const int totalExpected = env.workerCount() * SENDER_THREADS * MSGS_PER_THREAD;
        std::atomic<int>       received{0};
        std::atomic<long long> sum{0};
        {
            std::vector<std::jthread> threads;
            for (int t = 0; t < RECEIVER_THREADS; ++t) {
                threads.emplace_back([&] {
                    while (received.load() < totalExpected) {
                        auto msg = comm.tryProbe(MPI_ANY_SOURCE, TAG_RESULT);
                        if (!msg) { std::this_thread::yield(); continue; }
                        int value = 0;
                        comm.receive(*msg, value);  // mprobe: ningún hilo roba el mensaje de otro
                        sum += value;
                        ++received;
                    }
                });
            }
        }
        long long expectedSum = 0;
        for (int t = 0; t < SENDER_THREADS; ++t)
            for (int i = 0; i < MSGS_PER_THREAD; ++i) expectedSum += t * 1000 + i;
        expectedSum *= env.workerCount();
        check(received.load() == totalExpected, "llegan todos los mensajes concurrentes");
        check(sum.load() == expectedSum, "ningún mensaje se pierde ni se duplica");
    }
    comm.barrier();
}

} // namespace

int main(int argc, char** argv) {
    bool forceSerialized = argc > 1 && std::string(argv[1]) == "--serialized";
    int requested = forceSerialized ? MPI_THREAD_SERIALIZED : MPI_THREAD_MULTIPLE;

    MpiEnvironment env(argc, argv, requested);
    g_rank = env.rank();
    env.requireMinProcesses(3);

    PacketSerializer serializer;
    MpiCommunicator  comm(env, serializer);

    if (env.isMaster()) {
        std::printf("== Pruebas Alumno 1 | %d procesos | hilos: %s | mutex: %s\n",
                    env.size(), MpiEnvironment::threadLevelName(env.providedThreadLevel()),
                    comm.serialized() ? "SI" : "NO");
    }

    try {
        testEnvironment(env);
        testSerializerLayout(env, serializer);
        testMasterWorkerProtocol(env, comm);
        testAbortNotice(env, comm);
        testTypeMismatch(env, comm);
        testCollectives(env, comm);
        testConcurrentThreads(env, comm);
    } catch (const std::exception& e) {
        std::printf("  [Rank %d] EXCEPCIÓN: %s\n", env.rank(), e.what());
        ++g_failures;
    }

    int totalFailures = comm.reduceSum(g_failures, MASTER_RANK);
    if (env.isMaster()) {
        std::printf(totalFailures == 0 ? "== TODAS LAS PRUEBAS PASARON\n"
                                       : "== %d FALLA(S)\n", totalFailures);
    }
    return g_failures == 0 ? 0 : 1;
}
