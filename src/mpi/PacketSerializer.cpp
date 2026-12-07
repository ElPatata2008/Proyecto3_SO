// =============================================================================
// PacketSerializer.cpp  —  Módulo Alumno 1: Transporte y Serialización MPI
// =============================================================================
#include "mpi/PacketSerializer.hpp"
#include "mpi/MpiError.hpp"

#include <cstddef>  // offsetof

namespace cluster::mpi {

namespace {

// Crea un tipo derivado a partir de la descripción de sus campos y lo ajusta
// (resized) al tamaño real del struct, incluido el relleno final. Sin el
// "resize", enviar un arreglo de structs leería los elementos desplazados.
MPI_Datatype buildStructType(int count,
                             const int blockLengths[],
                             const MPI_Aint displacements[],
                             const MPI_Datatype types[],
                             MPI_Aint structSize,
                             const char* name) {
    MPI_Datatype raw = MPI_DATATYPE_NULL;
    checkMpi(MPI_Type_create_struct(count, blockLengths, displacements, types, &raw),
             "MPI_Type_create_struct");

    MPI_Datatype resized = MPI_DATATYPE_NULL;
    checkMpi(MPI_Type_create_resized(raw, 0, structSize, &resized),
             "MPI_Type_create_resized");
    MPI_Type_free(&raw);

    checkMpi(MPI_Type_commit(&resized), "MPI_Type_commit");
    MPI_Type_set_name(resized, name);  // útil al depurar
    return resized;
}

void freeType(MPI_Datatype& type) noexcept {
    int finalized = 0;
    MPI_Finalized(&finalized);
    if (!finalized && type != MPI_DATATYPE_NULL) {
        MPI_Type_free(&type);
    }
    type = MPI_DATATYPE_NULL;
}

} // namespace

PacketSerializer::PacketSerializer() {
    // ---- WorkChunk: 9 enteros consecutivos --------------------------------
    {
        const int          lengths[] = {9};
        const MPI_Aint     offsets[] = {offsetof(WorkChunk, chunkId)};
        const MPI_Datatype types[]   = {MPI_INT};
        static_assert(sizeof(WorkChunk) == 9 * sizeof(int),
                      "WorkChunk cambió: actualizar PacketSerializer");
        workChunkType_ = buildStructType(1, lengths, offsets, types,
                                         sizeof(WorkChunk), "WorkChunk");
    }

    // ---- ChunkResult: 4 enteros + 3 doubles -------------------------------
    {
        const int          lengths[] = {4, 3};
        const MPI_Aint     offsets[] = {offsetof(ChunkResult, chunkId),
                                        offsetof(ChunkResult, meshNorm)};
        const MPI_Datatype types[]   = {MPI_INT, MPI_DOUBLE};
        chunkResultType_ = buildStructType(2, lengths, offsets, types,
                                           sizeof(ChunkResult), "ChunkResult");
    }

    // ---- AbortNotice: 3 enteros + texto de 128 caracteres -----------------
    {
        const int          lengths[] = {3, AbortNotice::MESSAGE_SIZE};
        const MPI_Aint     offsets[] = {offsetof(AbortNotice, rank),
                                        offsetof(AbortNotice, message)};
        const MPI_Datatype types[]   = {MPI_INT, MPI_CHAR};
        abortNoticeType_ = buildStructType(2, lengths, offsets, types,
                                           sizeof(AbortNotice), "AbortNotice");
    }
}

PacketSerializer::~PacketSerializer() {
    freeType(workChunkType_);
    freeType(chunkResultType_);
    freeType(abortNoticeType_);
}

} // namespace cluster::mpi
