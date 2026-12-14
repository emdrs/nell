#!/bin/sh
set -eu
SCRIPT_DIR=$(CDPATH= cd "$(dirname "$0")" && pwd)
NELL_BIN_DEFAULT="$SCRIPT_DIR/../../../build/nell"
NELL_BIN="${NELL_BIN:-$NELL_BIN_DEFAULT}"
cd "$SCRIPT_DIR"
mkdir -p build
"$NELL_BIN" main_desktop.nell -o build/game
if [ "${1:-}" = "--build-only" ]; then exit 0; fi
./build/game
