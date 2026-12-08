#!/bin/sh
export PMIX_MCA_gds=hash
export TSAN_OPTIONS="suppressions=$SRCDIR/test/tsan.supp"
run() { "$MPIRUN" --oversubscribe -x PMIX_MCA_gds -x TSAN_OPTIONS "$@"; }
run -np 3 ./test/test_mpi_transport || exit 1
run -np 4 ./test/test_mpi_transport --serialized || exit 1