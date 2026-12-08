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

# Modulo Bastian (Alumno 3): nodo trabajador
# EngineAdapter.cpp entra aqui cuando el motor de Benja este en el repo
# (necesita pipeline_api.h y la .so); mientras: test/worker/probar_con_motor.sh
noinst_LIBRARIES += libworker.a
libworker_a_SOURCES = \
	src/worker/RenderWorkerNode.cpp \
	src/worker/CanalMpi.cpp \
	include/worker/RenderWorkerNode.hpp \
	include/worker/CanalTrabajador.hpp \
	include/worker/CanalMpi.hpp \
	include/worker/ProcesadorChunks.hpp \
	include/worker/EngineAdapter.hpp

# Pruebas (make check)
check_PROGRAMS = test/test_mpi_transport
test_test_mpi_transport_SOURCES = test/test_mpi_transport.cpp
test_test_mpi_transport_LDADD = libmpitransport.a

check_PROGRAMS += test/worker/test_worker_falso test/worker/test_worker_mpi
test_worker_test_worker_falso_SOURCES = test/worker/test_worker_falso.cpp test/worker/Verificar.hpp
test_worker_test_worker_falso_LDADD = libworker.a
test_worker_test_worker_mpi_SOURCES = test/worker/test_worker_mpi.cpp
test_worker_test_worker_mpi_LDADD = libworker.a libmpitransport.a

TESTS = test/run_tests.sh test/worker/run_worker_tests.sh
AM_TESTS_ENVIRONMENT = MPIRUN='$(MPIRUN)'; SRCDIR='$(srcdir)'; export MPIRUN SRCDIR;

# Archivos extra que deben ir dentro del tar.gz
EXTRA_DIST = README.md INSTALL.md hostfile test/run_tests.sh test/tsan.supp \
	test/worker/run_worker_tests.sh test/worker/probar_con_motor.sh \
	src/worker/EngineAdapter.cpp test/worker/test_engine_adapter.cpp
