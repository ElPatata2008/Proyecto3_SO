AC_PREREQ([2.69])
AC_INIT([Proyecto3_Equipo1], [1.0], [rorojas24@alumnos.utalca.cl], [Proyecto3_Equipo1])
AM_INIT_AUTOMAKE([subdir-objects -Wall -Werror])
AC_CONFIG_SRCDIR([src/mpi/MpiEnvironment.cpp])
AC_CONFIG_HEADERS([config.h])

# Busca los compiladores (se usa el wrapper de MPI)
AC_PROG_CXX([mpicxx mpic++])
AC_PROG_RANLIB
AM_PROG_AR

# Comprueba que MPI este disponible
AC_LANG([C++])
AC_CHECK_HEADER([mpi.h], [], [AC_MSG_ERROR([no se encontro mpi.h: instale libopenmpi-dev])])
AC_PATH_PROG([MPIRUN], [mpirun], [no])
AS_IF([test "x$MPIRUN" = xno], [AC_MSG_ERROR([no se encontro mpirun: instale openmpi-bin])])

# ThreadSanitizer opcional: ./configure --enable-tsan
AC_ARG_ENABLE([tsan], [AS_HELP_STRING([--enable-tsan], [compila con -fsanitize=thread])])
AM_CONDITIONAL([TSAN], [test "x$enable_tsan" = xyes])

AC_CONFIG_FILES([Makefile])
AC_OUTPUT
