#pragma once

#include "mpi/Packets.hpp"

#include <cstddef>
#include <cstdio>
#include <mutex>
#include <string>
#include <vector>

using namespace std;

namespace cluster::telemetry {

// Una línea de la bitácora: un lote terminado por un trabajador
struct Traza {
    int    rango      = -1;   
    int    chunkId    = -1;   
    int    paquetes   = 0;
    double normaMalla = 0.0; 
    double energia    = 0.0;  
    double procesoMs  = 0.0;  
    double llegadaMs  = 0.0;  
};

// Suma de todo lo registrado
struct TotalesBitacora {
    int       chunks     = 0;
    long long paquetes   = 0;
    double    normaMalla = 0.0;
    double    energia    = 0.0;
    double    procesoMs  = 0.0;
};

class ClusterBitacora {
public:
    enum class Orden { POR_RANGO, POR_TIEMPO };

    ClusterBitacora() = default;
    ClusterBitacora(const ClusterBitacora&) = delete;
    ClusterBitacora& operator=(const ClusterBitacora&) = delete;

    // llegadaMs = tiempo de llegada relativo al inicio
    void registrar(const cluster::mpi::ChunkResult& resultado, double llegadaMs);

    size_t cantidad() const;
    bool vacia() const { return cantidad() == 0; }

    // Copias ordenadas (la bitácora interna no se modifica)
    // POR_RANGO : rango, luego llegada, luego chunkId
    // POR_TIEMPO: llegada, luego rango, luego chunkId
    vector<Traza> ordenadas(Orden orden) const;

    TotalesBitacora totales() const;

    bool hayDuplicados() const;

    void imprimir(FILE* salida, Orden orden) const;

    bool exportarCsv(const string& ruta, Orden orden = Orden::POR_TIEMPO) const;

    void limpiar();

private:
    mutable mutex mutex_;
    vector<Traza> trazas_;
};

} 
