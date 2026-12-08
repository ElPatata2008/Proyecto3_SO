#include "master/ClusterMaster.hpp"
#include "master/DynamicLoadBalancer.hpp"
#include <cstdio>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace cluster::master {
using namespace mpi;

WorkChunk ClusterMaster::loadScenario(const std::string& path) {
    std::ifstream in(path);
    //si no existe el archivo, no se puede leer
    if (!in) {
        throw std::runtime_error("No se pudo abrir el escenario: " + path);
    }
    WorkChunk w;

    in >> w.totalChunks >> w.queueCapacity
       >> w.gammaThreads >> w.gammaDispatchMs
       >> w.alfaThreads >> w.alfaPacketsPerChunk
       >> w.betaThreads >> w.betaPacketsPerChunk;
    
    //valida que la lectura no haya fallado y que los valores clave sean validos
    if (!in || w.totalChunks <= 0 || w.queueCapacity <= 0) {
        throw std::runtime_error("Escenario invalido: " + path);
    }
    return w;
}

void ClusterMaster::run() {
    try {
        DynamicLoadBalancer balancer(loadScenario(workFile_));
        const int collector = comm_.size() - 1;

        // Un SendHandle por trabajador. Mantiene vivo el búfer del envío
        // no bloqueante hasta que MPI termine de enviarlo. Al reasignar,
        // espera el envío anterior (que ya llegó, porque el trabajador
        // respondió DONE).
        std::vector<SendHandle<WorkChunk>> sends(comm_.size());
        auto assign = [&](int worker) {
            if (auto chunk = balancer.next()) {
                sends[worker] = comm_.isend(*chunk, worker, TAG_WORK);
            } else {
                comm_.sendSignal(worker, TAG_STOP);
            }
        };

        // Despacho inicial: un lote a cada trabajador (rangos 1 .. K-2).
        // Si hay menos lotes que trabajadores, los sobrantes reciben
        // STOP de inmediato, así que ninguno queda esperando.
        for (int w = 1; w < collector; ++w) {
            assign(w);
        }

        //bucle principal: corre hasta que todos los lotes terminaron
        while (!balancer.finished()) {
            //Espera un mensaje de cualquier trabajador y con cualquier etiqueta
            //el primero que termine es el primero en recibir el trabajo
            Message msg = comm_.probe();
            if (msg.tag == TAG_DONE) {
                ChunkResult r;
                comm_.receive(msg, r);
                balancer.markDone();
                //imprimir linea de progreso
                std::printf("[Rank %d] Chunk %d completado : %d paquetes | Norma Malla : %.3f | Energia : %.2f\n",
                            r.workerRank, r.chunkId + 1, r.packets, r.meshNorm, r.kineticEnergy);
                std::fflush(stdout);
                //Balancero dinamico: ese trabajador queda libre y recibe lo siguiente
                assign(msg.source);
            } else if (msg.tag == TAG_ABORT) {
                AbortNotice n; 
                comm_.receive(msg, n);
                std::fprintf(stderr, "[Rank %d] ABORT (chunk %d): %s\n", n.rank, n.chunkId, n.message);
                comm_.abort(n.errorCode != 0 ? n.errorCode : 1);
            } else {
                throw std::runtime_error("Maestro: etiqueta inesperada " + std::to_string(msg.tag));
            }
        }
        //Todos los lotes terminaron. Le avisa al colector cuantos lotes hubo, para que sepa 
        //que ya que no llegan más resultados
        comm_.send(balancer.total(), collector, TAG_STOP);
    } catch (const std::exception& e) {
        //cualquier falla del maestro: avisa y aborta todo el clúster
        std::fprintf(stderr, "[Maestro] %s\n", e.what());
        comm_.abort(1);
    }
}

} // namespace cluster::master