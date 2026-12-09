// =============================================================================
// test_bounded_buffer.cpp  —  Módulo Alumno 4: Extensión Motor Heterogéneo
// ^ Pruebas de BoundedBuffer<T> (sin MPI ni GPU): capacidad, orden FIFO,
// ^ bloqueo cuando está lleno, close(), abort() y varios productores y
// ^ consumidores a la vez.
// =============================================================================
#include "engine/BoundedBuffer.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <stdexcept>
#include <thread>
#include <vector>

using pipeline::engine::BoundedBuffer;
using pipeline::engine::BufferState;

static int fallas = 0;

#define VERIFICAR(cond)                                                             \
    do {                                                                            \
        if (!(cond)) {                                                              \
            std::fprintf(stderr, "  FALLA %s:%d  %s\n", __FILE__, __LINE__, #cond); \
            ++fallas;                                                               \
        }                                                                           \
    } while (0)

static void pruebaCapacidadInvalida() {
    std::printf("* capacidad 0 lanza excepcion\n");
    bool lanzo = false;
    try { BoundedBuffer<int> b(0); } catch (const std::invalid_argument&) { lanzo = true; }
    VERIFICAR(lanzo);
}

static void pruebaFifo() {
    std::printf("* orden FIFO y tamaño\n");
    BoundedBuffer<int> b(3);
    VERIFICAR(b.capacity() == 3);
    VERIFICAR(b.empty());
    VERIFICAR(b.push(1) && b.push(2) && b.push(3));
    VERIFICAR(b.size() == 3);
    VERIFICAR(b.pop().value() == 1);
    VERIFICAR(b.pop().value() == 2);
    VERIFICAR(b.pop().value() == 3);
    VERIFICAR(b.empty());
}

static void pruebaBloqueoLleno() {
    std::printf("* push espera mientras esta lleno\n");
    BoundedBuffer<int> b(1);
    VERIFICAR(b.push(10));
    std::atomic<bool> insertado{false};
    std::jthread productor([&] {
        b.push(20);  // debe bloquearse hasta que haya espacio
        insertado = true;
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    VERIFICAR(!insertado.load());
    VERIFICAR(b.pop().value() == 10);
    productor.join();
    VERIFICAR(insertado.load());
    VERIFICAR(b.pop().value() == 20);
}

static void pruebaClose() {
    std::printf("* close: se vacia lo pendiente y luego pop devuelve nullopt\n");
    BoundedBuffer<int> b(4);
    b.push(1);
    b.push(2);
    b.close();
    VERIFICAR(b.state() == BufferState::CLOSED);
    VERIFICAR(!b.push(3));  // ya no acepta
    VERIFICAR(b.pop().value() == 1);
    VERIFICAR(b.pop().value() == 2);
    VERIFICAR(!b.pop().has_value());

    // close despierta a un consumidor que esperaba en una cola vacía
    BoundedBuffer<int> vacia(2);
    std::atomic<bool> salio{false};
    std::jthread consumidor([&] {
        VERIFICAR(!vacia.pop().has_value());
        salio = true;
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    vacia.close();
    consumidor.join();
    VERIFICAR(salio.load());
}

static void pruebaAbort() {
    std::printf("* abort: descarta lo pendiente y despierta a todos\n");
    BoundedBuffer<int> b(1);
    b.push(1);
    std::atomic<bool> productorSalio{false};
    std::jthread productor([&] {
        VERIFICAR(!b.push(2));  // estaba bloqueado; abort lo libera con false
        productorSalio = true;
    });
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    b.abort();
    productor.join();
    VERIFICAR(productorSalio.load());
    VERIFICAR(b.state() == BufferState::ABORTED);
    VERIFICAR(!b.pop().has_value());  // lo pendiente se descartó
    VERIFICAR(b.empty());
}

static void pruebaConcurrencia() {
    std::printf("* 4 productores y 3 consumidores\n");
    constexpr int PRODUCTORES = 4, CONSUMIDORES = 3, POR_PRODUCTOR = 2000;
    BoundedBuffer<int> b(8);
    std::atomic<long long> suma{0};
    std::atomic<int> recibidos{0};
    {
        std::vector<std::jthread> consumidores;
        for (int c = 0; c < CONSUMIDORES; ++c) {
            consumidores.emplace_back([&] {
                while (auto v = b.pop()) {
                    suma += *v;
                    ++recibidos;
                }
            });
        }
        {
            std::vector<std::jthread> productores;
            for (int p = 0; p < PRODUCTORES; ++p) {
                productores.emplace_back([&b, p] {
                    for (int i = 1; i <= POR_PRODUCTOR; ++i) b.push(p * POR_PRODUCTOR + i);
                });
            }
        }  // esperar productores
        b.close();
    }  // esperar consumidores
    const long long n = static_cast<long long>(PRODUCTORES) * POR_PRODUCTOR;
    VERIFICAR(recibidos.load() == n);
    VERIFICAR(suma.load() == n * (n + 1) / 2);
}

int main() {
    pruebaCapacidadInvalida();
    pruebaFifo();
    pruebaBloqueoLleno();
    pruebaClose();
    pruebaAbort();
    pruebaConcurrencia();
    std::printf(fallas == 0 ? "[test_bounded_buffer] OK\n" : "[test_bounded_buffer] %d FALLA(S)\n", fallas);
    return fallas == 0 ? 0 : 1;
}
