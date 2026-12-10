#include "engine/SolverFisicaOMP.hpp"

#include <omp.h>
#include <mutex>

namespace pipeline::engine {

double SolverFisicaOMP::procesar(
    const std::vector<Particula>& particulas
) {

    double energia = 0.0;

    #pragma omp parallel for reduction(+:energia)
    for (long long i = 0; i < particulas.size(); i++) {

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