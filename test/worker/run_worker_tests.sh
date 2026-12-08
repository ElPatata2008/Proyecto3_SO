#!/bin/sh
# Pruebas del nodo trabajador (las corre make check)
export PMIX_MCA_gds=hash
export TSAN_OPTIONS="suppressions=$SRCDIR/test/tsan.supp"
run() { "$MPIRUN" --oversubscribe -x PMIX_MCA_gds -x TSAN_OPTIONS "$@"; }
./test/worker/test_worker_falso || exit 1
run -np 4 ./test/worker/test_worker_mpi || exit 1
run -np 4 ./test/worker/test_worker_mpi falla || exit 1
run -np 3 ./test/worker/test_worker_mpi || exit 1
