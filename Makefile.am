
ACLOCAL_AMFLAGS =

AM_CPPFLAGS = -I$(top_srcdir)/include \
              -DOMPI_SKIP_MPICXX \
              -DMPICH_SKIP_MPICXX

AM_CXXFLAGS = -std=c++20 -Wall -Wextra -pthread

AM_LDFLAGS = -pthread

# Los scripts .sh de las pruebas se ejecutan con bash: así no dependen del
# permiso de ejecución (que se pierde al editar o hacer commit desde Windows).
TEST_EXTENSIONS = .sh
SH_LOG_COMPILER = bash

# ThreadSanitizer
if TSAN
AM_CXXFLAGS += -fsanitize=thread -g -O1
AM_LDFLAGS += -fsanitize=thread
endif


# ==========================================
# ALUMNO 1: TRANSPORTE MPI
# ==========================================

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


# ==========================================
# ALUMNO 3: NODO TRABAJADOR
# ==========================================

noinst_LIBRARIES += libworker.a

libworker_a_SOURCES = \
    src/worker/RenderWorkerNode.cpp \
    src/worker/CanalMpi.cpp \
    include/worker/RenderWorkerNode.hpp \
    include/worker/CanalTrabajador.hpp \
    include/worker/CanalMpi.hpp \
    include/worker/ProcesadorChunks.hpp \
    include/worker/EngineAdapter.hpp


# ==========================================
# ALUMNO 2: MAESTRO Y BALANCEO DINAMICO
# ==========================================

noinst_LIBRARIES += libmaster.a

libmaster_a_SOURCES = \
    src/master/ClusterMaster.cpp \
    src/master/DynamicLoadBalancer.cpp \
    include/master/ClusterMaster.hpp \
    include/master/DynamicLoadBalancer.hpp


# ==========================================
# ALUMNO 5: TELEMETRIA Y REDUCCION GLOBAL
# ==========================================

noinst_LIBRARIES += libtelemetry.a

libtelemetry_a_SOURCES = \
    src/telemetry/ClusterBitacora.cpp \
    src/telemetry/TelemetryAggregator.cpp \
    include/telemetry/ClusterBitacora.hpp \
    include/telemetry/TelemetryAggregator.hpp


# ==========================================
# ALUMNO 1: PRUEBAS MPI
# ==========================================

check_PROGRAMS = test/test_mpi_transport

test_test_mpi_transport_SOURCES = \
    test/test_mpi_transport.cpp

test_test_mpi_transport_LDADD = \
    libmpitransport.a


# ==========================================
# ALUMNO 3: PRUEBAS WORKER
# ==========================================

check_PROGRAMS += \
    test/worker/test_worker_falso \
    test/worker/test_worker_mpi

test_worker_test_worker_falso_SOURCES = \
    test/worker/test_worker_falso.cpp \
    test/worker/Verificar.hpp

test_worker_test_worker_falso_LDADD = \
    libworker.a

test_worker_test_worker_mpi_SOURCES = \
    test/worker/test_worker_mpi.cpp

test_worker_test_worker_mpi_LDADD = \
    libworker.a libmpitransport.a


# ==========================================
# ALUMNO 4: MOTOR HETEROGENEO
# ==========================================

NVCC = @NVCC@

if TSAN

ENGINE_TSAN_NVCCFLAGS = \
    -Xcompiler=-fsanitize=thread \
    -Xcompiler=-g \
    -Xcompiler=-O1

ENGINE_TSAN_LINKFLAGS = \
    -Xcompiler=-fsanitize=thread

else

ENGINE_TSAN_NVCCFLAGS =
ENGINE_TSAN_LINKFLAGS =

endif


noinst_DATA = lib/libpipeline_engine.so

ENGINE_DEPS = \
    src/engine/pipeline_api.cpp \
    src/engine/SolverFisicaOMP.cpp \
    src/engine/MotorMallaCUDA.cu \
    src/engine/MotorMallaCPU.cpp \
    include/pipeline_api.h \
    include/engine/BoundedBuffer.hpp \
    include/engine/MotorMallaCUDA.hpp \
    include/engine/SolverFisicaOMP.hpp

# -soname: los programas registran la dependencia como "libpipeline_engine.so"
# y la encuentran en tiempo de ejecución gracias al rpath $ORIGIN/lib.
lib/libpipeline_engine.so: $(ENGINE_DEPS)
	$(MKDIR_P) build/engine lib
	$(CXX) -O2 $(AM_CXXFLAGS) -fPIC -fopenmp \
	    -I$(top_srcdir)/include \
	    -c $(top_srcdir)/src/engine/pipeline_api.cpp \
	    -o build/engine/pipeline_api.o
	$(CXX) -O2 $(AM_CXXFLAGS) -fPIC -fopenmp \
	    -I$(top_srcdir)/include \
	    -c $(top_srcdir)/src/engine/SolverFisicaOMP.cpp \
	    -o build/engine/SolverFisicaOMP.o
if HAVE_CUDA_COMPILER
	$(NVCC) -std=c++20 -O2 \
	    -Xcompiler=-fPIC \
	    $(ENGINE_TSAN_NVCCFLAGS) \
	    -I$(top_srcdir)/include \
	    -c $(top_srcdir)/src/engine/MotorMallaCUDA.cu \
	    -o build/engine/MotorMallaCUDA.o
	$(NVCC) -shared \
	    build/engine/pipeline_api.o \
	    build/engine/SolverFisicaOMP.o \
	    build/engine/MotorMallaCUDA.o \
	    -Xcompiler=-fopenmp \
	    -Xcompiler=-pthread \
	    -Xlinker -soname=libpipeline_engine.so \
        -cudart=shared \
	    -Xlinker -rpath,$(dir $(NVCC))../lib64 \
	    -lgomp \
	    $(ENGINE_TSAN_LINKFLAGS) \
	    -o $@
else
	$(CXX) -O2 $(AM_CXXFLAGS) -fPIC \
	    -I$(top_srcdir)/include \
	    -c $(top_srcdir)/src/engine/MotorMallaCPU.cpp \
	    -o build/engine/MotorMallaCPU.o
	$(CXX) -shared $(AM_CXXFLAGS) -fopenmp \
	    build/engine/pipeline_api.o \
	    build/engine/SolverFisicaOMP.o \
	    build/engine/MotorMallaCPU.o \
	    -Wl,-soname,libpipeline_engine.so \
	    -o $@
endif

# rpath $ORIGIN/lib: render_cluster (en la raíz) encuentra lib/ junto a él;
# $ORIGIN/../../lib: lo mismo para las pruebas en test/<modulo>/.
MOTOR_LINK_OPTS = $(AM_LDFLAGS) -L$(top_builddir)/lib \
                 -Wl,-rpath,'$$ORIGIN/lib' -Wl,-rpath,'$$ORIGIN/../../lib'
ENGINE_LIBS = -lpipeline_engine

# Prueba de la API del motor
check_PROGRAMS += test/engine/test_pipeline_api

test_engine_test_pipeline_api_SOURCES = \
    test/engine/test_pipeline_api.cpp
test_engine_test_pipeline_api_LDADD = $(ENGINE_LIBS)
test_engine_test_pipeline_api_LDFLAGS = $(MOTOR_LINK_OPTS)
EXTRA_test_engine_test_pipeline_api_DEPENDENCIES = lib/libpipeline_engine.so

# Prueba del adaptador (Alumno 3) contra el motor real
check_PROGRAMS += test/worker/test_engine_adapter

test_worker_test_engine_adapter_SOURCES = \
    test/worker/test_engine_adapter.cpp \
    src/worker/EngineAdapter.cpp
test_worker_test_engine_adapter_LDADD = $(ENGINE_LIBS)
test_worker_test_engine_adapter_LDFLAGS = $(MOTOR_LINK_OPTS)
EXTRA_test_worker_test_engine_adapter_DEPENDENCIES = lib/libpipeline_engine.so


# ==========================================
# ALUMNO 5: PRUEBAS TELEMETRIA
# ==========================================

check_PROGRAMS += \
    test/telemetry/test_cluster_bitacora \
    test/telemetry/test_telemetry_mpi

test_telemetry_test_cluster_bitacora_SOURCES = \
    test/telemetry/test_cluster_bitacora.cpp \
    test/telemetry/Verificar.hpp
test_telemetry_test_cluster_bitacora_LDADD = libtelemetry.a

test_telemetry_test_telemetry_mpi_SOURCES = \
    test/telemetry/test_telemetry_mpi.cpp \
    test/telemetry/Verificar.hpp
test_telemetry_test_telemetry_mpi_LDADD = libtelemetry.a libmpitransport.a


# ==========================================
# PROGRAMA PRINCIPAL: render_cluster
# ==========================================
#   mpirun -np 4 --hostfile hostfile ./render_cluster test/escenario_global.work

bin_PROGRAMS = render_cluster

render_cluster_SOURCES = \
    src/main.cpp \
    src/worker/EngineAdapter.cpp

# El orden importa: primero quien usa, después quien es usado.
render_cluster_LDADD = \
    libmaster.a \
    libworker.a \
    libtelemetry.a \
    libmpitransport.a \
    $(ENGINE_LIBS)
render_cluster_LDFLAGS = $(MOTOR_LINK_OPTS)
EXTRA_render_cluster_DEPENDENCIES = lib/libpipeline_engine.so


# ==========================================
# PRUEBAS GENERALES
# ==========================================

TESTS = \
    test/run_tests.sh \
    test/worker/run_worker_tests.sh \
    test/engine/run_bounded_buffer_tests.sh \
    test/engine/run_solver_omp_tests.sh \
    test/engine/test_pipeline_api \
    test/worker/test_engine_adapter \
    test/telemetry/run_telemetry_tests.sh

AM_TESTS_ENVIRONMENT = \
    MPIRUN='$(MPIRUN)'; \
    SRCDIR='$(srcdir)'; \
    export MPIRUN SRCDIR;

if TSAN
AM_TESTS_ENVIRONMENT += \
    TSAN=1; \
    TSAN_OPTIONS='suppressions=$(abs_top_srcdir)/test/tsan.supp'; \
    PMIX_MCA_gds=hash; \
    OMPI_MCA_pml=ob1; \
    OMPI_MCA_btl='^uct'; \
    OMPI_MCA_osc='^ucx'; \
    OMPI_MCA_coll='^ucc'; \
    export TSAN TSAN_OPTIONS PMIX_MCA_gds \
    OMPI_MCA_pml OMPI_MCA_btl OMPI_MCA_osc OMPI_MCA_coll;
endif


# ==========================================
# ARCHIVOS PARA DISTRIBUCION
# ==========================================

EXTRA_DIST = \
    README.md \
    INSTALL.md \
    hostfile \
    test/run_tests.sh \
    test/tsan.supp \
    test/worker/run_worker_tests.sh \
    test/worker/probar_con_motor.sh \
    test/escenario_global.work \
    test/telemetry/run_telemetry_tests.sh \
    include/pipeline_api.h \
    include/engine/BoundedBuffer.hpp \
    include/engine/MotorMallaCUDA.hpp \
    include/engine/SolverFisicaOMP.hpp \
    src/engine/pipeline_api.cpp \
    src/engine/MotorMallaCUDA.cu \
    src/engine/MotorMallaCPU.cpp \
    src/engine/SolverFisicaOMP.cpp \
    test/engine/test_bounded_buffer.cpp \
    test/engine/run_bounded_buffer_tests.sh \
    test/engine/test_pipeline_api.cpp \
    test/engine/test_solver_omp.cpp \
    test/engine/run_solver_omp_tests.sh

CLEANFILES = lib/libpipeline_engine.so

clean-local:
	rm -rf build/engine
