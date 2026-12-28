#!/bin/zsh
# Compila las tres bibliotecas SDL que van dentro de Cabrita.app para Apple Silicon y macOS 11 o
# posterior, y las deja en bibliotecas/. Las de Homebrew solo sirven para el macOS de la Mac donde
# se instalaron. Con bibliotecas/ presente, make y empaquetar-app.sh las usan; si no, usan Homebrew.
#
# Antes: bajar a una carpeta los tres archivos de https://github.com/libsdl-org (releases de SDL,
# sdl2-compat y sdl12-compat) y tener CMake (https://cmake.org).
#
# Uso:  CMAKE=/ruta/a/cmake ./compilar-sdl.sh carpeta_con_los_tar_gz
# No corta ante un error: sigue y al final lista lo que falló. bibliotecas/ solo se reemplaza si
# las tres salieron bien.

BASE="${0:A:h}"
DESDE="${1:A}"
CMAKE="${CMAKE:-cmake}"
MINIMO="11.0"
SALIDA="$BASE/bibliotecas"

ARCHIVOS=(
  "SDL3-3.4.22.tar.gz          60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427"
  "sdl2-compat-2.32.74.tar.gz  ec68abde77e2e459c8abc4f9587b8976b5d2a657b2bfda2fb3a079b0f8924588"
  "sdl12-compat-1.2.78.tar.gz  bdc5277cf3a8ae18c7493a7d4d0867c53439a9e5a661133dcf1f2eb0b9ddca4d"
)
[[ -n "$1" && -d "$DESDE" ]] || { echo "uso: CMAKE=/ruta/a/cmake $0 carpeta_con_los_tar_gz"; exit 2; }

FALLAS=()
TMP="$(mktemp -d)"
P="$TMP/salida"
COMUN=(-DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=$MINIMO
  -DCMAKE_INSTALL_PREFIX="$P" -DCMAKE_PREFIX_PATH="$P" "-DCMAKE_IGNORE_PREFIX_PATH=/opt/homebrew;/usr/local"
  "-DCMAKE_C_FLAGS=-ffile-prefix-map=$TMP=." "-DCMAKE_OBJC_FLAGS=-ffile-prefix-map=$TMP=.")

compilar() {   # compilar carpeta opciones...
  local n="$1"; shift
  if "$CMAKE" -S "$TMP/$n" -B "$TMP/obra-$n" $COMUN "$@" >"$TMP/$n.log" 2>&1 &&
     "$CMAKE" --build "$TMP/obra-$n" -j 8 >>"$TMP/$n.log" 2>&1 &&
     "$CMAKE" --install "$TMP/obra-$n" >>"$TMP/$n.log" 2>&1; then echo "  ok  $n"
  else echo "  ERR $n"; tail -15 "$TMP/$n.log"; FALLAS+=("$n"); fi
}

echo "== Archivos"
for a in $ARCHIVOS; do
  set -- ${=a}
  if [[ "$(shasum -a 256 "$DESDE/$1" 2>/dev/null | cut -d' ' -f1)" == "$2" ]]; then
    tar -xzf "$DESDE/$1" -C "$TMP" && echo "  ok  $1"
  else echo "  ERR $1: falta o no es el archivo oficial"; FALLAS+=("$1"); fi
done

echo "== Compilando (menos de un minuto)"
compilar SDL3-3.4.22 -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF
compilar sdl2-compat-2.32.74 -DSDL2COMPAT_TESTS=OFF
compilar sdl12-compat-1.2.78 -DSDL12TESTS=OFF

echo "== Resultado"
N="$TMP/bibliotecas"
mkdir -p "$N/lib" "$N/include"
cp -L "$P/lib/libSDL-1.2.0.dylib" "$P/lib/libSDL2-2.0.0.dylib" "$P/lib/libSDL3.dylib" "$P/lib/libSDLmain.a" "$N/lib/" ||
  FALLAS+=("copia")
cp -R "$P/include/SDL" "$N/include/" || FALLAS+=("encabezados")
for l in "$N"/lib/*.dylib; do
  install_name_tool -id "@rpath/${l:t}" "$l" 2>/dev/null
  codesign --force --sign - "$l" 2>/dev/null
  m="$(otool -l "$l" | awk '/minos/{print $2}')"
  echo "  ${l:t}: $(lipo -archs "$l"), macOS $m"
  [[ "$m" == "$MINIMO" ]] || FALLAS+=("${l:t} pide macOS $m")
done
if (( ! ${#FALLAS} )); then
  if [[ -e "$SALIDA" ]]; then
    mkdir -p "$BASE/_backups"; mv "$SALIDA" "$BASE/_backups/bibliotecas.bak-$(date +%Y%m%d-%H%M%S)"
  fi
  mv "$N" "$SALIDA"
fi
rm -rf "$TMP"

echo
if (( ${#FALLAS} )); then
  echo "TERMINÓ CON ${#FALLAS} PROBLEMA(S):"; printf '  - %s\n' "${FALLAS[@]}"; exit 1
else
  echo "LISTO: $SALIDA"
fi
