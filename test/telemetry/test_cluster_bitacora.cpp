// =============================================================================
// test_cluster_bitacora.cpp  —  Módulo Diego (Alumno 5): Telemetría y Reducción Global
// ^ ClusterBitacora sin MPI: orden por rango/tiempo, totales, duplicados,
// ^ CSV y registro desde varios hilos a la vez.
// =============================================================================
#include "telemetry/ClusterBitacora.hpp"
#include "Verificar.hpp"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

using namespace cluster::mpi;
using namespace cluster::telemetry;

static ChunkResult resultado(int rango, int chunk, int paquetes, double norma, double energia) {
    ChunkResult r;
    r.workerRank    = rango;
    r.chunkId       = chunk;
    r.packets       = paquetes;
    r.meshNorm      = norma;
    r.kineticEnergy = energia;
    r.elapsedMs     = 10.0;
    return r;
}

static void pruebaOrden() {
    std::printf("* orden por rango y por tiempo\n");
    ClusterBitacora b;
    b.registrar(resultado(2, 0, 20, 1.0, 100.0), 30.0);
    b.registrar(resultado(1, 1, 20, 1.0, 100.0), 10.0);
    b.registrar(resultado(2, 2, 20, 1.0, 100.0), 5.0);
    b.registrar(resultado(1, 3, 20, 1.0, 100.0), 40.0);

    auto r = b.ordenadas(ClusterBitacora::Orden::POR_RANGO);
    VERIFICAR(r.size() == 4);
    VERIFICAR(r[0].rango == 1 && r[0].chunkId == 1);
    VERIFICAR(r[1].rango == 1 && r[1].chunkId == 3);
    VERIFICAR(r[2].rango == 2 && r[2].chunkId == 2);
    VERIFICAR(r[3].rango == 2 && r[3].chunkId == 0);

    auto t = b.ordenadas(ClusterBitacora::Orden::POR_TIEMPO);
    VERIFICAR(t[0].chunkId == 2 && t[1].chunkId == 1 && t[2].chunkId == 0 && t[3].chunkId == 3);
    for (std::size_t i = 1; i < t.size(); ++i) {
        VERIFICAR(t[i - 1].llegadaMs <= t[i].llegadaMs);
    }
}

static void pruebaTotales() {
    std::printf("* totales y duplicados\n");
    ClusterBitacora b;
    VERIFICAR(b.vacia());
    VERIFICAR(b.totales().chunks == 0);

    b.registrar(resultado(1, 0, 20, 1.042, 482.15), 1.0);
    b.registrar(resultado(2, 1, 20, 1.089, 491.03), 2.0);
    TotalesBitacora t = b.totales();
    VERIFICAR(t.chunks == 2);
    VERIFICAR(t.paquetes == 40);
    VERIFICAR(std::fabs(t.normaMalla - 2.131) < 1e-12);
    VERIFICAR(std::fabs(t.energia - 973.18) < 1e-9);
    VERIFICAR(std::fabs(t.procesoMs - 20.0) < 1e-12);
    VERIFICAR(!b.hayDuplicados());

    b.registrar(resultado(3, 1, 20, 1.0, 1.0), 3.0);
    VERIFICAR(b.hayDuplicados());

    b.limpiar();
    VERIFICAR(b.vacia());
}

static void pruebaCsv() {
    std::printf("* exportar CSV\n");
    ClusterBitacora b;
    b.registrar(resultado(1, 0, 20, 1.5, 2.5), 7.0);
    const std::string ruta = "bitacora_prueba.csv";
    VERIFICAR(b.exportarCsv(ruta));

    std::ifstream in(ruta);
    std::string cabecera, fila, extra;
    std::getline(in, cabecera);
    std::getline(in, fila);
    VERIFICAR(cabecera == "llegada_ms,rango,chunk,paquetes,norma_malla,energia,motor_ms");
    VERIFICAR(fila.rfind("7.000,1,0,20,", 0) == 0);
    VERIFICAR(!std::getline(in, extra));
    std::remove(ruta.c_str());

    VERIFICAR(!b.exportarCsv("/directorio/que/no/existe/x.csv"));
}

static void pruebaHilos() {
    std::printf("* registrar desde varios hilos\n");
    constexpr int HILOS = 8;
    constexpr int POR_HILO = 500;
    ClusterBitacora b;
    {
        std::vector<std::jthread> hilos;
        for (int h = 0; h < HILOS; ++h) {
            hilos.emplace_back([&b, h] {
                for (int i = 0; i < POR_HILO; ++i) {
                    b.registrar(resultado(h + 1, h * POR_HILO + i, 1, 0.5, 1.0), i);
                }
            });
        }
    }
    TotalesBitacora t = b.totales();
    VERIFICAR(t.chunks == HILOS * POR_HILO);
    VERIFICAR(t.paquetes == HILOS * POR_HILO);
    VERIFICAR(!b.hayDuplicados());
}

int main() {
    pruebaOrden();
    pruebaTotales();
    pruebaCsv();
    pruebaHilos();

    ClusterBitacora ejemplo;
    ejemplo.registrar(resultado(1, 0, 20, 1.042, 482.15), 12.3);
    ejemplo.registrar(resultado(2, 1, 20, 1.089, 491.03), 15.8);
    ejemplo.imprimir(stdout, ClusterBitacora::Orden::POR_RANGO);

    std::printf(g_fallas == 0 ? "[test_cluster_bitacora] OK\n"
                              : "[test_cluster_bitacora] %d FALLA(S)\n", g_fallas);
    return g_fallas == 0 ? 0 : 1;
}
