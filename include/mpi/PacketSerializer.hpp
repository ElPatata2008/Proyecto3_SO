// =============================================================================
// PacketSerializer.hpp  —  Módulo Alumno 1: Transporte y Serialización MPI
// -----------------------------------------------------------------------------
// Crea los tipos derivados MPI_Datatype que describen a MPI cómo están
// organizados en memoria WorkChunk, ChunkResult y AbortNotice.
//
// ¿Por qué tipos derivados? Un struct con int y double mezclados tiene
// "relleno" (padding) entre campos. Si se enviara como bytes crudos
// (MPI_BYTE) funcionaría entre equipos iguales, pero MPI no sabría qué es
// cada campo. Con MPI_Type_create_struct, MPI conoce el tipo y la posición
// exacta de cada campo y puede convertir datos entre arquitecturas.
//
// Ciclo de vida (RAII): el constructor crea y "commitea" los tipos; el
// destructor los libera con MPI_Type_free. Debe crearse DESPUÉS de
// MpiEnvironment para que se destruya ANTES de MPI_Finalize:
//
//     MpiEnvironment   env(argc, argv);
//     PacketSerializer serializer;          // usa MPI ya inicializado
// =============================================================================
#pragma once

#include "mpi/Packets.hpp"

#include <mpi.h>

namespace cluster::mpi {

class PacketSerializer {
public:
    PacketSerializer();
    ~PacketSerializer();

    PacketSerializer(const PacketSerializer&)            = delete;
    PacketSerializer& operator=(const PacketSerializer&) = delete;

    MPI_Datatype workChunkType()   const noexcept { return workChunkType_; }
    MPI_Datatype chunkResultType() const noexcept { return chunkResultType_; }
    MPI_Datatype abortNoticeType() const noexcept { return abortNoticeType_; }

    // Versión genérica: serializer.typeOf<WorkChunk>(), etc.
    // Usada por MpiCommunicator para elegir el tipo correcto automáticamente.
    template <typename T>
    MPI_Datatype typeOf() const noexcept;

private:
    MPI_Datatype workChunkType_   = MPI_DATATYPE_NULL;
    MPI_Datatype chunkResultType_ = MPI_DATATYPE_NULL;
    MPI_Datatype abortNoticeType_ = MPI_DATATYPE_NULL;
};

// --- Asociación tipo C++ -> MPI_Datatype -----------------------------------
template <> inline MPI_Datatype PacketSerializer::typeOf<WorkChunk>()   const noexcept { return workChunkType_; }
template <> inline MPI_Datatype PacketSerializer::typeOf<ChunkResult>() const noexcept { return chunkResultType_; }
template <> inline MPI_Datatype PacketSerializer::typeOf<AbortNotice>() const noexcept { return abortNoticeType_; }
template <> inline MPI_Datatype PacketSerializer::typeOf<int>()         const noexcept { return MPI_INT; }
template <> inline MPI_Datatype PacketSerializer::typeOf<double>()      const noexcept { return MPI_DOUBLE; }
template <> inline MPI_Datatype PacketSerializer::typeOf<long long>()   const noexcept { return MPI_LONG_LONG; }
template <> inline MPI_Datatype PacketSerializer::typeOf<char>()        const noexcept { return MPI_CHAR; }

} // namespace cluster::mpi
