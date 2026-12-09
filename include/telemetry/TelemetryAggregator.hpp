#pragma once

#include "mpi/MpiCommunicator.hpp"
#include "telemetry/ClusterBitacora.hpp"

#include <cstdio>
#include <optional>
#include <vector>
using namespace std;

namespace cluster::telemetry {

// Lo que aporta cada rango
struct TelemetriaLocal {
    int       chunks     = 0;
    long long paquetes   = 0;
    double    normaMalla = 0.0;
    double    energia    = 0.0;
    double    computoMs  = 0.0;   // suma de los tiempos de motor del rango

    //Convierte cualquier struct con los campos de RenderWorkerNode::Resumen
    template <typename Resumen>
    
    static TelemetriaLocal de(const Resumen& r) {
        TelemetriaLocal t;
        t.chunks     = r.chunks;
        t.paquetes   = r.paquetes;
        t.normaMalla = r.normaMalla;
        t.energia    = r.energia;
        t.computoMs  = r.tiempoMs;
        return t;
    }
};

// Una fila del detalle por rango
struct ResumenRango {
    int       rango     = -1;
    int       chunks    = 0;
    long long paquetes  = 0;
    double    computoMs = 0.0;
    double    paredMs   = 0.0; 
};

struct ReporteCluster {
    int       nodos            = 0;    
    int       trabajadores     = 0;    
    int       chunksEsperados  = 0;    
    int       chunksProcesados = 0;    
    long long paquetes         = 0;    
    double    normaMalla       = 0.0;  
    double    energia          = 0.0;  
    double    computoMs        = 0.0;  
    double    tiempoMs         = 0.0;  
    double    speedup          = 0.0;
    bool      speedupMedido    = false; 
    double    eficiencia       = 0.0;   
    bool      abortado         = false;
    bool      consistente      = true;  
    vector<ResumenRango> porRango;
};

class TelemetryAggregator {
public:
    explicit TelemetryAggregator(cluster::mpi::MpiCommunicator& comm);
    TelemetryAggregator(cluster::mpi::MpiCommunicator& comm, int rangoColector);

    TelemetryAggregator(const TelemetryAggregator&)            = delete;
    TelemetryAggregator& operator=(const TelemetryAggregator&) = delete;

    //barrera y toma el instante de inicio en todos los rangos
    void sincronizarInicio();

    //Solo el Colector devuelve los lotes recibidos.
    
    int recolectar();

    //todos los rangos, después de su rol. Valor solo en el Colector
    optional<ReporteCluster> reducir(const TelemetriaLocal& local); 

    void fijarTiempoBase(double ms) noexcept { tiempoBaseMs_ = ms; }

    bool esColector() const noexcept { return comm_.rank() == rangoColector_; }
    const ClusterBitacora& bitacora() const noexcept { return bitacora_; }

    void setVerbose(bool v) noexcept { verbose_ = v; }

    static void imprimir(const ReporteCluster& rep, FILE* salida);

private:
    double msDesdeInicio() const;

    cluster::mpi::MpiCommunicator& comm_;
    int rangoColector_;
    double inicio_       = 0.0;   
    double tiempoBaseMs_ = 0.0;
    int esperados_    = -1;    
    bool abortado_     = false;
    bool verbose_      = false;
    ClusterBitacora bitacora_;
};

} // namespace cluster::telemetry
