
#include "engine/MotorMallaCUDA.hpp"

#include <cuda_runtime.h>

#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace pipeline::engine {

void comprobarCUDA(cudaError_t error) {

    if (error != cudaSuccess) {

        throw std::runtime_error(
            cudaGetErrorString(error)
        );
    }
}

__global__ void calcularNorma(
    const Punto3D* puntos,
    int cantidad,
    double* resultados
) {

    int i = blockIdx.x * blockDim.x + threadIdx.x;

    if (i < cantidad) {

        double x = puntos[i].x;
        double y = puntos[i].y;
        double z = puntos[i].z;

        resultados[i] = x*x + y*y + z*z;
    }
}

double MotorMallaCUDA::procesar(
    const std::vector<Punto3D>& puntos,
    int hilosPorBloque
) {

    if (hilosPorBloque < 1 || hilosPorBloque > 1024) {
        throw std::invalid_argument(
            "Cantidad de hilos CUDA invalida"
        );
    }

    if (puntos.empty()) {
        return 0.0;
    }

    if (puntos.size() >
        static_cast<std::size_t>(std::numeric_limits<int>::max())) {

        throw std::length_error("Demasiados puntos");
    }

    int cantidad = static_cast<int>(puntos.size());

    int bloques = (cantidad + hilosPorBloque - 1)
                  / hilosPorBloque;

    Punto3D* puntosGPU = nullptr;

    double* resultadosGPU = nullptr;

    try {
        comprobarCUDA(cudaMalloc(
            reinterpret_cast<void**>(&puntosGPU),
            cantidad * sizeof(Punto3D)
        ));

        comprobarCUDA(cudaMalloc(
            reinterpret_cast<void**>(&resultadosGPU),
            cantidad * sizeof(double)
        ));

        comprobarCUDA(cudaMemcpy(
            puntosGPU,
            puntos.data(),
            cantidad * sizeof(Punto3D),
            cudaMemcpyHostToDevice
        ));

        calcularNorma<<<bloques, hilosPorBloque>>>(
            puntosGPU,
            cantidad,
            resultadosGPU
        );

        comprobarCUDA(cudaGetLastError());

        comprobarCUDA(cudaDeviceSynchronize());

        std::vector<double> resultados(cantidad);

        comprobarCUDA(cudaMemcpy(
            resultados.data(),
            resultadosGPU,
            cantidad * sizeof(double),
            cudaMemcpyDeviceToHost
        ));

        double suma = 0.0;

        for (double valor : resultados) {
            suma += valor;
        }

        double norma = std::sqrt(suma);

        // Liberar memoria GPU
        comprobarCUDA(cudaFree(resultadosGPU));
        resultadosGPU = nullptr;

        comprobarCUDA(cudaFree(puntosGPU));
        puntosGPU = nullptr;

        {
            std::lock_guard<std::mutex> lock(mutex);

            normaAcumulada += norma;
        }

        return norma;

    }
    catch (...) {

        if (resultadosGPU != nullptr) {
            cudaFree(resultadosGPU);
        }

        if (puntosGPU != nullptr) {
            cudaFree(puntosGPU);
        }

        throw;
    }
}

double MotorMallaCUDA::obtenerNormaAcumulada() const {

    std::lock_guard<std::mutex> lock(mutex);

    return normaAcumulada;
}

void MotorMallaCUDA::reiniciar() {

    std::lock_guard<std::mutex> lock(mutex);

    normaAcumulada = 0.0;
}

}
