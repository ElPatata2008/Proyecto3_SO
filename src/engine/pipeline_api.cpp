
#include "pipeline_api.h"

#include "engine/BoundedBuffer.hpp"
#include "engine/MotorMallaCUDA.hpp"
#include "engine/SolverFisicaOMP.hpp"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <limits>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <utility>

using namespace pipeline::engine;

namespace {

struct PaqueteMalla {

    std::vector<Punto3D> puntos;

};

struct PaqueteFisica {

    std::vector<Particula> particulas;

};

struct Motor {

    std::unique_ptr<BoundedBuffer<PaqueteMalla>> colaMalla;

    std::unique_ptr<BoundedBuffer<PaqueteFisica>> colaFisica;

    MotorMallaCUDA malla;

    SolverFisicaOMP fisica;

    std::vector<std::jthread> productores;

    std::jthread consumidorCUDA;

    std::jthread consumidorOpenMP;

    std::atomic<std::uint64_t> siguienteMalla{0};

    std::atomic<std::uint64_t> siguienteFisica{0};

    std::atomic<int> paquetesProcesados{0};

    std::atomic<bool> fallo{false};

    int hilosCUDA = 0;

    int hilosOpenMP = 0;

    int tiempoDespacho = 0;

    bool iniciado = false;

};

std::unique_ptr<Motor> motor;

pipeline_metrics_t metricas{};

std::string ultimoError;

std::mutex mutexAPI;

std::mutex mutexError;

std::mutex mutexMetricas;

void guardarError(const std::string& mensaje) {

    std::lock_guard<std::mutex> lock(mutexError);

    ultimoError = mensaje;
}

std::vector<Punto3D> crearPuntos(std::uint64_t id) {

    std::vector<Punto3D> puntos;

    for (int i = 0; i < 128; i++) {

        float x = static_cast<float>(id + 1) * (1.0f + i * 0.01f);

        float y = static_cast<float>((id + i * 3) % 17) * 0.125f;

        float z = static_cast<float>((id * 2 + i) % 23) * 0.0625f;

        puntos.push_back({x, y, z});
    }

    return puntos;
}

std::vector<Particula> crearParticulas(std::uint64_t id) {

    std::vector<Particula> particulas;

    for (int i = 0; i < 256; i++) {

        std::uint64_t indice = id + i;

        double masa = 0.5 + (indice % 10) * 0.1;

        double vx = 0.01 * ((id % 7) + 1 + (i % 13));

        double vy = 0.02 * ((i % 9) - 4);

        // static_cast<int>: (indice % 11) es uint64_t y restarle 5 daba un número gigante
        double vz = 0.015 * (static_cast<int>(indice % 11) - 5);

        particulas.push_back({masa, vx, vy, vz});
    }

    return particulas;
}

void marcarFallo(Motor* m, const std::string& mensaje) {

    guardarError(mensaje);

    m->fallo.store(true);

    m->colaMalla->abort();

    m->colaFisica->abort();
}


void consumirMallas(Motor* m) {

    try {

        while (true) {

            auto paquete = m->colaMalla->pop();

            if (!paquete.has_value()) {
                break;
            }

            m->malla.procesar(
                paquete->puntos,
                m->hilosCUDA
            );

            m->paquetesProcesados.fetch_add(1);
        }

    }
    catch (const std::exception& e) {

        marcarFallo(
            m,
            std::string("Error CUDA: ") + e.what()
        );

    }
    catch (...) {

        marcarFallo(m, "Error desconocido en CUDA");

    }
}

void consumirFisica(Motor* m) {

    try {

        while (true) {

            auto paquete = m->colaFisica->pop();

            if (!paquete.has_value()) {
                break;
            }

            m->fisica.procesar(
                paquete->particulas,
                m->hilosOpenMP
            );

            m->paquetesProcesados.fetch_add(1);
        }

    }
    catch (const std::exception& e) {

        marcarFallo(
            m,
            std::string("Error OpenMP: ") + e.what()
        );

    }
    catch (...) {

        marcarFallo(m, "Error desconocido en OpenMP");

    }
}

void producirPaquetes(
    Motor* m,
    std::uint64_t totalMallas,
    std::uint64_t totalFisica
) {

    try {

        while (!m->fallo.load()) {

            bool produjo = false;

            std::uint64_t idMalla =
                m->siguienteMalla.fetch_add(1);

            if (idMalla < totalMallas) {

                PaqueteMalla paquete;

                paquete.puntos = crearPuntos(idMalla);

                if (!m->colaMalla->push(std::move(paquete))) {
                    break;
                }

                produjo = true;
            }

            std::uint64_t idFisica =
                m->siguienteFisica.fetch_add(1);

            if (idFisica < totalFisica) {

                PaqueteFisica paquete;

                paquete.particulas = crearParticulas(idFisica);

                if (!m->colaFisica->push(std::move(paquete))) {
                    break;
                }

                produjo = true;
            }

            if (!produjo) {
                break;
            }

            if (m->tiempoDespacho > 0) {

                std::this_thread::sleep_for(
                    std::chrono::milliseconds(m->tiempoDespacho)
                );
            }
        }

    }
    catch (const std::exception& e) {

        marcarFallo(
            m,
            std::string("Error en productor Gamma: ") + e.what()
        );

    }
    catch (...) {

        marcarFallo(m, "Error desconocido en productor Gamma");

    }
}

void guardarMetricas(const Motor& m) {

    std::lock_guard<std::mutex> lock(mutexMetricas);

    metricas.paquetes = m.paquetesProcesados.load();

    metricas.norma_malla =
        m.malla.obtenerNormaAcumulada();

    metricas.energia_cinetica =
        m.fisica.obtenerEnergiaAcumulada();
}

}

extern "C" int pipeline_init(size_t capacidad) {

    std::lock_guard<std::mutex> lock(mutexAPI);

    if (capacidad == 0) {

        guardarError("Capacidad invalida");

        return PIPELINE_ERR_PARAM;
    }

    if (motor != nullptr) {

        guardarError("El motor ya esta inicializado");

        return PIPELINE_ERR_STATE;
    }

    try {

        auto nuevo = std::make_unique<Motor>();

        nuevo->colaMalla =
            std::make_unique<BoundedBuffer<PaqueteMalla>>(capacidad);

        nuevo->colaFisica =
            std::make_unique<BoundedBuffer<PaqueteFisica>>(capacidad);

        motor = std::move(nuevo);

        {
            std::lock_guard<std::mutex> metricLock(mutexMetricas);

            metricas = {};
        }

        guardarError("");

        return PIPELINE_OK;
    }
    catch (const std::exception& e) {

        guardarError(e.what());

        return PIPELINE_ERR_RUNTIME;
    }
}

extern "C" int pipeline_set_dispatch_time(int milisegundos) {

    std::lock_guard<std::mutex> lock(mutexAPI);

    if (motor == nullptr || motor->iniciado) {

        guardarError("Motor no disponible");

        return PIPELINE_ERR_STATE;
    }

    if (milisegundos < 0) {

        guardarError("Tiempo de despacho invalido");

        return PIPELINE_ERR_PARAM;
    }

    motor->tiempoDespacho = milisegundos;

    guardarError("");

    return PIPELINE_OK;
}

extern "C" int pipeline_start(
    int alfaThreads,
    int alfaPacketsPerChunk,
    int betaThreads,
    int betaPacketsPerChunk,
    int gammaThreads
) {

    std::lock_guard<std::mutex> lock(mutexAPI);

    if (motor == nullptr || motor->iniciado) {

        guardarError("Motor no inicializado");

        return PIPELINE_ERR_STATE;
    }

    if (alfaThreads < 0 ||
        alfaThreads > 1024 ||
        alfaPacketsPerChunk < 0 ||
        betaThreads < 0 ||
        betaPacketsPerChunk < 0 ||
        gammaThreads <= 0) {

        guardarError("Parametros invalidos");

        return PIPELINE_ERR_PARAM;
    }

    if ((alfaThreads == 0 && alfaPacketsPerChunk > 0) ||
        (betaThreads == 0 && betaPacketsPerChunk > 0)) {

        guardarError("No hay hilos para procesar los paquetes");

        return PIPELINE_ERR_PARAM;
    }

    std::uint64_t totalMallas =
        static_cast<std::uint64_t>(alfaThreads) *
        static_cast<std::uint64_t>(alfaPacketsPerChunk);

    std::uint64_t totalFisica =
        static_cast<std::uint64_t>(betaThreads) *
        static_cast<std::uint64_t>(betaPacketsPerChunk);

    if (totalMallas + totalFisica >
        static_cast<std::uint64_t>(std::numeric_limits<int>::max())) {

        guardarError("Demasiados paquetes");

        return PIPELINE_ERR_PARAM;
    }

    Motor* m = motor.get();

    m->hilosCUDA = alfaThreads;

    m->hilosOpenMP = betaThreads;

    m->iniciado = true;

    guardarError("");

    try {

        if (totalMallas > 0) {

            m->consumidorCUDA = std::jthread([m]() {
                consumirMallas(m);
            });
        }

        if (totalFisica > 0) {

            m->consumidorOpenMP = std::jthread([m]() {
                consumirFisica(m);
            });
        }

        for (int i = 0; i < gammaThreads; i++) {

            m->productores.emplace_back(
                [m, totalMallas, totalFisica]() {

                    producirPaquetes(
                        m,
                        totalMallas,
                        totalFisica
                    );

                }
            );
        }

        return PIPELINE_OK;

    }
    catch (const std::exception& e) {

        marcarFallo(m, e.what());

        return PIPELINE_ERR_RUNTIME;
    }
    catch (...) {

        marcarFallo(m, "Error al iniciar los hilos");

        return PIPELINE_ERR_RUNTIME;
    }
}

extern "C" int pipeline_wait_and_destroy(void) {

    std::lock_guard<std::mutex> lock(mutexAPI);

    if (motor == nullptr) {

        guardarError("No existe un motor");

        return PIPELINE_ERR_STATE;
    }

    Motor* m = motor.get();

    if (!m->iniciado) {

        motor.reset();

        guardarError("El motor no fue iniciado");

        return PIPELINE_ERR_STATE;
    }

    for (auto& hilo : m->productores) {

        if (hilo.joinable()) {
            hilo.join();
        }
    }

    if (m->fallo.load()) {

        m->colaMalla->abort();

        m->colaFisica->abort();

    } else {

        m->colaMalla->close();

        m->colaFisica->close();
    }

    if (m->consumidorCUDA.joinable()) {
        m->consumidorCUDA.join();
    }

    if (m->consumidorOpenMP.joinable()) {
        m->consumidorOpenMP.join();
    }

    guardarMetricas(*m);

    int procesados = m->paquetesProcesados.load();

    bool huboFallo = m->fallo.load();

    motor.reset();

    if (huboFallo) {

        return PIPELINE_ERR_RUNTIME;
    }

    guardarError("");

    return procesados;
}

extern "C" int pipeline_get_metrics(
    pipeline_metrics_t* salida
) {

    if (salida == nullptr) {

        guardarError("Puntero de metricas invalido");

        return PIPELINE_ERR_PARAM;
    }

    std::lock_guard<std::mutex> lock(mutexMetricas);

    *salida = metricas;

    return PIPELINE_OK;
}

extern "C" const char* pipeline_last_error(void) {

    thread_local std::string copia;

    std::lock_guard<std::mutex> lock(mutexError);

    copia = ultimoError;

    return copia.c_str();
}
