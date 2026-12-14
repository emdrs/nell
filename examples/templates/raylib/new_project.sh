#!/bin/sh
set -eu

if [ $# -lt 1 ] || [ $# -gt 3 ]; then
    echo "Uso: $0 <destino> [NomeDoApp] [bundle.id]" >&2
    exit 1
fi

TEMPLATE_DIR=$(CDPATH= cd "$(dirname "$0")" && pwd)
NELL_ROOT=$(CDPATH= cd "$TEMPLATE_DIR/../../.." && pwd)
DEST="$1"

if [ -e "$DEST" ]; then
    if [ ! -d "$DEST" ] || [ -n "$(ls -A "$DEST" 2>/dev/null || true)" ]; then
        echo "error: destino '$DEST' já existe e não está vazio." >&2
        exit 1
    fi
fi

NAME=${2:-$(basename "$DEST")}
if ! printf '%s' "$NAME" | grep -Eq '^[A-Za-z][A-Za-z0-9_]*$'; then
    echo "error: NomeDoApp '$NAME' inválido (use apenas letras, números e '_', começando por letra)." >&2
    exit 1
fi

DEFAULT_BUNDLE_SUFFIX=$(printf '%s' "$NAME" | tr '[:upper:]_' '[:lower:]-')
BUNDLE=${3:-"com.example.$DEFAULT_BUNDLE_SUFFIX"}

mkdir -p "$DEST"
rsync -a \
    --exclude Frameworks \
    --exclude Generated \
    --exclude build \
    --exclude xcuserdata \
    --exclude new_project.sh \
    --exclude '*.out' \
    "$TEMPLATE_DIR/" "$DEST/"

mv "$DEST/NellGame.xcodeproj" "$DEST/$NAME.xcodeproj"
mv "$DEST/$NAME.xcodeproj/xcshareddata/xcschemes/NellGame.xcscheme" \
   "$DEST/$NAME.xcodeproj/xcshareddata/xcschemes/$NAME.xcscheme"

for f in \
    "$DEST/$NAME.xcodeproj/project.pbxproj" \
    "$DEST/$NAME.xcodeproj/xcshareddata/xcschemes/$NAME.xcscheme" \
    "$DEST/README.md" \
    "$DEST/main_desktop.nell" \
    "$DEST/main_ios.nell"
do
    sed -i '' -e "s/com\\.example\\.nellgame/$BUNDLE/g" -e "s/NellGame/$NAME/g" "$f"
done

for f in "$DEST/build_ios_c.sh" "$DEST/run_desktop.sh"; do
    sed -i '' -e "s|^NELL_BIN_DEFAULT=.*|NELL_BIN_DEFAULT=\"$NELL_ROOT/build/nell\"|" "$f"
done

chmod +x "$DEST/build_ios_c.sh" "$DEST/run_desktop.sh" "$DEST/fetch_frameworks.sh"

HAS_FRAMEWORKS=0
if [ -d "$TEMPLATE_DIR/Frameworks/raylib.xcframework" ]; then
    cp -R "$TEMPLATE_DIR/Frameworks" "$DEST/Frameworks"
    HAS_FRAMEWORKS=1
fi

echo "Projeto '$NAME' criado em: $DEST"
echo "Bundle ID: $BUNDLE"
echo ""
echo "Próximos passos:"
echo "  cd $DEST"
echo "  Desktop: ./run_desktop.sh"
if [ "$HAS_FRAMEWORKS" -eq 1 ]; then
    echo "  iOS:     open $NAME.xcodeproj"
else
    echo "  iOS:     ./fetch_frameworks.sh && open $NAME.xcodeproj"
fi
