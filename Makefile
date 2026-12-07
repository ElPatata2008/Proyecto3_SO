# =============================================================================
# Makefile provisorio del módulo Alumno 1 (solo para compilar y probar este
# módulo por separado). El build oficial con configure.ac / Makefile.am lo
# arma el Alumno 6; ver la sección "Para el Alumno 6" del README.
#
#   make          compila la biblioteca y las pruebas
#   make check    ejecuta las pruebas con 3 y 4 procesos, en ambos modos
#   make clean
# =============================================================================
CXX      := mpicxx
CXXFLAGS := -std=c++20 -O2 -Wall -Wextra -Wpedantic -Iinclude -DOMPI_SKIP_MPICXX -DMPICH_SKIP_MPICXX
NP       ?= 3
MPIRUN   ?= mpirun
MPIFLAGS ?= --oversubscribe

SRC  := src/mpi/MpiEnvironment.cpp src/mpi/PacketSerializer.cpp src/mpi/MpiCommunicator.cpp
OBJ  := $(SRC:.cpp=.o)
LIB  := libmpitransport.a
TEST := test/test_mpi_transport

all: $(LIB) $(TEST)

$(LIB): $(OBJ)
	ar rcs $@ $^

%.o: %.cpp $(wildcard include/mpi/*.hpp)
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(TEST): test/test_mpi_transport.cpp $(LIB)
	$(CXX) $(CXXFLAGS) $< -L. -lmpitransport -o $@

check: $(TEST)
	$(MPIRUN) $(MPIFLAGS) -np 3 ./$(TEST)
	$(MPIRUN) $(MPIFLAGS) -np 4 ./$(TEST) --serialized

# Versión con ThreadSanitizer (requisito de la rúbrica: -fsanitize=thread)
tsan: CXXFLAGS += -fsanitize=thread -g -O1
tsan: clean $(TEST)
	PMIX_MCA_gds=hash TSAN_OPTIONS="suppressions=test/tsan.supp" \
	  $(MPIRUN) $(MPIFLAGS) -x PMIX_MCA_gds -x TSAN_OPTIONS -np 3 ./$(TEST)
	PMIX_MCA_gds=hash TSAN_OPTIONS="suppressions=test/tsan.supp" \
	  $(MPIRUN) $(MPIFLAGS) -x PMIX_MCA_gds -x TSAN_OPTIONS -np 4 ./$(TEST) --serialized

clean:
	rm -f $(OBJ) $(LIB) $(TEST)

.PHONY: all check tsan clean
