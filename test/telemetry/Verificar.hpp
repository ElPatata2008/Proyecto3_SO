// * Cuenta fallas; al final el main devuelve 0 o 1
#pragma once

#include <cstdio>

inline int g_fallas = 0;

#define VERIFICAR(cond)                                                              \
    do {                                                                             \
        if (!(cond)) {                                                               \
            std::fprintf(stderr, "  FALLA %s:%d  %s\n", __FILE__, __LINE__, #cond);  \
            ++g_fallas;                                                              \
        }                                                                            \
    } while (0)
