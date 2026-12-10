
AC_PREREQ([2.69])

AC_INIT([Proyecto3_Equipo1], [1.0], 
[rorojas24@alumnos.utalca.cl], [Proyecto3_Equipo1])

AM_INIT_AUTOMAKE([subdir-objects -Wall -Werror])

AC_CONFIG_SRCDIR([src/mpi/MpiEnvironment.cpp])
AC_CONFIG_HEADERS([config.h])

# Compilador MPI para C++
AC_PROG_CXX([mpicxx mpic++])

AC_PROG_RANLIB
AM_PROG_AR

# Compilador CUDA
AC_ARG_VAR([NVCC], [Compilador CUDA])

AC_ARG_ENABLE(
    [cuda],
    [AS_HELP_STRING([--disable-cuda], [No usar CUDA aunque exista nvcc (motor en CPU)])]
)

AS_IF(
    [test "x$enable_cuda" = xno],
    [NVCC=no],
    [AC_PATH_PROG([NVCC], [nvcc], [no])]
)

# La condición debe ir en la misma línea que AM_CONDITIONAL: si queda en
# una línea aparte, ./configure sale con "syntax error near unexpected token ;".
AM_CONDITIONAL([HAVE_CUDA_COMPILER], [test "x$NVCC" != xno])

AS_IF(
    [test "x$NVCC" = xno],
    [AC_MSG_WARN([No se encontro nvcc: el motor de mallas usara el respaldo en CPU (src/engine/MotorMallaCPU.cpp)])]
)

# Comprobar MPI
AC_LANG([C++])

AC_CHECK_HEADER(
    [mpi.h],
    [],
    [AC_MSG_ERROR([No se encontro mpi.h])]
)

AC_PATH_PROG([MPIRUN], [mpirun], [no])

AS_IF(
    [test "x$MPIRUN" = xno],
    [AC_MSG_ERROR([No se encontro mpirun])]
)

# ThreadSanitizer
AC_ARG_ENABLE(
    [tsan],
    [AS_HELP_STRING([--enable-tsan], [Activar ThreadSanitizer])]
)

AM_CONDITIONAL([TSAN], [test "x$enable_tsan" = xyes])

AC_CONFIG_FILES([Makefile])

AC_OUTPUT
