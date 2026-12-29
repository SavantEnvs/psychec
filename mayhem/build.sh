#!/usr/bin/env bash
#
# mayhem/build.sh — build psychec's libraries and the cnip CLI (sanitized, SanCov-instrumented), the
# libFuzzer harnesses (+ standalone reproducers), and the project's own test suite (normal flags).
set -euo pipefail

[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS COVERAGE_FLAGS

# UBSan's -fsanitize=vptr relaxed: upstream's libpsychecfe is a shared library that does not export the
# typeinfo of psy::C::Managed (hidden visibility), so any executable instrumented for vptr fails to link.
# ASan and every other UBSan check stay on and halting.
[ -z "$SANITIZER_FLAGS" ] || SANITIZER_FLAGS="$SANITIZER_FLAGS -fno-sanitize=vptr"
export SANITIZER_FLAGS

cd "$SRC"
M="$SRC/mayhem"

# 1) The project (libpsychecommon, libpsychecfe, cnip), instrumented for ASan+UBSan and for SanCov
#    (the libraries are linked into the harnesses, which carry the libFuzzer runtime).
COV=-fsanitize-coverage=inline-8bit-counters,indirect-calls,trace-cmp,pc-table
FLAGS="$SANITIZER_FLAGS $DEBUG_FLAGS $COV"
# Upstream's C/sema/SemanticModel.cpp uses std::find_if without <algorithm> (fails with this libstdc++/clang);
# force-include it instead of patching upstream.
INC="-include algorithm"
mkdir -p "$M/build"
$CXX $SANITIZER_FLAGS $DEBUG_FLAGS -c "$M/lsan_off.cc" -o "$M/build/lsan_off.o"
cmake -S "$SRC" -B "$M/build" -DCMAKE_BUILD_TYPE=None \
      -DCMAKE_C_FLAGS="$FLAGS" -DCMAKE_CXX_FLAGS="$FLAGS $INC" \
      -DCMAKE_EXE_LINKER_FLAGS="$SANITIZER_FLAGS $M/build/lsan_off.o" -DCMAKE_SHARED_LINKER_FLAGS="$SANITIZER_FLAGS" \
      -DCMAKE_BUILD_RPATH="$M/build/C;$M/build/common"
cmake --build "$M/build" -j"$MAYHEM_JOBS" --target psychecommon psychecfe cnip
cp "$M/build/cnip" "$SRC/cnip"

# 2) Harnesses: fuzzer binary + standalone reproducer, each linked with the leak-sanitizer switch.
CXXF="-std=c++17 $SANITIZER_FLAGS $DEBUG_FLAGS -DEXPORT_C_API -I$SRC -I$SRC/C"
LIBS="-L$M/build/C -L$M/build/common -lpsychecfe -lpsychecommon -Wl,-rpath,$M/build/C -Wl,-rpath,$M/build/common"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$M/build/standalone_main.o"

for h in fuzz_parse; do
  $CXX $CXXF $LIB_FUZZING_ENGINE "$M/$h.cpp" "$M/build/lsan_off.o" $LIBS -o "$SRC/$h"
  $CXX $CXXF "$M/$h.cpp" "$M/build/standalone_main.o" "$M/build/lsan_off.o" $LIBS -o "$SRC/$h-standalone"
done

# fuzz_fullDir only needs the (small) utility sources, compiled in directly.
$CXX $CXXF $LIB_FUZZING_ENGINE "$M/fuzz_fullDir.cpp" "$SRC/utility/FileInfo.cpp" "$M/build/lsan_off.o" -o "$SRC/fuzz_fullDir"
$CXX $CXXF "$M/fuzz_fullDir.cpp" "$SRC/utility/FileInfo.cpp" "$M/build/standalone_main.o" "$M/build/lsan_off.o" -o "$SRC/fuzz_fullDir-standalone"

# 3) The project's own test suite, normal flags, separate build tree.
INC="-include algorithm"
cmake -S "$SRC" -B "$M/build-tests" -DCMAKE_BUILD_TYPE=Release \
      -DCMAKE_C_FLAGS="$COVERAGE_FLAGS" -DCMAKE_CXX_FLAGS="$COVERAGE_FLAGS $INC" \
      -DCMAKE_EXE_LINKER_FLAGS="$COVERAGE_FLAGS" -DCMAKE_SHARED_LINKER_FLAGS="$COVERAGE_FLAGS"
cmake --build "$M/build-tests" -j"$MAYHEM_JOBS" --target test-suite
