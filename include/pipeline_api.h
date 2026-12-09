
#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    PIPELINE_OK = 0,
    PIPELINE_ERR_PARAM = -2,
    PIPELINE_ERR_STATE = -3,
    PIPELINE_ERR_RUNTIME = -4
};

typedef struct {

    int paquetes;

    double norma_malla;

    double energia_cinetica;

} pipeline_metrics_t;

int pipeline_init(size_t capacidad);

int pipeline_set_dispatch_time(int milisegundos);

int pipeline_start(
    int alfaThreads,
    int alfaPacketsPerChunk,
    int betaThreads,
    int betaPacketsPerChunk,
    int gammaThreads
);

int pipeline_wait_and_destroy(void);

int pipeline_get_metrics(pipeline_metrics_t* salida);

const char* pipeline_last_error(void);


#ifdef __cplusplus
}
#endif
