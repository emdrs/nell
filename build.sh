#!/bin/sh
set -eu

ROOT_DIR=$(CDPATH= cd "$(dirname "$0")" && pwd)
BUILD_DIR="$ROOT_DIR/build"
OUTPUT="$BUILD_DIR/nell"

CC=${CC:-cc}
CFLAGS=${CFLAGS:--std=c11 -Wall -Wextra -Wpedantic}

mkdir -p "$BUILD_DIR"

LDFLAGS=""
case "$(uname -s)" in
    Linux*) LDFLAGS="-rdynamic -ldl" ;;
esac

# CFLAGS is intentionally word-split so callers can pass multiple compiler flags.
# shellcheck disable=SC2086
"$CC" $CFLAGS \
    "$ROOT_DIR/transpiler/translator.c" \
    "$ROOT_DIR/transpiler/api.c" \
    "$ROOT_DIR/transpiler/lexer.c" \
    "$ROOT_DIR/transpiler/parser.c" \
    "$ROOT_DIR/transpiler/sema.c" \
    "$ROOT_DIR/transpiler/codegen.c" \
    "$ROOT_DIR/transpiler/module.c" \
    "$ROOT_DIR/transpiler/blocks/c_block.c" \
    "$ROOT_DIR/transpiler/blocks/run_block.c" \
    "$ROOT_DIR/transpiler/diagnostics.c" \
    $LDFLAGS \
    -o "$OUTPUT"

printf 'Build concluído: %s\n' "$OUTPUT"
