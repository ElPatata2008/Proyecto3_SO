#pragma once

#include <queue>
#include <mutex>
#include <condition_variable>
#include <optional>
#include <stdexcept>

namespace pipeline::engine {

template <typename T>
class BoundedBuffer {

private:

    std::queue<T> cola;
    std::mutex mutex;
    std::condition_variable puede_insertar;
    std::condition_variable puede_extraer;
    size_t capacidad;
    bool cerrado = false;
    bool abortado = false;

public:

    BoundedBuffer(size_t capacidad) {

        if (capacidad == 0) {
            throw std::invalid_argument("Capacidad invalida");
        }
        this->capacidad = capacidad;
    }

    bool push(T elemento) {

        std::unique_lock<std::mutex> lock(mutex);
        puede_insertar.wait(lock, [this]() {
            return cola.size() < capacidad
                   || cerrado || abortado;
        });
        if (cerrado || abortado) {
            return false;
        }
        cola.push(std::move(elemento));
        puede_extraer.notify_one();
        return true;
    }

    std::optional<T> pop() {
        std::unique_lock<std::mutex> lock(mutex);
        puede_extraer.wait(lock, [this]() {
            return !cola.empty() || cerrado || abortado;
        });
        if (abortado || cola.empty()) {
            return std::nullopt;
        }
        T elemento = std::move(cola.front());
        cola.pop();
        puede_insertar.notify_one();
        return elemento;
    }

    void close() {
        std::lock_guard<std::mutex> lock(mutex);
        cerrado = true;
        puede_insertar.notify_all();
        puede_extraer.notify_all();
    }
    void abort() {
        std::lock_guard<std::mutex> lock(mutex);
        abortado = true;
        while (!cola.empty()) {
            cola.pop();
        }
        puede_insertar.notify_all();
        puede_extraer.notify_all();
    }

    size_t size() {
        std::lock_guard<std::mutex> lock(mutex);
        return cola.size();
    }

    size_t capacity() {
        return capacidad;
    }

    bool empty() {
        std::lock_guard<std::mutex> lock(mutex);
        return cola.empty();
    }

};

}