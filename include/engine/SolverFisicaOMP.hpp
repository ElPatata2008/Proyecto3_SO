
#pragma once

#include <vector>
#include <mutex>

namespace pipeline::engine {

struct Particula {

    double masa;

    double vx;
    double vy;
    double vz;

};

class SolverFisicaOMP {

private:

    double energiaAcumulada = 0.0;

    mutable std::mutex mutex;

public:

    double procesar(
        const std::vector<Particula>& particulas,
        int numHilos
    );

    double obtenerEnergiaAcumulada() const;

    void reiniciar();

};

}
