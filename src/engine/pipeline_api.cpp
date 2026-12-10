#include "pipeline_api.h"

#include "engine/BoundedBuffer.hpp"
#include "engine/MotorMallaCUDA.hpp"
#include "engine/SolverFisicaOMP.hpp"

#include <omp.h>

#include <atomic>
#include <thread>
#include <vector>
#include <memory>
#include <mutex>
#include <chrono>
#include <string>
#include <exception>

using namespace pipeline::engine;

struct Paquete {

    int id;

    bool esMalla;

};

struct Motor {

    std::unique_ptr<BoundedBuffer<Paquete>> cola;

    MotorMallaCUDA malla;

    SolverFisicaOMP fisica;

    std::vector<std::jthread> productores;

    std::jthread consumidor;

    std::atomic<int> siguiente{0};

    std::atomic<int> procesados{0};

    std::atomic<bool> fallo{false};

    int tiempoDespacho = 0;

    int betaThreads = 1;

    bool iniciado = false;

};

static std::unique_ptr<Motor> motor;

static pipeline_metrics_t metricas{};

static std::string ultimoError;

static std::mutex mutexAPI;

static std::mutex mutexError;

static std::mutex mutexMetricas;

static void guardarError(const std::string& error) {

    std::lock_guard<std::mutex> lock(mutexError);

    ultimoError = error;
}

static std::vector<Punto3D> crearPuntos(int id) {

    float valor = static_cast<float>(id + 1);

    return {
        {valor, 0.0f, 0.0f},
        {0.0f, valor, 0.0f},
        {0.0f, 0.0f, valor}
    };
}

static std::vector<Particula> crearParticulas(int id) {

    double velocidad = static_cast<double>(id + 1);

    return {
        {1.0, velocidad, 0.5, 0.25}
    };
}

extern "C"
int pipeline_init(size_t capacidad) {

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

        motor = std::make_unique<Motor>();

        motor->cola =
            std::make_unique<BoundedBuffer<Paquete>>(capacidad);

        {
            std::lock_guard<std::mutex> m(mutexMetricas);
            metricas = {};
        }

        guardarError("");

        return PIPELINE_OK;

    } catch (const std::exception& e) {

        motor.reset();

        guardarError(e.what());

        return PIPELINE_ERR_RUNTIME;
    }
}

extern "C"
int pipeline_set_dispatch_time(int milisegundos) {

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

    return PIPELINE_OK;
}

extern "C"
int pipeline_start(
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
        betaThreads < 0 ||
        gammaThreads <= 0 ||
        alfaPacketsPerChunk < 0 ||
        betaPacketsPerChunk < 0) {

        guardarError("Parametros invalidos");

        return PIPELINE_ERR_PARAM;
    }

    long long totalAlfa =
        static_cast<long long>(alfaThreads) * alfaPacketsPerChunk;

    long long totalBeta =
        static_cast<long long>(betaThreads) * betaPacketsPerChunk;

    long long total = totalAlfa + totalBeta;

    if (total > 2147483647LL) {
        guardarError("Demasiados paquetes");
        return PIPELINE_ERR_PARAM;
    }

    Motor* m = motor.get();

    m->betaThreads = betaThreads > 0 ? betaThreads : 1;

    m->iniciado = true;

    try {
        m->consumidor = std::jthread([m]() {

            try {

                omp_set_num_threads(m->betaThreads);

                while (true) {

                    auto paquete = m->cola->pop();

                    if (!paquete.has_value()) {
                        break;
                    }

                    if (paquete->esMalla) {

                        auto puntos = crearPuntos(paquete->id);

                        m->malla.procesar(puntos);

                    } else {

                        auto particulas =
                            crearParticulas(paquete->id);

                        m->fisica.procesar(particulas);
                    }

                    m->procesados++;
                }

            } catch (const std::exception& e) {

                guardarError(e.what());

                m->fallo = true;

                m->cola->abort();
            }
        });
        for (int i = 0; i < gammaThreads; i++) {

            m->productores.emplace_back([m, total, totalAlfa]() {

                try {

                    while (true) {

                        int id = m->siguiente.fetch_add(1);

                        if (id >= total) {
                            break;
                        }

                        Paquete paquete;

                        paquete.id = id;

                        paquete.esMalla = id < totalAlfa;

                        if (!m->cola->push(paquete)) {
                            break;
                        }

                        if (m->tiempoDespacho > 0) {

                            std::this_thread::sleep_for(
                                std::chrono::milliseconds(
                                    m->tiempoDespacho
                                )
                            );
                        }
                    }

                } catch (const std::exception& e) {

                    guardarError(e.what());

                    m->fallo = true;

                    m->cola->abort();
                }
            });
        }

        return PIPELINE_OK;

    } catch (const std::exception& e) {

        guardarError(e.what());

        m->fallo = true;

        m->cola->abort();

        for (auto& hilo : m->productores) {
            if (hilo.joinable()) {
                hilo.join();
            }
        }

        if (m->consumidor.joinable()) {
            m->consumidor.join();
        }

        return PIPELINE_ERR_RUNTIME;
    }
}

extern "C"
int pipeline_wait_and_destroy() {

    std::lock_guard<std::mutex> lock(mutexAPI);

    if (motor == nullptr) {
        guardarError("Motor no inicializado");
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

    if (m->fallo) {
        m->cola->abort();
    } else {
        m->cola->close();
    }

    if (m->consumidor.joinable()) {
        m->consumidor.join();
    }

    {
        std::lock_guard<std::mutex> lockMetricas(mutexMetricas);

        metricas.paquetes = m->procesados.load();

        metricas.norma_malla =
            m->malla.obtenerNormaAcumulada();

        metricas.energia_cinetica =
            m->fisica.obtenerEnergiaAcumulada();
    }

    int resultado = m->procesados.load();

    bool fallo = m->fallo.load();

    motor.reset();

    if (fallo) {
        return PIPELINE_ERR_RUNTIME;
    }

    return resultado;
}

extern "C"
int pipeline_get_metrics(pipeline_metrics_t* salida) {

    if (salida == nullptr) {
        guardarError("Puntero de metricas invalido");
        return PIPELINE_ERR_PARAM;
    }

    std::lock_guard<std::mutex> lock(mutexMetricas);

    *salida = metricas;

    return PIPELINE_OK;
}

extern "C"
const char* pipeline_last_error() {

    return ultimoError.c_str();
}