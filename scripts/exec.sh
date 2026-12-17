#!/bin/bash
set -e

ROOT_DIR=""

if [ -z "$(find "$ROOT_DIR"extern/libclc -mindepth 1 -maxdepth 1 2>/dev/null)" ]; then
  mkdir -p "$ROOT_DIR"extern
  cd "$ROOT_DIR"extern
  git clone https://github.com/llvm-mirror/libclc.git
  cd ../
fi

# Uso: ./exec.sh <n_runs> <writer> <aggregated> <seq_compilation> [libclc] [kernels] [out]
N_RUNS="$1"
AGGREGATED="$2"
WRITER="$3"
SEQ_COMP="$4"          # true = recompila o bitcode a cada execução; false = 1x por kernel
LIBCLC_DIR="$5"
CMD_TYPE="$6"
KERNELS_DIR="$7"
OUT_DIR="$8"

if [ -z "$LIBCLC_DIR" ]; then LIBCLC_DIR="extern/libclc/"; fi;
if [ -z "$KERNELS_DIR" ]; then KERNELS_DIR="res/Kernels"; fi;
if [ -z "$OUT_DIR" ];     then OUT_DIR="res/data/"; fi;
if [ -z "$N_RUNS" ];      then N_RUNS=10; fi;
if [ -z "$AGGREGATED" ];  then AGGREGATED="false"; fi;
if [ -z "$WRITER" ];      then WRITER="true"; fi;
if [ -z "$CMD_TYPE" ];    then CMD_TYPE="-d"; fi;
if [ -z "$SEQ_COMP" ];    then SEQ_COMP="false"; fi;   # padrão: rápido (1 compilação por kernel)

mkdir -p build
cd build
cmake .. > /dev/null
make feature_extractor -j$(nproc) > /dev/null
cd ..

./feature_extractor "$N_RUNS" "$AGGREGATED" "$WRITER" "$SEQ_COMP" "$LIBCLC_DIR" "$CMD_TYPE" "$KERNELS_DIR" "$OUT_DIR"

echo "Extração concluída com sucesso!"