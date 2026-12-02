#!/usr/bin/env bash
# mayhem/build.sh — sanitized fuzz build of MaaCore (+ MaaUtils) and its harnesses.
#
# MaaCore is built with upstream's own CMake (src/MaaCore/CMakeLists.txt) through mayhem/cmake/,
# a stand-in top level that takes the MaaUtils submodule and the prebuilt MaaDeps bundle from
# /opt/toolchains/deps (fetched, pinned, by mayhem/Dockerfile) — so this script runs offline.
# MaaDeps is built against libc++, so everything here compiles against that same libc++.
set -euo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH

: "${SANITIZER_FLAGS=-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer}"
: "${DEBUG_FLAGS:=-g -gdwarf-3}"
: "${CC:=clang}" ; : "${CXX:=clang++}" ; : "${LIB_FUZZING_ENGINE:=-fsanitize=fuzzer}"
: "${MAYHEM_JOBS:=$(nproc)}"
: "${COVERAGE_FLAGS=}"
: "${SRC:=/mayhem}"
: "${STANDALONE_FUZZ_MAIN:=/opt/mayhem/StandaloneFuzzTargetMain.c}"
export SANITIZER_FLAGS DEBUG_FLAGS CC CXX LIB_FUZZING_ENGINE MAYHEM_JOBS

MAAUTILS_ROOT=/opt/toolchains/deps/maautils/src
MAADEPS=/opt/toolchains/deps/maadeps/src
LIBCXX_INC="$MAADEPS/x-tools/x86_64-linux-gnu/x86_64-linux-gnu/sysroot/usr/include/c++/v1"
RT=/usr/local/lib/maadeps   # runtime .so of MaaDeps + its libc++ (installed by the Dockerfile)
for p in "$MAAUTILS_ROOT/MaaUtils.cmake" "$LIBCXX_INC/__config" "$RT/libc++.so.1"; do
  [ -e "$p" ] || { echo "missing $p (built by mayhem/Dockerfile)" >&2; exit 1; }
done

cd "$SRC"
B="$SRC/mayhem/build-fuzz"   # gitignored (upstream's build-* pattern)

CXX_STD="-stdlib=libc++ -nostdinc++ -isystem $LIBCXX_INC"
LIBCXX_LINK="-nostdlib++ $RT/libc++.so.1 $RT/libc++abi.so.1"
FUZZ_CFLAGS="-O1 $SANITIZER_FLAGS $DEBUG_FLAGS"
# Coverage instrumentation for the library itself (no libFuzzer main in the .so).
LIB_INSTR="-fsanitize=fuzzer-no-link"

# 1) MaaUtils + MaaCore (shared libs), sanitized and coverage-instrumented.
cmake -S "$SRC/mayhem/cmake" -B "$B" -G Ninja \
  -DMAAUTILS_ROOT="$MAAUTILS_ROOT" \
  -DWITH_RPATH_LIBRARY=OFF \
  -DCMAKE_C_FLAGS="$FUZZ_CFLAGS $LIB_INSTR" \
  -DCMAKE_CXX_FLAGS="$CXX_STD $FUZZ_CFLAGS $LIB_INSTR -Wno-unused-command-line-argument" \
  -DCMAKE_SHARED_LINKER_FLAGS="$LIBCXX_LINK $SANITIZER_FLAGS -Wl,-rpath,$RT" \
  -DCMAKE_EXE_LINKER_FLAGS="$LIBCXX_LINK $SANITIZER_FLAGS -Wl,-rpath,$RT"
cmake --build "$B" -j"$MAYHEM_JOBS" --target MaaCore

LIBS="-L$B/bin -lMaaCore -lMaaUtils -Wl,-rpath,$B/bin -Wl,-rpath,$RT $LIBCXX_LINK"
INC="-I$SRC/include -I$SRC/mayhem/harnesses"
HFLAGS="-std=c++20 $CXX_STD $FUZZ_CFLAGS -Wno-unused-command-line-argument"

$CXX $SANITIZER_FLAGS $DEBUG_FLAGS $CXX_STD -c "$SRC/mayhem/lsan_off.cc" -o "$B/lsan_off.o"
$CC $SANITIZER_FLAGS $DEBUG_FLAGS -c "$STANDALONE_FUZZ_MAIN" -o "$B/standalone_main.o"

# 2) Harnesses: libFuzzer binary + run-once standalone reproducer each. libFuzzer itself is built
#    against libstdc++, hence -lstdc++ next to the libc++ the project uses.
build_harness() { # <name> <source> [defines...]
  local name="$1" src="$2"; shift 2
  $CXX $HFLAGS "$@" $INC $LIB_FUZZING_ENGINE "$src" "$B/lsan_off.o" $LIBS -lstdc++ -o "$SRC/$name"
  $CXX $HFLAGS "$@" $INC "$src" "$B/standalone_main.o" "$B/lsan_off.o" $LIBS -o "$SRC/$name-standalone"
}
build_harness fuzz_task_params     "$SRC/mayhem/harnesses/fuzz_task_params.cpp"
build_harness fuzz_copilot_file    "$SRC/mayhem/harnesses/fuzz_copy_file.cpp" -DMAA_FUZZ_COPILOT
build_harness fuzz_sss_copilot_file "$SRC/mayhem/harnesses/fuzz_copy_file.cpp" -DMAA_FUZZ_SSS
build_harness fuzz_infrast_plan    "$SRC/mayhem/harnesses/fuzz_copy_file.cpp" -DMAA_FUZZ_INFRAST
build_harness fuzz_operbox_data    "$SRC/mayhem/harnesses/fuzz_copy_file.cpp" -DMAA_FUZZ_OPERBOX

# 3) Known-answer self-test of the C API (run by mayhem/test.sh). It links the same MaaCore build:
#    a second, unsanitized MaaCore build would double a build that already dominates the image.
$CXX -std=c++20 $CXX_STD -O1 $SANITIZER_FLAGS $DEBUG_FLAGS $COVERAGE_FLAGS -Wno-unused-command-line-argument $INC \
  "$SRC/mayhem/harnesses/maa_selftest.cpp" "$B/lsan_off.o" $LIBS -o "$B/maa_selftest"
echo "build.sh: done"
