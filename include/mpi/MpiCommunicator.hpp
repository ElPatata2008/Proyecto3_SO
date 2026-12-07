// =============================================================================
// MpiCommunicator.hpp  —  Módulo Alumno 1: Transporte y Serialización MPI
// -----------------------------------------------------------------------------
// Envoltorio ("wrapper") seguro sobre el envío y la recepción de mensajes MPI.
// Los demás módulos (Maestro, Trabajador, Colector) NO llaman a MPI_Send o
// MPI_Recv directamente: usan esta clase.
//
// Qué agrega sobre MPI "crudo":
//   1. Tipos: send(chunk, ...) elige solo el MPI_Datatype correcto usando
//      PacketSerializer. No hay que pasar tamaños ni tipos a mano.
//   2. Errores: cada llamada se verifica y, si falla, lanza MpiError.
//   3. Validación: al recibir, comprueba que llegó exactamente un elemento
//      del tipo esperado (detecta etiquetas mal usadas).
//   4. Hilos: si MPI entregó MPI_THREAD_MULTIPLE, varios hilos pueden usar
//      el mismo MpiCommunicator a la vez. Si entregó un nivel menor, todas
//      las llamadas MPI se serializan con un std::mutex (sección 4.1). Las
//      esperas se hacen sondeando con MPI_Test, para no bloquear a los demás
//      hilos mientras se espera un mensaje.
//   5. Sondeo seguro entre hilos: probe() usa MPI_Mprobe ("matched probe"),
//      así el mensaje sondeado queda reservado y ningún otro hilo lo roba
//      entre el probe y la recepción.
//
// Ejemplo (Maestro):
//     MpiCommunicator comm(env, serializer);
//     comm.send(chunk, workerRank, TAG_WORK);
//     auto msg = comm.probe();                    // cualquier origen/etiqueta
//     if (msg.tag == TAG_DONE) {
//         ChunkResult r;
//         comm.receive(msg, r);
//     }
// =============================================================================
#pragma once

#include "mpi/MpiEnvironment.hpp"
#include "mpi/MpiError.hpp"
#include "mpi/MpiTags.hpp"
#include "mpi/PacketSerializer.hpp"

#include <mpi.h>

#include <memory>
#include <mutex>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace cluster::mpi {

class MpiCommunicator;

// -----------------------------------------------------------------------------
// Información de un mensaje que llegó y todavía no se ha recibido.
// Lo devuelve probe()/tryProbe(); se completa con receive() o receiveSignal().
// -----------------------------------------------------------------------------
struct Message {
    int source = MPI_ANY_SOURCE;  // rango que lo envió
    int tag    = MPI_ANY_TAG;     // etiqueta (TAG_WORK, TAG_DONE, ...)

    bool pending() const noexcept { return handle != MPI_MESSAGE_NULL; }

private:
    friend class MpiCommunicator;
    MPI_Message handle = MPI_MESSAGE_NULL;
    MPI_Status  status{};
};

// -----------------------------------------------------------------------------
// Envío no bloqueante en curso (resultado de isend).
// Guarda una COPIA del dato, porque MPI exige que el búfer siga existiendo
// hasta que el envío termine. Si el objeto se destruye antes de llamar a
// wait(), el destructor espera solo (nunca queda un envío "colgando").
// -----------------------------------------------------------------------------
template <typename T>
class SendHandle {
public:
    SendHandle() = default;
    SendHandle(SendHandle&& other) noexcept { *this = std::move(other); }
    SendHandle& operator=(SendHandle&& other) noexcept;
    SendHandle(const SendHandle&)            = delete;
    SendHandle& operator=(const SendHandle&) = delete;
    ~SendHandle();

    // Bloquea hasta que el envío termine.
    void wait();
    // true si el envío ya terminó (no bloquea).
    bool test();
    bool active() const noexcept { return request_ != MPI_REQUEST_NULL; }

private:
    friend class MpiCommunicator;
    SendHandle(MpiCommunicator* comm, std::unique_ptr<T> buffer)
        : comm_(comm), buffer_(std::move(buffer)) {}

    MpiCommunicator*   comm_    = nullptr;
    std::unique_ptr<T> buffer_;
    MPI_Request        request_ = MPI_REQUEST_NULL;
};

// -----------------------------------------------------------------------------
class MpiCommunicator {
public:
    MpiCommunicator(const MpiEnvironment& env,
                    const PacketSerializer& serializer,
                    MPI_Comm comm = MPI_COMM_WORLD);

    MpiCommunicator(const MpiCommunicator&)            = delete;
    MpiCommunicator& operator=(const MpiCommunicator&) = delete;

    int rank() const noexcept { return rank_; }
    int size() const noexcept { return size_; }
    // true si las llamadas MPI se están serializando con el mutex.
    bool serialized() const noexcept { return serialize_; }
    MPI_Comm raw() const noexcept { return comm_; }

    // ---- Envío ---------------------------------------------------------------
    // Envío bloqueante de un dato (WorkChunk, ChunkResult, AbortNotice,
    // int, double...). Retorna cuando el búfer se puede reutilizar.
    template <typename T>
    void send(const T& value, int dest, int tag);

    // Envío no bloqueante (MPI_Isend). Copia el dato internamente.
    template <typename T>
    [[nodiscard]] SendHandle<T> isend(const T& value, int dest, int tag);

    // Mensaje sin datos, solo la etiqueta (por ejemplo TAG_STOP).
    void sendSignal(int dest, int tag);

    // Atajo para avisar una falla: construye y envía un AbortNotice.
    void sendAbort(int dest, int errorCode, int chunkId, const std::string& text);

    // ---- Recepción directa ---------------------------------------------------
    // Recibe un dato de tipo T. Retorna origen y etiqueta del mensaje.
    // Lanza MpiError/std::runtime_error si llega algo de otro tamaño.
    template <typename T>
    Message recv(T& out, int source = MPI_ANY_SOURCE, int tag = MPI_ANY_TAG);

    // Recibe un mensaje sin datos (TAG_STOP).
    Message recvSignal(int source = MPI_ANY_SOURCE, int tag = MPI_ANY_TAG);

    // ---- Sondeo + recepción (para atender varias etiquetas) ------------------
    // Espera hasta que llegue un mensaje que calce y lo reserva.
    Message probe(int source = MPI_ANY_SOURCE, int tag = MPI_ANY_TAG);
    // Igual que probe, pero no bloquea: std::nullopt si no hay mensajes.
    std::optional<Message> tryProbe(int source = MPI_ANY_SOURCE, int tag = MPI_ANY_TAG);

    // Recibe el dato de un mensaje obtenido con probe/tryProbe.
    template <typename T>
    void receive(Message& msg, T& out);
    // Recibe un mensaje sin datos obtenido con probe/tryProbe.
    void receiveSignal(Message& msg);

    // ---- Operaciones colectivas ----------------------------------------------
    // TODOS los procesos del comunicador deben llamarlas, en el mismo orden,
    // y desde un solo hilo por proceso (regla de MPI).
    void barrier();

    // Suma de un valor de todos los procesos. El resultado es válido solo en
    // `root`; en los demás retorna T{}.
    template <typename T>
    T reduceSum(const T& local, int root);

    // Junta un dato de cada proceso. En `root` retorna un vector con size()
    // elementos ordenados por rango; en los demás, un vector vacío.
    template <typename T>
    std::vector<T> gather(const T& local, int root);

    // Termina todos los procesos de este comunicador.
    [[noreturn]] void abort(int errorCode) noexcept;

private:
    template <typename T> friend class SendHandle;

    // Ejecuta una llamada MPI respetando el modo de hilos.
    template <typename F>
    auto locked(F&& fn) {
        if (serialize_) {
            std::lock_guard<std::mutex> guard(mutex_);
            return fn();
        }
        return fn();
    }

    // Espera a que termine una operación no bloqueante sin acaparar el mutex.
    void waitFor(MPI_Request& request, MPI_Status* status, const char* where);
    bool testFor(MPI_Request& request, MPI_Status* status, const char* where);

    // Comprueba que el mensaje trae exactamente un elemento de `type`.
    static void checkSingleElement(const MPI_Status& status, MPI_Datatype type,
                                   const char* where);

    MPI_Comm                comm_;
    const PacketSerializer& serializer_;
    bool                    serialize_;
    std::mutex              mutex_;
    int                     rank_ = 0;
    int                     size_ = 1;
};

// =============================================================================
// Implementación de las plantillas (deben estar en el header)
// =============================================================================

template <typename T>
void MpiCommunicator::send(const T& value, int dest, int tag) {
    const MPI_Datatype type = serializer_.typeOf<T>();
    if (!serialize_) {
        checkMpi(MPI_Send(&value, 1, type, dest, tag, comm_), "MPI_Send");
        return;
    }
    // Modo serializado: Isend + espera sondeando, sin retener el mutex.
    MPI_Request request = MPI_REQUEST_NULL;
    locked([&] { checkMpi(MPI_Isend(&value, 1, type, dest, tag, comm_, &request), "MPI_Isend"); });
    waitFor(request, MPI_STATUS_IGNORE, "MPI_Send");
}

template <typename T>
SendHandle<T> MpiCommunicator::isend(const T& value, int dest, int tag) {
    SendHandle<T> handle(this, std::make_unique<T>(value));
    const MPI_Datatype type = serializer_.typeOf<T>();
    locked([&] {
        checkMpi(MPI_Isend(handle.buffer_.get(), 1, type, dest, tag, comm_, &handle.request_),
                 "MPI_Isend");
    });
    return handle;
}

template <typename T>
Message MpiCommunicator::recv(T& out, int source, int tag) {
    const MPI_Datatype type = serializer_.typeOf<T>();
    Message info;
    if (!serialize_) {
        checkMpi(MPI_Recv(&out, 1, type, source, tag, comm_, &info.status), "MPI_Recv");
    } else {
        MPI_Request request = MPI_REQUEST_NULL;
        locked([&] { checkMpi(MPI_Irecv(&out, 1, type, source, tag, comm_, &request), "MPI_Irecv"); });
        waitFor(request, &info.status, "MPI_Recv");
    }
    checkSingleElement(info.status, type, "recv");
    info.source = info.status.MPI_SOURCE;
    info.tag    = info.status.MPI_TAG;
    return info;
}

template <typename T>
void MpiCommunicator::receive(Message& msg, T& out) {
    if (!msg.pending()) {
        throw std::logic_error("receive: el mensaje ya fue recibido o no viene de probe()");
    }
    const MPI_Datatype type = serializer_.typeOf<T>();

    int count = MPI_UNDEFINED;
    MPI_Get_count(&msg.status, type, &count);
    if (count != 1) {
        // Igual hay que sacarlo de la cola para no dejarlo "reservado".
        int bytes = 0;
        MPI_Get_count(&msg.status, MPI_BYTE, &bytes);
        std::vector<char> discard(static_cast<std::size_t>(bytes > 0 ? bytes : 1));
        locked([&] { MPI_Mrecv(discard.data(), bytes, MPI_BYTE, &msg.handle, MPI_STATUS_IGNORE); });
        throw std::runtime_error("receive: el mensaje (etiqueta " + std::to_string(msg.tag) +
                                 ", origen " + std::to_string(msg.source) +
                                 ") no contiene exactamente un elemento del tipo pedido");
    }
    if (!serialize_) {
        checkMpi(MPI_Mrecv(&out, 1, type, &msg.handle, MPI_STATUS_IGNORE), "MPI_Mrecv");
    } else {
        MPI_Request request = MPI_REQUEST_NULL;
        locked([&] { checkMpi(MPI_Imrecv(&out, 1, type, &msg.handle, &request), "MPI_Imrecv"); });
        waitFor(request, MPI_STATUS_IGNORE, "MPI_Mrecv");
    }
    msg.handle = MPI_MESSAGE_NULL;
}

template <typename T>
T MpiCommunicator::reduceSum(const T& local, int root) {
    const MPI_Datatype type = serializer_.typeOf<T>();
    T result{};
    MPI_Request request = MPI_REQUEST_NULL;
    locked([&] {
        checkMpi(MPI_Ireduce(&local, &result, 1, type, MPI_SUM, root, comm_, &request), "MPI_Ireduce");
    });
    waitFor(request, MPI_STATUS_IGNORE, "MPI_Reduce");
    return result;
}

template <typename T>
std::vector<T> MpiCommunicator::gather(const T& local, int root) {
    const MPI_Datatype type = serializer_.typeOf<T>();
    std::vector<T> all;
    if (rank_ == root) {
        all.resize(static_cast<std::size_t>(size_));
    }
    MPI_Request request = MPI_REQUEST_NULL;
    locked([&] {
        checkMpi(MPI_Igather(&local, 1, type, all.data(), 1, type, root, comm_, &request),
                 "MPI_Igather");
    });
    waitFor(request, MPI_STATUS_IGNORE, "MPI_Gather");
    return all;
}

// ---- SendHandle -------------------------------------------------------------

template <typename T>
SendHandle<T>& SendHandle<T>::operator=(SendHandle&& other) noexcept {
    if (this != &other) {
        if (active()) {
            try { wait(); } catch (...) {}
        }
        comm_    = std::exchange(other.comm_, nullptr);
        buffer_  = std::move(other.buffer_);
        request_ = std::exchange(other.request_, MPI_REQUEST_NULL);
    }
    return *this;
}

template <typename T>
SendHandle<T>::~SendHandle() {
    if (active()) {
        try { wait(); } catch (...) {}  // un destructor no debe lanzar
    }
}

template <typename T>
void SendHandle<T>::wait() {
    if (active()) {
        comm_->waitFor(request_, MPI_STATUS_IGNORE, "MPI_Isend (wait)");
    }
}

template <typename T>
bool SendHandle<T>::test() {
    if (!active()) {
        return true;
    }
    return comm_->testFor(request_, MPI_STATUS_IGNORE, "MPI_Isend (test)");
}

} // namespace cluster::mpi
