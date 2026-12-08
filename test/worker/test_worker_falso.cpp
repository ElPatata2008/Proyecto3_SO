// =============================================================================
// test_worker_falso.cpp  —  Módulo Bastián (Alumno 3): Nodo Trabajador y Adaptador
// ^ Bucle de RenderWorkerNode con red y motor falsos (sin MPI ni GPU)
// =============================================================================
#include "Verificar.hpp"
#include "mpi/MpiTags.hpp"
#include "worker/RenderWorkerNode.hpp"

#include <deque>
#include <stdexcept>
#include <string>
#include <vector>

using namespace cluster::mpi;
using namespace cluster::worker;

// * Canal falso: las órdenes salen de una lista y lo enviado queda anotado
class CanalFalso : public CanalTrabajador {
public:
    std::deque<Orden> porLlegar;
    std::vector<ChunkResult> resultados;
    struct Aborto { int codigo; int chunkId; std::string texto; };
    std::vector<Aborto> abortos;
    int recibidas = 0;

    int rango() const override { return 7; }

    Orden recibirOrden() override {
        ++recibidas;
        if (porLlegar.empty()) throw std::runtime_error("el nodo pidió una orden que no existe (se habría colgado)");
        Orden o = porLlegar.front();
        porLlegar.pop_front();
        return o;
    }
    void enviarResultado(const ChunkResult& r) override { resultados.push_back(r); }
    void enviarAborto(int codigo, int chunkId, const std::string& texto) override {
        abortos.push_back({codigo, chunkId, texto});
    }

    void trabajo(int id, int gamma = 1) {
        Orden o;
        o.tag = TAG_WORK;
        o.chunk.chunkId = id;
        o.chunk.queueCapacity = 4;
        o.chunk.gammaThreads = gamma;
        porLlegar.push_back(o);
    }
    void orden(int tag) { Orden o; o.tag = tag; porLlegar.push_back(o); }
};

// * Motor falso: 20 paquetes por lote; falla si gamma == 0; lanza si gamma == -1
class MotorFalso : public ProcesadorChunks {
public:
    ResultadoLote procesar(const WorkChunk& c) override {
        if (c.gammaThreads == -1) throw std::runtime_error("boom");
        ResultadoLote r;
        r.resultado.chunkId = c.chunkId;
        if (c.gammaThreads == 0) {
            r.resultado.status = -2;
            r.error = "parámetros inválidos";
            return r;
        }
        r.resultado.packets = 20;
        r.resultado.meshNorm = 1.0;
        r.resultado.kineticEnergy = 2.5;
        r.resultado.elapsedMs = 10.0;
        return r;
    }
};

static void casoNormal() {
    std::printf("[falso] 3 lotes y STOP\n");
    CanalFalso canal; MotorFalso motor;
    canal.trabajo(1); canal.trabajo(2); canal.trabajo(3); canal.orden(TAG_STOP);
    RenderWorkerNode nodo(canal, motor);

    VERIFICAR(nodo.ejecutar() == RenderWorkerNode::Final::TERMINADO);
    VERIFICAR(canal.resultados.size() == 3);
    VERIFICAR(canal.resultados[2].chunkId == 3);
    VERIFICAR(canal.resultados[1].workerRank == 7);
    VERIFICAR(canal.abortos.empty());
    VERIFICAR(nodo.resumen().chunks == 3);
    VERIFICAR(nodo.resumen().paquetes == 60);
    VERIFICAR(nodo.resumen().energia == 7.5);
    VERIFICAR(canal.porLlegar.empty());
}

static void casoStopInmediato() {
    std::printf("[falso] STOP sin lotes\n");
    CanalFalso canal; MotorFalso motor;
    canal.orden(TAG_STOP);
    RenderWorkerNode nodo(canal, motor);
    VERIFICAR(nodo.ejecutar() == RenderWorkerNode::Final::TERMINADO);
    VERIFICAR(canal.resultados.empty());
    VERIFICAR(nodo.resumen().chunks == 0);
}

static void casoFallaMotor() {
    std::printf("[falso] falla del motor en el lote 2\n");
    CanalFalso canal; MotorFalso motor;
    canal.trabajo(1); canal.trabajo(2, 0); canal.trabajo(3);
    RenderWorkerNode nodo(canal, motor);

    VERIFICAR(nodo.ejecutar() == RenderWorkerNode::Final::FALLA_LOCAL);
    VERIFICAR(canal.abortos.size() == 1);
    VERIFICAR(canal.abortos[0].chunkId == 2);
    VERIFICAR(canal.abortos[0].codigo == -2);
    VERIFICAR(canal.abortos[0].texto == "parámetros inválidos");
    // * El lote fallido no se reporta y el nodo no sigue leyendo órdenes
    VERIFICAR(canal.resultados.size() == 1);
    VERIFICAR(canal.recibidas == 2);
}

static void casoExcepcion() {
    std::printf("[falso] el motor lanza una excepción\n");
    CanalFalso canal; MotorFalso motor;
    canal.trabajo(1, -1);
    RenderWorkerNode nodo(canal, motor);
    VERIFICAR(nodo.ejecutar() == RenderWorkerNode::Final::FALLA_LOCAL);
    VERIFICAR(canal.abortos.size() == 1);
    VERIFICAR(canal.abortos[0].codigo == -5);
}

static void casoAbortDelMaestro() {
    std::printf("[falso] el Maestro manda TAG_ABORT\n");
    CanalFalso canal; MotorFalso motor;
    canal.trabajo(1); canal.orden(TAG_ABORT);
    RenderWorkerNode nodo(canal, motor);
    VERIFICAR(nodo.ejecutar() == RenderWorkerNode::Final::ABORTADO_POR_MAESTRO);
    VERIFICAR(canal.resultados.size() == 1);
    VERIFICAR(canal.abortos.empty());
}

static void casoTagDesconocido() {
    std::printf("[falso] etiqueta desconocida\n");
    CanalFalso canal; MotorFalso motor;
    canal.orden(42);
    RenderWorkerNode nodo(canal, motor);
    VERIFICAR(nodo.ejecutar() == RenderWorkerNode::Final::FALLA_LOCAL);
    VERIFICAR(canal.abortos.size() == 1);
}

int main() {
    casoNormal();
    casoStopInmediato();
    casoFallaMotor();
    casoExcepcion();
    casoAbortDelMaestro();
    casoTagDesconocido();
    std::printf("[falso] %s\n", g_fallas == 0 ? "OK" : "CON FALLAS");
    return g_fallas == 0 ? 0 : 1;
}
