#!/bin/bash
set -x

ROOT_DIR=""

if [ -z "$(find "$ROOT_DIR"extern/libclc -mindepth 1 -maxdepth 1 2>/dev/null)" ]; then
    mkdir -p "$ROOT_DIR"extern
    cd "$ROOT_DIR"extern
    git clone https://github.com/llvm-mirror/libclc.git
    cd ../
fi

if [ -z "$1" ]; then
    echo "Uso: $0 <pasta_do_arquivo> <nome_do_arquivo> [MACRO_DEP] [TIPO_REAL]"
    echo "Exemplo: $0 tor_ord OPENCL_VERSION float"
    exit 1
fi

FILE_FOLDER="$1"
FILE_NAME="$2"
MACRO_DEP="$3"
DREAL_TYPE="$4"
PROBLEM_SIZE="${4:-1024}"

OPENCL_INCLUDE="${ROOT_DIR}extern/libclc/generic/include/clc/clc.h"
LIBDIR="${ROOT_DIR}extern/libclc/generic/include/"

mkdir -p "${ROOT_DIR}res/extraction"
FILE_PATH="${ROOT_DIR}res/Kernels/$FILE_FOLDER/$FILE_NAME"
EXT_PATH="${ROOT_DIR}res/extraction/$FILE_NAME"
OUTPUT_PATH="${ROOT_DIR}res/data/$FILE_NAME"

mkdir -p "$EXT_PATH/bc" "$EXT_PATH/ll"

INPUT_PATH="${ROOT_DIR}res/Kernels/$FILE_FOLDER/${FILE_NAME}.cl"
BC_PATH="$EXT_PATH/bc/${FILE_NAME}.bc"
LL_PATH="$EXT_PATH/ll/${FILE_NAME}.ll"

cmake -S "$ROOT_DIR." -B "$ROOT_DIR.build" \
      -DINPUT_PATH="$INPUT_PATH" \
      -DBC_PATH="$BC_PATH" \
      -DLL_PATH="$LL_PATH" \
      -DOPENCL_INCLUDE="$OPENCL_INCLUDE" \
      -DLIBDIR="$LIBDIR" \
      -DFILE_PATH="$FILE_PATH" \
      -DMACRO_DEP="$MACRO_DEP" \
      -DDREAL_TYPE="$DREAL_TYPE" > /dev/null

cd build
make
cd ..
mkdir -p "$OUTPUT_PATH"
./objects/oclFeatureExt.out -f "$BC_PATH" -o "$OUTPUT_PATH/features.csv" -d "$PROBLEM_SIZE"
