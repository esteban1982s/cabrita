#!/bin/zsh
# Arma el código fuente de Cabrita listo para publicar (GPL): una carpeta limpia
# en distribucion/cabrita-VERSION-fuente y su .tar.gz. No incluye binarios, objetos,
# copias de seguridad ni temas personales.
# También actualiza la carpeta repositorio/ (la del repositorio público de git):
# la deja igual al código fuente, sin tocar su .git.
#
# Uso:  ./preparar-fuente.sh      (desde esta carpeta)
# No corta ante un error: sigue y al final lista lo que falló.

BASE="${0:A:h}"
VERSION="0.3"
DIST="$BASE/distribucion"
NOMBRE="cabrita-$VERSION-fuente"
DEST="$DIST/$NOMBRE"

FALLAS=()
paso() {
  local d="$1"; shift
  if "$@"; then echo "  ok  $d"; else echo "  ERR $d"; FALLAS+=("$d"); fi
}

mkdir -p "$DIST"
if [[ -e "$DEST" || -e "$DEST.tar.gz" ]]; then
  TS=$(date +%Y%m%d-%H%M%S)
  mkdir -p "$BASE/_backups"
  [[ -e "$DEST" ]] && paso "carpeta anterior a _backups" mv "$DEST" "$BASE/_backups/$NOMBRE.bak-$TS"
  [[ -e "$DEST.tar.gz" ]] && paso "tar.gz anterior a _backups" mv "$DEST.tar.gz" "$BASE/_backups/$NOMBRE.tar.gz.bak-$TS"
fi
mkdir -p "$DEST"

echo "== Copiando el código"
paso "goattracker2 (sin binarios ni objetos)" rsync -a \
  --exclude '.git' --exclude '.DS_Store' --exclude '__MACOSX' \
  --exclude '*.o' --exclude '*.bak*' --exclude 'linux/*' \
  --exclude '/src/bme/dat2inc' --exclude '/src/bme/datafile' \
  "$BASE/goattracker2/" "$DEST/goattracker2/"
mkdir -p "$DEST/goattracker2/linux"
[[ -e "$BASE/goattracker2/linux/goattracker.1" ]] && cp "$BASE/goattracker2/linux/goattracker.1" "$DEST/goattracker2/linux/"
paso "scripts" cp "$BASE/empaquetar-app.sh" "$BASE/empaquetar-dmg.sh" "$BASE/preparar-fuente.sh" \
  "$BASE/compilar-sdl.sh" "$DEST/"
paso "README, CAMBIOS, CHANGES, .gitignore" cp "$BASE/README.md" "$BASE/CAMBIOS.md" "$BASE/CHANGES.md" "$BASE/.gitignore" "$DEST/"
mkdir -p "$DEST/recursos" "$DEST/herramientas"
paso "recursos" cp "$BASE/recursos/cabrita.svg" "$BASE/recursos/cabrita.icns" "$BASE/recursos/AVISO.txt" "$DEST/recursos/"
paso "herramientas" cp "$BASE/herramientas/gt2wav.c" "$BASE/herramientas/espectro.c" "$BASE/herramientas/altura.c" \
  "$BASE/herramientas/svg2icns.swift" "$DEST/herramientas/"

echo "== Revisando"
if grep -rIl --exclude preparar-fuente.sh -e '/Volumes/' -e '/Users/' "$DEST" >/dev/null 2>&1; then
  echo "  ERR hay rutas personales:"; grep -rIl --exclude preparar-fuente.sh -e '/Volumes/' -e '/Users/' "$DEST"; FALLAS+=("rutas personales")
else
  echo "  ok  sin rutas personales"
fi
if find "$DEST" -type f \( -name '*.o' -o -perm -u+x -a ! -name '*.sh' -a ! -name 'configure*' \) | grep -v -e '/asm/' -e '/bme/' | grep -q .; then
  echo "  aviso: archivos ejecutables (revisar):"; find "$DEST" -type f -perm -u+x ! -name '*.sh' | head
fi

echo "== Repositorio"
mkdir -p "$BASE/repositorio"
paso "repositorio/ actualizado (sin tocar .git)" rsync -a --delete --exclude '.git' --exclude '.DS_Store' "$DEST/" "$BASE/repositorio/"

echo "== Comprimiendo"
paso "$NOMBRE.tar.gz" tar -czf "$DEST.tar.gz" -C "$DIST" --exclude '.DS_Store' "$NOMBRE"
du -sh "$DEST" "$DEST.tar.gz"

echo
if (( ${#FALLAS} )); then
  echo "TERMINÓ CON ${#FALLAS} PROBLEMA(S):"; printf '  - %s\n' "${FALLAS[@]}"
else
  echo "LISTO: $DEST.tar.gz"
fi
