// =============================================================================
// MpiCommunicator.cpp  —  Módulo Alumno 1: Transporte y Serialización MPI
// =============================================================================
#include "mpi/MpiCommunicator.hpp"

#include <chrono>
#include <cstdlib>
#include <cstring>
#include <thread>

namespace cluster::mpi {

namespace {
// Pausa corta entre sondeos en modo serializado, para no gastar 100% de CPU.
constexpr auto POLL_INTERVAL = std::chrono::microseconds(50);
} // namespace

MpiCommunicator::MpiCommunicator(const MpiEnvironment& env,
                                 const PacketSerializer& serializer,
                                 MPI_Comm comm)
    : comm_(comm),
      serializer_(serializer),
      serialize_(!env.threadMultipleSupported()) {
    MPI_Comm_set_errhandler(comm_, MPI_ERRORS_RETURN);
    checkMpi(MPI_Comm_rank(comm_, &rank_), "MPI_Comm_rank");
    checkMpi(MPI_Comm_size(comm_, &size_), "MPI_Comm_size");
}

// ---- Esperas ----------------------------------------------------------------

void MpiCommunicator::waitFor(MPI_Request& request, MPI_Status* status, const char* where) {
    if (!serialize_) {
        // Con MPI_THREAD_MULTIPLE se puede esperar directamente.
        checkMpi(MPI_Wait(&request, status), where);
        return;
    }
    // Modo serializado: se toma el mutex solo durante cada MPI_Test, así otros
    // hilos pueden seguir enviando y recibiendo mientras este espera.
    while (!testFor(request, status, where)) {
        std::this_thread::sleep_for(POLL_INTERVAL);
    }
}

bool MpiCommunicator::testFor(MPI_Request& request, MPI_Status* status, const char* where) {
    int done = 0;
    locked([&] { checkMpi(MPI_Test(&request, &done, status), where); });
    return done != 0;
}

void MpiCommunicator::checkSingleElement(const MPI_Status& status, MPI_Datatype type,
                                         const char* where) {
    int count = MPI_UNDEFINED;
    MPI_Get_count(&status, type, &count);
    if (count != 1) {
        throw std::runtime_error(std::string(where) +
                                 ": el mensaje no contiene exactamente un elemento del tipo "
                                 "esperado (¿etiqueta o tipo equivocados?)");
    }
}

// ---- Señales (mensajes sin datos) ------------------------------------------

void MpiCommunicator::sendSignal(int dest, int tag) {
    if (!serialize_) {
        checkMpi(MPI_Send(nullptr, 0, MPI_BYTE, dest, tag, comm_), "MPI_Send (señal)");
        return;
    }
    MPI_Request request = MPI_REQUEST_NULL;
    locked([&] {
        checkMpi(MPI_Isend(nullptr, 0, MPI_BYTE, dest, tag, comm_, &request), "MPI_Isend (señal)");
    });
    waitFor(request, MPI_STATUS_IGNORE, "MPI_Send (señal)");
}

Message MpiCommunicator::recvSignal(int source, int tag) {
    Message info;
    if (!serialize_) {
        checkMpi(MPI_Recv(nullptr, 0, MPI_BYTE, source, tag, comm_, &info.status),
                 "MPI_Recv (señal)");
    } else {
        MPI_Request request = MPI_REQUEST_NULL;
        locked([&] {
            checkMpi(MPI_Irecv(nullptr, 0, MPI_BYTE, source, tag, comm_, &request),
                     "MPI_Irecv (señal)");
        });
        waitFor(request, &info.status, "MPI_Recv (señal)");
    }
    info.source = info.status.MPI_SOURCE;
    info.tag    = info.status.MPI_TAG;
    return info;
}

void MpiCommunicator::sendAbort(int dest, int errorCode, int chunkId, const std::string& text) {
    AbortNotice notice;
    notice.rank      = rank_;
    notice.errorCode = errorCode;
    notice.chunkId   = chunkId;
    std::strncpy(notice.message, text.c_str(), AbortNotice::MESSAGE_SIZE - 1);
    notice.message[AbortNotice::MESSAGE_SIZE - 1] = '\0';
    send(notice, dest, TAG_ABORT);
}

// ---- Sondeo -------------------------------------------------------------------

Message MpiCommunicator::probe(int source, int tag) {
    if (!serialize_) {
        Message msg;
        checkMpi(MPI_Mprobe(source, tag, comm_, &msg.handle, &msg.status), "MPI_Mprobe");
        msg.source = msg.status.MPI_SOURCE;
        msg.tag    = msg.status.MPI_TAG;
        return msg;
    }
    for (;;) {
        if (auto msg = tryProbe(source, tag)) {
            return *msg;
        }
        std::this_thread::sleep_for(POLL_INTERVAL);
    }
}

std::optional<Message> MpiCommunicator::tryProbe(int source, int tag) {
    Message msg;
    int found = 0;
    locked([&] {
        checkMpi(MPI_Improbe(source, tag, comm_, &found, &msg.handle, &msg.status), "MPI_Improbe");
    });
    if (!found) {
        return std::nullopt;
    }
    msg.source = msg.status.MPI_SOURCE;
    msg.tag    = msg.status.MPI_TAG;
    return msg;
}

void MpiCommunicator::receiveSignal(Message& msg) {
    if (!msg.pending()) {
        throw std::logic_error("receiveSignal: el mensaje ya fue recibido o no viene de probe()");
    }
    int bytes = 0;
    MPI_Get_count(&msg.status, MPI_BYTE, &bytes);
    if (bytes != 0) {
        std::vector<char> discard(static_cast<std::size_t>(bytes));
        locked([&] { MPI_Mrecv(discard.data(), bytes, MPI_BYTE, &msg.handle, MPI_STATUS_IGNORE); });
        throw std::runtime_error("receiveSignal: se esperaba un mensaje sin datos (etiqueta " +
                                 std::to_string(msg.tag) + ")");
    }
    locked([&] {
        checkMpi(MPI_Mrecv(nullptr, 0, MPI_BYTE, &msg.handle, MPI_STATUS_IGNORE), "MPI_Mrecv (señal)");
    });
    msg.handle = MPI_MESSAGE_NULL;
}

// ---- Colectivas ----------------------------------------------------------------

void MpiCommunicator::barrier() {
    MPI_Request request = MPI_REQUEST_NULL;
    locked([&] { checkMpi(MPI_Ibarrier(comm_, &request), "MPI_Ibarrier"); });
    waitFor(request, MPI_STATUS_IGNORE, "MPI_Barrier");
}

void MpiCommunicator::abort(int errorCode) noexcept {
    MPI_Abort(comm_, errorCode);
    std::abort();
}

} // namespace cluster::mpi
