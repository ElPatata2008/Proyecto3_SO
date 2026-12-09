
#include "engine/SolverFisicaOMP.hpp"

#include <omp.h>
#include <cmath>
#include <stdexcept>
#include <mutex>

namespace pipeline::engine {

double SolverFisicaOMP::procesar(
    const std::vector<Particula>& particulas,
    int numHilos
) {

    if (numHilos <= 0) {
        throw std::invalid_argument(
            "Cantidad de hilos OpenMP invalida"
        );
    }
    for (const Particula& p : particulas) {

        if (!std::isfinite(p.masa) ||
            !std::isfinite(p.vx) ||
            !std::isfinite(p.vy) ||
            !std::isfinite(p.vz) ||
            p.masa <= 0.0) {

            throw std::invalid_argument(
                "Datos de particula invalidos"
            );
        }
    }

    double energia = 0.0;

    #pragma omp parallel for num_threads(numHilos) reduction(+:energia)

    for (long long i = 0;
         i < static_cast<long long>(particulas.size());
         i++) {

        const Particula& p = particulas[i];

        energia += 0.5 * p.masa *
            (p.vx * p.vx +
             p.vy * p.vy +
             p.vz * p.vz);
    }

    {
        std::lock_guard<std::mutex> lock(mutex);

        energiaAcumulada += energia;
    }

    return energia;
}


double SolverFisicaOMP::obtenerEnergiaAcumulada() const {

    std::lock_guard<std::mutex> lock(mutex);

    return energiaAcumulada;
}

void SolverFisicaOMP::reiniciar() {

    std::lock_guard<std::mutex> lock(mutex);

    energiaAcumulada = 0.0;
}

}
