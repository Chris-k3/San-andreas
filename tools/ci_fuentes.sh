#!/usr/bin/env bash
# Las fuentes que el build de Android necesita y que no se versionan (upstream/), para Linux y GitHub Actions:
#   - sa_modern (GPL-3.0) en el commit sobre el que estan hechos los parches de patches/sa_modern, con los parches;
#   - SDL2 (rama SDL2) y OpenAL Soft;
#   - ogg y vorbis: los de sa_modern/thirdparty, con el config_types.h que su configure escribiria.
# Uso: bash tools/ci_fuentes.sh
set -euo pipefail
RAIZ="$(cd "$(dirname "$0")/.." && pwd)"
UP="$RAIZ/upstream"
SA_MODERN_REPO="https://github.com/Almamu/sa_modern.git"
SA_MODERN_COMMIT="256257e53456a6dae51a6158771e3ab7851c5987"  # 2026-12-08: base de 0001-resa-android.patch
SDL2_TAG="release-2.32.10"
OPENAL_TAG="1.24.3"

mkdir -p "$UP"

traer() {  # traer <carpeta> <repo> <ref>: un solo commit, sin historia
  local dir="$1" repo="$2" ref="$3"
  if [ -d "$dir/.git" ]; then
    echo "ya esta: $dir"
    return
  fi
  git init -q "$dir"
  git -C "$dir" remote add origin "$repo"
  git -C "$dir" fetch -q --depth 1 origin "$ref"
  git -C "$dir" -c advice.detachedHead=false checkout -q FETCH_HEAD
}

traer "$UP/sa_modern" "$SA_MODERN_REPO" "$SA_MODERN_COMMIT"
if [ ! -f "$UP/sa_modern/.resa-parcheado" ]; then
  for parche in "$RAIZ"/patches/sa_modern/*.patch; do
    echo "parche: $(basename "$parche")"
    git -C "$UP/sa_modern" apply --whitespace=nowarn "$parche"
  done
  touch "$UP/sa_modern/.resa-parcheado"
fi

traer "$UP/SDL2" "https://github.com/libsdl-org/SDL.git" "refs/tags/$SDL2_TAG"
traer "$UP/openal-soft" "https://github.com/kcat/openal-soft.git" "refs/tags/$OPENAL_TAG"

# ogg: los tipos de tamano fijo que configure pondria en config_types.h (Android/bionic tiene stdint.h)
cat > "$UP/sa_modern/thirdparty/libogg-1.3.6/include/ogg/config_types.h" <<'EOF'
#ifndef __CONFIG_TYPES_H__
#define __CONFIG_TYPES_H__
#include <stdint.h>
#define INCLUDE_INTTYPES_H 1
#define INCLUDE_STDINT_H 1
#define INCLUDE_SYS_TYPES_H 1
typedef int16_t ogg_int16_t;
typedef uint16_t ogg_uint16_t;
typedef int32_t ogg_int32_t;
typedef uint32_t ogg_uint32_t;
typedef int64_t ogg_int64_t;
typedef uint64_t ogg_uint64_t;
#endif
EOF
echo "fuentes listas en $UP"
