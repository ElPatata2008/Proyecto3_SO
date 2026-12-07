// =============================================================================
// MpiError.hpp  —  Módulo Alumno 1: Transporte y Serialización MPI
// -----------------------------------------------------------------------------
// Excepción que se lanza cuando una llamada MPI devuelve un código de error.
// Para que MPI devuelva códigos en vez de abortar, MpiEnvironment configura
// MPI_ERRORS_RETURN sobre MPI_COMM_WORLD.
// =============================================================================
#pragma once

#include <mpi.h>
#include <stdexcept>
#include <string>

namespace cluster::mpi {

class MpiError : public std::runtime_error {
public:
    MpiError(const std::string& where, int code)
        : std::runtime_error(where + ": " + describe(code)), code_(code) {}

    int code() const noexcept { return code_; }

private:
    static std::string describe(int code) {
        char text[MPI_MAX_ERROR_STRING];
        int len = 0;
        if (MPI_Error_string(code, text, &len) != MPI_SUCCESS) {
            return "error MPI desconocido (" + std::to_string(code) + ")";
        }
        return std::string(text, static_cast<std::size_t>(len));
    }

    int code_;
};

// Verifica el código de retorno de una llamada MPI y lanza MpiError si falló.
// Uso: checkMpi(MPI_Send(...), "MPI_Send");
inline void checkMpi(int code, const char* where) {
    if (code != MPI_SUCCESS) {
        throw MpiError(where, code);
    }
}

} // namespace cluster::mpi
