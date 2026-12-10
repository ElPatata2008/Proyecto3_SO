#include "engine/MotorMallaCUDA.hpp"

#include <cuda_runtime.h>
#include <iostream>
#include <cmath>
#include <stdexcept>
#include <string>

namespace pipeline::engine {

__global__ void calcularNorma(
    const Punto3D* puntos,
    double* resultados,
    int cantidad
) {

    int i = blockIdx.x * blockDim.x + threadIdx.x;

    if (i < cantidad) {

        double x = puntos[i].x;
        double y = puntos[i].y;
        double z = puntos[i].z;

        resultados[i] = x*x + y*y + z*z;
    }
}

void comprobarCUDA(cudaError_t error) {

    if (error != cudaSuccess) {

        throw std::runtime_error(
            cudaGetErrorString(error)
        );
    }
}

double MotorMallaCUDA::procesar(
    const std::vector<Punto3D>& puntos
) {

    if (puntos.empty()) {
        return 0.0;
    }

    int cantidad = static_cast<int>(puntos.size());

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
        int hilos = 256;

        int bloques = (cantidad + hilos - 1) / hilos;

        calcularNorma<<<bloques, hilos>>>(
            puntosGPU,
            resultadosGPU,
            cantidad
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
        {
            std::lock_guard<std::mutex> lock(mutex);

            normaAcumulada += norma;
        }
        cudaFree(puntosGPU);
        cudaFree(resultadosGPU);

        return norma;

    } catch (...) {
        if (puntosGPU != nullptr) {
            cudaFree(puntosGPU);
        }
        if (resultadosGPU != nullptr) {
            cudaFree(resultadosGPU);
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