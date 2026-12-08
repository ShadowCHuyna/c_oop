#!/usr/bin/env bash
# Прогон теста масштабируемости: для K интерфейсов собирается программа и
# замеряется скорость диспетчеризации METHOD.
#
# Число интерфейсов в программе не влияет на стоимость диспетчеризации:
# vtable — динамический массив по id (одна индексация), хеширования нет.
# Управление:
#   K_LIST="1 10 100 1000" run.sh BUILD_DIR INC_DIR [CC]
#   K_LIST — какие значения K прогнать (по умолчанию 1 10 100 1000)
#   CC     — компилятор (по умолчанию gcc)
#
# Usage: run.sh BUILD_DIR INC_DIR [CC]
set -euo pipefail
BUILD="$1"
INC="$2"
CC="${3:-gcc}"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$BUILD"

for K in ${K_LIST:-1 10 100 1000}; do
    bash "$SCRIPT_DIR/gen.sh" "$K" >"$BUILD/scale_$K.c"
    echo "compiling K=$K ($CC)"
    "$CC" -Wall -Wextra -std=c23 -O2 -I"$INC" "$BUILD/scale_$K.c" -o "$BUILD/scale_$K"
    for rep in 1 2 3; do
        echo "---- $CC  K=$K  rep $rep ----"
        "$BUILD/scale_$K"
    done
done