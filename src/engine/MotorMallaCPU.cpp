// =============================================================================
// MotorMallaCPU.cpp  —  Respaldo de MotorMallaCUDA para equipos sin GPU
// -----------------------------------------------------------------------------
// Implementa la MISMA clase (MotorMallaCUDA) y el MISMO cálculo que
// MotorMallaCUDA.cu (raíz de la suma de x²+y²+z² de cada punto), pero en la
// CPU. Solo se compila cuando configure no encuentra nvcc; si hay CUDA, se usa
// MotorMallaCUDA.cu y este archivo se ignora.
//
// Sirve para que libpipeline_engine.so (y por lo tanto render_cluster) se
// pueda construir y probar en todos los nodos, tengan o no tarjeta NVIDIA.
// =============================================================================
#include "engine/MotorMallaCUDA.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>

namespace pipeline::engine {

double MotorMallaCUDA::procesar(const std::vector<Punto3D>& puntos, int hilosPorBloque) {
    // Mismas validaciones que la versión CUDA, para que se comporte igual.
    if (hilosPorBloque < 1 || hilosPorBloque > 1024) {
        throw std::invalid_argument("Cantidad de hilos CUDA invalida");
    }
    if (puntos.empty()) {
        return 0.0;
    }
    if (puntos.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        throw std::length_error("Demasiados puntos");
    }

    double suma = 0.0;
    for (const Punto3D& p : puntos) {
        const double x = p.x, y = p.y, z = p.z;
        suma += x * x + y * y + z * z;
    }
    const double norma = std::sqrt(suma);

    {
        std::lock_guard<std::mutex> lock(mutex);
        normaAcumulada += norma;
    }
    return norma;
}

double MotorMallaCUDA::obtenerNormaAcumulada() const {
    std::lock_guard<std::mutex> lock(mutex);
    return normaAcumulada;
}

void MotorMallaCUDA::reiniciar() {
    std::lock_guard<std::mutex> lock(mutex);
    normaAcumulada = 0.0;
}

} // namespace pipeline::engine
