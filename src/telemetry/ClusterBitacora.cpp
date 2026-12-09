// =============================================================================
// ClusterBitacora.cpp  —  Módulo Alumno 5: Telemetría y Reducción Global
// =============================================================================
#include "telemetry/ClusterBitacora.hpp"

#include <algorithm>
#include <fstream>
#include <tuple>
#include <unordered_set>

namespace cluster::telemetry {

void ClusterBitacora::registrar(const cluster::mpi::ChunkResult& r, double llegadaMs) {
    RegistroLote fila;
    fila.llegadaMs  = llegadaMs;
    fila.rango      = r.workerRank;
    fila.chunkId    = r.chunkId;
    fila.paquetes   = r.packets;
    fila.normaMalla = r.meshNorm;
    fila.energia    = r.kineticEnergy;
    fila.motorMs    = r.elapsedMs;

    std::lock_guard<std::mutex> lock(mutex_);
    registros_.push_back(fila);
}

std::vector<RegistroLote> ClusterBitacora::ordenadas(Orden orden) const {
    std::vector<RegistroLote> copia;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        copia = registros_;
    }
    if (orden == Orden::POR_RANGO) {
        std::stable_sort(copia.begin(), copia.end(), [](const RegistroLote& a, const RegistroLote& b) {
            return std::tie(a.rango, a.llegadaMs) < std::tie(b.rango, b.llegadaMs);
        });
    } else {
        std::stable_sort(copia.begin(), copia.end(), [](const RegistroLote& a, const RegistroLote& b) {
            return std::tie(a.llegadaMs, a.rango) < std::tie(b.llegadaMs, b.rango);
        });
    }
    return copia;
}

TotalesBitacora ClusterBitacora::totales() const {
    std::lock_guard<std::mutex> lock(mutex_);
    TotalesBitacora t;
    for (const RegistroLote& f : registros_) {
        t.chunks     += 1;
        t.paquetes   += f.paquetes;
        t.normaMalla += f.normaMalla;
        t.energia    += f.energia;
        t.procesoMs  += f.motorMs;
    }
    return t;
}

std::size_t ClusterBitacora::cantidad() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return registros_.size();
}

bool ClusterBitacora::hayDuplicados() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::unordered_set<int> vistos;
    for (const RegistroLote& f : registros_) {
        if (!vistos.insert(f.chunkId).second) {
            return true;
        }
    }
    return false;
}

void ClusterBitacora::limpiar() {
    std::lock_guard<std::mutex> lock(mutex_);
    registros_.clear();
}

bool ClusterBitacora::exportarCsv(const std::string& ruta) const {
    std::FILE* f = std::fopen(ruta.c_str(), "w");
    if (f == nullptr) {
        return false;
    }
    std::fprintf(f, "llegada_ms,rango,chunk,paquetes,norma_malla,energia,motor_ms\n");
    for (const RegistroLote& r : ordenadas(Orden::POR_TIEMPO)) {
        std::fprintf(f, "%.3f,%d,%d,%d,%.6f,%.6f,%.3f\n", r.llegadaMs, r.rango, r.chunkId,
                     r.paquetes, r.normaMalla, r.energia, r.motorMs);
    }
    return std::fclose(f) == 0;
}

void ClusterBitacora::imprimir(std::FILE* salida, Orden orden) const {
    std::fprintf(salida, "--- Bitacora del cluster (%s) ---\n",
                 orden == Orden::POR_RANGO ? "por rango" : "por tiempo");
    std::fprintf(salida, "%10s %6s %6s %9s %12s %12s %10s\n",
                 "llegada_ms", "rango", "chunk", "paquetes", "norma_malla", "energia", "motor_ms");
    for (const RegistroLote& r : ordenadas(orden)) {
        std::fprintf(salida, "%10.1f %6d %6d %9d %12.3f %12.2f %10.1f\n", r.llegadaMs, r.rango,
                     r.chunkId + 1, r.paquetes, r.normaMalla, r.energia, r.motorMs);
    }
    std::fflush(salida);
}

} // namespace cluster::telemetry
