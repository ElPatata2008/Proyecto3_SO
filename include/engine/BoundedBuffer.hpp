#pragma once

#include <condition_variable>
#include <cstddef>
#include <mutex>
#include <optional>
#include <queue>
#include <stdexcept>
#include <utility>

namespace pipeline::engine {

enum class BufferState {
    OPEN,
    CLOSED,
    ABORTED
};

template <typename T>
class BoundedBuffer {

private:

    std::queue<T> cola;

    const std::size_t capacidad;

    mutable std::mutex mutex;

    std::condition_variable puedeInsertar;
    std::condition_variable puedeExtraer;

    BufferState estado = BufferState::OPEN;

public:

    explicit BoundedBuffer(std::size_t capacidad)
        : capacidad(capacidad) {

        if (capacidad == 0) {
            throw std::invalid_argument(
                "La capacidad debe ser mayor que cero"
            );
        }
    }

    BoundedBuffer(const BoundedBuffer&) = delete;

    BoundedBuffer& operator=(const BoundedBuffer&) = delete;

    bool push(T elemento) {

        std::unique_lock<std::mutex> lock(mutex);

        puedeInsertar.wait(lock, [this]() {
            return cola.size() < capacidad ||
                   estado != BufferState::OPEN;
        });

        if (estado != BufferState::OPEN) {
            return false;
        }

        cola.push(std::move(elemento));

        lock.unlock();

        puedeExtraer.notify_one();

        return true;
    }

    std::optional<T> pop() {

        std::unique_lock<std::mutex> lock(mutex);

        puedeExtraer.wait(lock, [this]() {
            return !cola.empty() ||
                   estado != BufferState::OPEN;
        });

        if (estado == BufferState::ABORTED) {
            return std::nullopt;
        }

        if (cola.empty()) {
            return std::nullopt;
        }

        T elemento = std::move(cola.front());

        cola.pop();

        lock.unlock();

        puedeInsertar.notify_one();

        return elemento;
    }

    void close() noexcept {

        {
            std::lock_guard<std::mutex> lock(mutex);

            if (estado == BufferState::OPEN) {
                estado = BufferState::CLOSED;
            }
        }

        puedeInsertar.notify_all();
        puedeExtraer.notify_all();
    }

    void abort() noexcept {

        {
            std::lock_guard<std::mutex> lock(mutex);

            estado = BufferState::ABORTED;

            std::queue<T> vacia;

            cola.swap(vacia);
        }

        puedeInsertar.notify_all();
        puedeExtraer.notify_all();
    }

    std::size_t size() const {

        std::lock_guard<std::mutex> lock(mutex);

        return cola.size();
    }

    std::size_t capacity() const noexcept {

        return capacidad;
    }

    bool empty() const {

        std::lock_guard<std::mutex> lock(mutex);

        return cola.empty();
    }

    BufferState state() const {

        std::lock_guard<std::mutex> lock(mutex);

        return estado;
    }

};

}
