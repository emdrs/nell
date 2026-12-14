#!/bin/sh
set -eu
SCRIPT_DIR=$(CDPATH= cd "$(dirname "$0")" && pwd)
RAYLIB_IOS_VERSION="${RAYLIB_IOS_VERSION:-6.2.1-iOS}"
DEFAULT_SHA256="d18e6bf08421b3ff3c6083d3f5e82e12a351c66d4ceb83388cce96e6f4b99434"
URL="https://github.com/ghera/raylib-iOS/releases/download/${RAYLIB_IOS_VERSION}/raylib-ios-xcframeworks-${RAYLIB_IOS_VERSION}.zip"

TMP_DIR=$(mktemp -d)
trap 'rm -rf "$TMP_DIR"' EXIT

ZIP_PATH="$TMP_DIR/raylib-ios-xcframeworks.zip"
EXTRACT_DIR="$TMP_DIR/extract"

echo "Baixando raylib-iOS (${RAYLIB_IOS_VERSION})..."
curl -fSL -o "$ZIP_PATH" "$URL"

if [ "$RAYLIB_IOS_VERSION" = "6.2.1-iOS" ]; then
    ACTUAL_SHA256=$(shasum -a 256 "$ZIP_PATH" | awk '{print $1}')
    if [ "$ACTUAL_SHA256" != "$DEFAULT_SHA256" ]; then
        echo "error: SHA-256 inválido ($ACTUAL_SHA256 != $DEFAULT_SHA256)" >&2
        exit 1
    fi
fi

mkdir -p "$EXTRACT_DIR"
ditto -x -k "$ZIP_PATH" "$EXTRACT_DIR"

SRC_DIR="$EXTRACT_DIR/raylib-ios-xcframeworks"
if [ ! -d "$SRC_DIR/raylib.xcframework" ] || [ ! -d "$SRC_DIR/libEGL.xcframework" ] || [ ! -d "$SRC_DIR/libGLESv2.xcframework" ]; then
    echo "error: estrutura inesperada no pacote baixado em $SRC_DIR" >&2
    exit 1
fi

rm -rf "$SCRIPT_DIR/Frameworks/raylib.xcframework" \
       "$SCRIPT_DIR/Frameworks/libEGL.xcframework" \
       "$SCRIPT_DIR/Frameworks/libGLESv2.xcframework"
mkdir -p "$SCRIPT_DIR/Frameworks"

mv "$SRC_DIR/raylib.xcframework" "$SCRIPT_DIR/Frameworks/raylib.xcframework"
mv "$SRC_DIR/libEGL.xcframework" "$SCRIPT_DIR/Frameworks/libEGL.xcframework"
mv "$SRC_DIR/libGLESv2.xcframework" "$SCRIPT_DIR/Frameworks/libGLESv2.xcframework"

echo "Frameworks instalados com sucesso:"
echo "  $SCRIPT_DIR/Frameworks/raylib.xcframework"
echo "  $SCRIPT_DIR/Frameworks/libEGL.xcframework"
echo "  $SCRIPT_DIR/Frameworks/libGLESv2.xcframework"
