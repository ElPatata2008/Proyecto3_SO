
#include "engine/SolverFisicaOMP.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace pipeline::engine;

int main() {

    SolverFisicaOMP solver;

    std::vector<Particula> particulas = {
        {2.0, 3.0, 4.0, 0.0},
        {1.0, 0.0, 0.0, 2.0}
    };

    // Primera ejecucion
    double primera = solver.procesar(particulas, 2);

    assert(std::abs(primera - 27.0) < 1e-9);

    // Segunda ejecucion
    double segunda = solver.procesar(particulas, 1);

    assert(std::abs(segunda - 27.0) < 1e-9);

    // Comprobar acumulacion
    assert(std::abs(
        solver.obtenerEnergiaAcumulada() - 54.0
    ) < 1e-9);

    // Reiniciar metricas
    solver.reiniciar();

    assert(solver.obtenerEnergiaAcumulada() == 0.0);

    // Comprobar rechazo de datos invalidos
    bool error = false;

    try {

        solver.procesar(
            {Particula{-1.0, 1.0, 1.0, 1.0}},
            2
        );

    } catch (const std::invalid_argument&) {

        error = true;
    }

    assert(error);

    std::cout << "Todas las pruebas de SolverFisicaOMP pasaron.\n";

    return 0;
}
