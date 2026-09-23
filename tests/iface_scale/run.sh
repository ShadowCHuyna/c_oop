#!/usr/bin/env bash
# Прогон теста масштабируемости: для K интерфейсов собирается программа и
# замеряется скорость диспетчеризации METHOD.
#
# Управление:
#   K_LIST="1 10 100 1000" run.sh BUILD_DIR INC_DIR [CC [EXTRA_CFLAGS]]
#   K_LIST       — какие значения K прогнать (по умолчанию 1 10 100 1000)
#   CC           — компилятор (по умолчанию gcc)
#   EXTRA_CFLAGS — дополнительные флаги, напр. режим id интерфейсов:
#                  -DOOP_IFACE_ID_MODE=0  (offset)  или 1 (hash, по умолчанию)
#
# Usage: run.sh BUILD_DIR INC_DIR [CC [EXTRA_CFLAGS]]
set -euo pipefail
BUILD="$1"
INC="$2"
CC="${3:-gcc}"
EXTRA="${4:-}"
SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
mkdir -p "$BUILD"

for K in ${K_LIST:-1 10 100 1000}; do
    bash "$SCRIPT_DIR/gen.sh" "$K" >"$BUILD/scale_$K.c"
    echo "compiling K=$K ($CC $EXTRA)"
    # shellcheck disable=SC2086
    "$CC" -Wall -Wextra -std=c11 -O2 -I"$INC" $EXTRA "$BUILD/scale_$K.c" -o "$BUILD/scale_$K"
    for rep in 1 2 3; do
        echo "---- $CC  K=$K  rep $rep ----"
        "$BUILD/scale_$K"
    done
done