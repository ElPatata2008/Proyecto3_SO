// =============================================================================
// ClusterBitacora.cpp  —  Módulo Diego (Alumno 5): Telemetría y Reducción Global
// =============================================================================
#include "telemetry/ClusterBitacora.hpp"

#include <algorithm>
#include <set>
#include <tuple>
#include <utility>

using namespace std;

namespace cluster::telemetry {

void ClusterBitacora::registrar(const cluster::mpi::ChunkResult& r, double llegadaMs) {
    Traza t;
    t.rango      = r.workerRank;
    t.chunkId    = r.chunkId;
    t.paquetes   = r.packets;
    t.normaMalla = r.meshNorm;
    t.energia    = r.kineticEnergy;
    t.procesoMs  = r.elapsedMs;
    t.llegadaMs  = llegadaMs;

    lock_guard<mutex> guard(mutex_);
    trazas_.push_back(t);
}

size_t ClusterBitacora::cantidad() const {
    lock_guard<mutex> guard(mutex_);
    return trazas_.size();
}

vector<Traza> ClusterBitacora::ordenadas(Orden orden) const {
    vector<Traza> copia;
    {
        lock_guard<mutex> guard(mutex_);
        copia = trazas_;
    }
    // con claves iguales se respeta el orden de llegada
    if (orden == Orden::POR_RANGO) {
        stable_sort(copia.begin(), copia.end(), [](const Traza& a, const Traza& b) {
            return tie(a.rango, a.llegadaMs, a.chunkId) < tie(b.rango, b.llegadaMs, b.chunkId);
        });
    } else {
        stable_sort(copia.begin(), copia.end(), [](const Traza& a, const Traza& b) {
            return tie(a.llegadaMs, a.rango, a.chunkId) < tie(b.llegadaMs, b.rango, b.chunkId);
        });
    }
    return copia;
}

TotalesBitacora ClusterBitacora::totales() const {
    
    lock_guard<mutex> guard(mutex_);
    TotalesBitacora t;
    for (const Traza& x : trazas_) {
        t.chunks     += 1;
        t.paquetes   += x.paquetes;
        t.normaMalla += x.normaMalla;
        t.energia    += x.energia;
        t.procesoMs  += x.procesoMs;
    }
    return t;
}

bool ClusterBitacora::hayDuplicados() const {
    
    lock_guard<mutex> guard(mutex_);
    set<int> vistos;
    
    for (const Traza& x : trazas_) {
        if (!vistos.insert(x.chunkId).second) {
            return true;
        }
    }
    return false;
}

void ClusterBitacora::imprimir(FILE* salida, Orden orden) const {
    const vector<Traza> lista = ordenadas(orden);
    
    fprintf(salida, "--- Bitacora (%zu trazas, orden %s) ---\n", lista.size(),
                 orden == Orden::POR_RANGO ? "rango/tiempo" : "tiempo/rango");

    fprintf(salida, "%8s %6s %6s %9s %12s %12s %10s\n",
                 "t(ms)", "Rank", "Chunk", "Paquetes", "Norma", "Energia", "Motor(ms)");

    for (const Traza& t : lista) {
        fprintf(salida, "%8.1f %6d %6d %9d %12.3f %12.2f %10.1f\n",
                     t.llegadaMs, t.rango, t.chunkId + 1, t.paquetes,
                     t.normaMalla, t.energia, t.procesoMs);
    }
}

bool ClusterBitacora::exportarCsv(const string& ruta, Orden orden) const {
    FILE* f = fopen(ruta.c_str(), "w");
    if (f == nullptr) {
        return false;
    }
    
    fprintf(f, "llegada_ms,rango,chunk,paquetes,norma_malla,energia,motor_ms\n");
    for (const Traza& t : ordenadas(orden)) {
        fprintf(f, "%.3f,%d,%d,%d,%.6f,%.6f,%.3f\n", t.llegadaMs, t.rango, t.chunkId, t.paquetes, t.normaMalla, t.energia, t.procesoMs);
    }
    return fclose(f) == 0;
}

void ClusterBitacora::limpiar() {
    lock_guard<mutex> guard(mutex_);
    trazas_.clear();
}

} 
