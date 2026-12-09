
#include "pipeline_api.h"

#include <cassert>
#include <cmath>
#include <cstdlib>
#include <iostream>

int main() {

    // Inicializar motor
    assert(pipeline_init(4) == PIPELINE_OK);

    assert(pipeline_set_dispatch_time(0) == PIPELINE_OK);

    // Configurar procesamiento
    const char* tsan = std::getenv("TSAN");

    bool usarTSAN =
        tsan != nullptr &&
        tsan[0] != '\0' &&
        tsan[0] != '0';

    int hilosBeta = usarTSAN ? 1 : 2;

    int paquetesBeta = usarTSAN ? 6 : 3;

    // Iniciar motor
    assert(pipeline_start(
        1, 2,
        hilosBeta, paquetesBeta,
        2
    ) == PIPELINE_OK);

    // Esperar procesamiento
    int procesados = pipeline_wait_and_destroy();

    assert(procesados == 8);

    // Obtener metricas
    pipeline_metrics_t metricas{};

    assert(pipeline_get_metrics(&metricas) == PIPELINE_OK);

    assert(metricas.paquetes == 8);

    assert(std::isfinite(metricas.norma_malla));
    assert(std::isfinite(metricas.energia_cinetica));

    assert(metricas.norma_malla > 0.0);
    assert(metricas.energia_cinetica > 0.0);

    std::cout << "Paquetes: "
              << metricas.paquetes << '\n';

    std::cout << "Norma geometrica: "
              << metricas.norma_malla << '\n';

    std::cout << "Energia cinetica: "
              << metricas.energia_cinetica << '\n';

    // Comprobar ejecucion vacia
    assert(pipeline_init(2) == PIPELINE_OK);

    assert(pipeline_set_dispatch_time(0) == PIPELINE_OK);

    assert(pipeline_start(0, 0, 0, 0, 1) == PIPELINE_OK);

    assert(pipeline_wait_and_destroy() == 0);

    assert(pipeline_get_metrics(&metricas) == PIPELINE_OK);

    assert(metricas.paquetes == 0);

    assert(metricas.norma_malla == 0.0);

    assert(metricas.energia_cinetica == 0.0);

    // Comprobar parametro invalido
    assert(
        pipeline_get_metrics(nullptr) == PIPELINE_ERR_PARAM
    );

    std::cout << "Pruebas de pipeline_api completadas.\n";

    return 0;
}
