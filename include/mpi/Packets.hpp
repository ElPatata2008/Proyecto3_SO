// =============================================================================
// Packets.hpp  —  Módulo Alumno 1: Transporte y Serialización MPI
// -----------------------------------------------------------------------------
// Estructuras de datos que viajan por la red entre los procesos del clúster.
// Son la "interfaz formal" entre módulos: el Maestro (Alumno 2) crea
// WorkChunk, el Trabajador (Alumno 3) devuelve ChunkResult y el Colector
// (Alumno 5) los consolida.
//
// Reglas para que se puedan enviar con MPI:
//   * Solo tipos simples (int, double, char[N]); nada de std::string,
//     std::vector ni punteros, porque su contenido no está dentro del struct.
//   * Si se agrega o cambia un campo, hay que actualizar también
//     PacketSerializer.cpp (allí se describe cada campo a MPI).
// =============================================================================
#pragma once

#include <type_traits>

namespace cluster::mpi {

// Descriptor de un lote de trabajo. Maestro -> Trabajador con TAG_WORK.
// Los campos vienen del archivo escenario_global.work (sección 4.3).
struct WorkChunk {
    int chunkId              = -1;  // número de lote (0 .. Total_Chunks-1)
    int totalChunks          = 0;   // <Total_Chunks_Escena>
    int queueCapacity        = 0;   // <Capacidad_Queue_Local>
    int gammaThreads         = 0;   // <Num_Gamma_Threads>
    int gammaDispatchMs      = 0;   // <Tiempo_Despacho_Gamma>
    int alfaThreads          = 0;   // <Num_Alfa_Threads>
    int alfaPacketsPerChunk  = 0;   // <Paquetes_Alfa_Por_Chunk>
    int betaThreads          = 0;   // <Num_Beta_Threads>
    int betaPacketsPerChunk  = 0;   // <Paquetes_Beta_Por_Chunk>
};

// Resultado de un lote procesado. Trabajador -> Maestro (TAG_DONE) y
// Trabajador -> Colector (TAG_RESULT).
struct ChunkResult {
    int    chunkId        = -1;
    int    workerRank     = -1;
    int    packets        = 0;    // paquetes procesados en el lote
    int    status         = 0;    // 0 = OK; distinto de 0 = código de error
    double meshNorm       = 0.0;  // norma geométrica (CUDA)
    double kineticEnergy  = 0.0;  // energía cinética (OpenMP)
    double elapsedMs      = 0.0;  // tiempo de procesamiento del lote
};

// Notificación de falla crítica en un nodo. Se envía con TAG_ABORT.
struct AbortNotice {
    static constexpr int MESSAGE_SIZE = 128;

    int  rank      = -1;
    int  errorCode = 0;
    int  chunkId   = -1;               // lote que se estaba procesando (-1 si ninguno)
    char message[MESSAGE_SIZE] = {};   // texto terminado en '\0'
};

static_assert(std::is_trivially_copyable_v<WorkChunk>,   "WorkChunk debe ser trivialmente copiable");
static_assert(std::is_trivially_copyable_v<ChunkResult>, "ChunkResult debe ser trivialmente copiable");
static_assert(std::is_trivially_copyable_v<AbortNotice>, "AbortNotice debe ser trivialmente copiable");

} // namespace cluster::mpi
