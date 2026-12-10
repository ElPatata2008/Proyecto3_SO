#pragma once

#include <vector>
#include <mutex>

namespace pipeline::engine {

struct Punto3D {
    float x;
    float y;
    float z;
};

class MotorMallaCUDA {

private:

    double normaAcumulada = 0.0;
    mutable std::mutex mutex;

public:

    double procesar(const std::vector<Punto3D>& puntos);
    double obtenerNormaAcumulada() const;
    void reiniciar();

};

}