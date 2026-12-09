// =============================================================================
// ClusterBitacora.hpp  —  Módulo Alumno 5: Telemetría y Reducción Global
// -----------------------------------------------------------------------------
// Registro (bitácora) de cada lote que llega al Colector: quién lo procesó,
// cuándo llegó y qué métricas trae. Permite ordenarlo por rango o por tiempo,
// calcular totales, detectar lotes duplicados y exportarlo a CSV.
// Es segura entre hilos: registrar() puede llamarse desde varios a la vez.
// =============================================================================
#pragma once

#include "mpi/Packets.hpp"

#include <cstddef>
#include <cstdio>
#include <mutex>
#include <string>
#include <vector>

namespace cluster::telemetry {

// Una fila de la bitácora.
struct RegistroLote {
    double    llegadaMs  = 0.0;  // ms desde el inicio sincronizado del clúster
    int       rango      = -1;   // trabajador que lo procesó
    int       chunkId    = -1;
    int       paquetes   = 0;
    double    normaMalla = 0.0;  // CUDA
    double    energia    = 0.0;  // OpenMP
    double    motorMs    = 0.0;  // tiempo que tardó el motor en el trabajador
};

struct TotalesBitacora {
    int       chunks     = 0;
    long long paquetes   = 0;
    double    normaMalla = 0.0;
    double    energia    = 0.0;
    double    procesoMs  = 0.0;  // suma de motorMs
};

class ClusterBitacora {
public:
    enum class Orden { POR_RANGO, POR_TIEMPO };

    void registrar(const cluster::mpi::ChunkResult& resultado, double llegadaMs);

    // POR_RANGO: agrupado por rango y, dentro de cada rango, por llegada.
    // POR_TIEMPO: en orden de llegada (empates: por rango).
    std::vector<RegistroLote> ordenadas(Orden orden) const;

    TotalesBitacora totales() const;
    std::size_t     cantidad() const;
    bool            vacia() const { return cantidad() == 0; }
    // true si algún chunkId aparece más de una vez
    bool            hayDuplicados() const;
    void            limpiar();

    // Escribe la bitácora en orden de llegada. false si no se pudo abrir.
    bool exportarCsv(const std::string& ruta) const;
    // Tabla legible para la consola.
    void imprimir(std::FILE* salida, Orden orden) const;

private:
    mutable std::mutex        mutex_;
    std::vector<RegistroLote> registros_;
};

} // namespace cluster::telemetry
