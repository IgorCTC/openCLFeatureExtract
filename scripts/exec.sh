#!/bin/bash
set -e

ROOT_DIR=""

if [ -z "$(find "$ROOT_DIR"extern/libclc -mindepth 1 -maxdepth 1 2>/dev/null)" ]; then
    mkdir -p "$ROOT_DIR"extern
    cd "$ROOT_DIR"extern
    git clone https://github.com/llvm-mirror/libclc.git
    cd ../
fi

N_RUNS="$1"
WRITER="$2"
AGGREGATED="$3"
LIBCLC_DIR="$4"
KERNELS_DIR="$5"
OUT_DIR="$6"

if [ -z $LIBCLC_DIR ]; then
    LIBCLC_DIR="extern/libclc/"
fi;
if [ -z $KERNELS_DIR ]; then
    KERNELS_DIR="res/Kernels"
fi;

if [ -z $OUT_DIR ]; then
    OUT_DIR="res/data/"
fi;

if [ -z $N_RUNS ]; then
   N_RUNS=10
fi;
if [ -z $AGGREGATED ]; then
    AGGREGATED="false"
fi;
if [ -z $WRITER ]; then
    WRITER="true"
fi;

mkdir -p build
cd build
cmake .. > /dev/null
make feature_extractor -j$(nproc) > /dev/null
cd ..

./feature_extractor "$N_RUNS" "$WRITER" "$AGGREGATED" "$LIBCLC_DIR" -d "$KERNELS_DIR" "$OUT_DIR"

echo "Extração concluída com sucesso!"