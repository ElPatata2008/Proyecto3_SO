ACLOCAL_AMFLAGS =

AM_CPPFLAGS = -I$(top_srcdir)/include -DOMPI_SKIP_MPICXX -DMPICH_SKIP_MPICXX
AM_CXXFLAGS = -std=c++20 -Wall -Wextra -pthread
AM_LDFLAGS = -pthread

if TSAN
AM_CXXFLAGS += -fsanitize=thread -g -O1
AM_LDFLAGS += -fsanitize=thread
endif

# Modulo Alumno 1: transporte MPI
noinst_LIBRARIES = libmpitransport.a
libmpitransport_a_SOURCES = \
	src/mpi/MpiEnvironment.cpp \
	src/mpi/MpiCommunicator.cpp \
	src/mpi/PacketSerializer.cpp \
	include/mpi/MpiEnvironment.hpp \
	include/mpi/MpiCommunicator.hpp \
	include/mpi/PacketSerializer.hpp \
	include/mpi/MpiError.hpp \
	include/mpi/MpiTags.hpp \
	include/mpi/Packets.hpp

# Pruebas (make check)
check_PROGRAMS = test/test_mpi_transport
test_test_mpi_transport_SOURCES = test/test_mpi_transport.cpp
test_test_mpi_transport_LDADD = libmpitransport.a

TESTS = test/run_tests.sh
AM_TESTS_ENVIRONMENT = MPIRUN='$(MPIRUN)'; SRCDIR='$(srcdir)'; export MPIRUN SRCDIR;

# Archivos extra que deben ir dentro del tar.gz
EXTRA_DIST = README.md INSTALL.md hostfile test/run_tests.sh test/tsan.supp
