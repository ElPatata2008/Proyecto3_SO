// =============================================================================
// MpiTags.hpp  —  Módulo Alumno 1: Transporte y Serialización MPI
// -----------------------------------------------------------------------------
// Etiquetas (MPI_Tag) del protocolo Maestro <-> Trabajadores definidas en la
// sección 4.2 del enunciado. Todos los módulos deben usar estas constantes en
// lugar de números "mágicos", para que el protocolo quede en un único lugar.
// =============================================================================
#pragma once

namespace cluster::mpi {

enum Tag : int {
    TAG_WORK  = 1,  // Maestro -> Trabajador : descriptor de lote (WorkChunk)
    TAG_DONE  = 2,  // Trabajador -> Maestro : lote terminado (ChunkResult)
    TAG_ABORT = 3,  // Cualquiera -> Maestro : falla crítica (AbortNotice)
    TAG_STOP  = 4,  // Maestro -> Trabajador : no hay más trabajo (sin datos)

    // Etiqueta para el envío de resultados Trabajador -> Colector.
    // No está en el enunciado como etiqueta de control; se usa un valor alto
    // para que nunca se confunda con las cuatro anteriores.
    TAG_RESULT = 10
};

// Rango del Maestro según la topología del enunciado (sección 2.1).
inline constexpr int MASTER_RANK = 0;

} // namespace cluster::mpi
