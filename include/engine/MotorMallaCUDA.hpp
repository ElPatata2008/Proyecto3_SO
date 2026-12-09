
#pragma once

#include <mutex>
#include <vector>

namespace pipeline::engine {

struct Punto3D {
    float x;
    float y;
    float z;
};

class MotorMallaCUDA {

private:

    double normaAcumulada = 0.0;

    mutable std::mutex mutex;  // mutable: se bloquea en obtenerNormaAcumulada() const

public:

    double procesar(
        const std::vector<Punto3D>& puntos,
        int hilosPorBloque = 256
    );

    double obtenerNormaAcumulada() const;
    void reiniciar();

};

}
