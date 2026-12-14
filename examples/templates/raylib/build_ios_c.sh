#!/bin/sh
set -eu
SCRIPT_DIR=$(CDPATH= cd "$(dirname "$0")" && pwd)
NELL_BIN_DEFAULT="$SCRIPT_DIR/../../../build/nell"
NELL_BIN="${NELL_BIN:-$NELL_BIN_DEFAULT}"
if [ ! -x "$NELL_BIN" ]; then
    echo "error: transpilador Nell não encontrado em '$NELL_BIN' (defina NELL_BIN)." >&2
    exit 1
fi
mkdir -p "$SCRIPT_DIR/Generated"
exec env -i \
    PATH="/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin" \
    HOME="${HOME:-/tmp}" \
    TMPDIR="${TMPDIR:-/tmp}" \
    NELL_TARGET=ios \
    "$NELL_BIN" "$SCRIPT_DIR/main_ios.nell" --emit-c -o "$SCRIPT_DIR/Generated/Game.c"
