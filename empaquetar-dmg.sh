#!/bin/zsh
# Arma el instalador distribucion/Cabrita-VERSION.dmg: la app, un acceso a
# Aplicaciones para arrastrarla, un LÉEME (en castellano y en inglés) y el código fuente completo (la GPL pide
# ofrecerlo junto con el programa). Si falta el código fuente, lo arma.
#
# Uso:  ./empaquetar-dmg.sh                (después de ./empaquetar-app.sh)
#       FIRMA="Developer ID Application: …" ./empaquetar-dmg.sh   (firma también el .dmg)
# No corta ante un error: sigue y al final lista lo que falló.

BASE="${0:A:h}"
VERSION="0.3"
APP="$BASE/Cabrita.app"
DIST="$BASE/distribucion"
FUENTE="$DIST/cabrita-$VERSION-fuente.tar.gz"
DMG="$DIST/Cabrita-$VERSION.dmg"

FALLAS=()
paso() {
  local d="$1"; shift
  if "$@"; then echo "  ok  $d"; else echo "  ERR $d"; FALLAS+=("$d"); fi
}

echo "== Preparando"
[[ -d "$APP" ]] || { echo "  falta Cabrita.app: correr antes ./empaquetar-app.sh"; FALLAS+=("falta Cabrita.app"); }
[[ -e "$FUENTE" ]] || paso "código fuente" "$BASE/preparar-fuente.sh" >/dev/null
mkdir -p "$DIST"
if [[ -e "$DMG" ]]; then
  TS=$(date +%Y%m%d-%H%M%S); mkdir -p "$BASE/_backups"
  paso "dmg anterior a _backups" mv "$DMG" "$BASE/_backups/Cabrita-$VERSION.dmg.bak-$TS"
fi
TMP=$(mktemp -d)
VOL="$TMP/Cabrita"
mkdir -p "$VOL"

echo "== Contenido"
paso "Cabrita.app" ditto "$APP" "$VOL/Cabrita.app"
paso "acceso a Aplicaciones" ln -s /Applications "$VOL/Aplicaciones"
paso "código fuente" cp "$FUENTE" "$VOL/"
cat > "$VOL/LÉEME.txt" <<TXT
Cabrita $VERSION — tracker para el SID de la Commodore 64, para Mac con Apple Silicon
y macOS 11 o posterior.
(In English: READ ME.txt)

INSTALAR
Arrastrá Cabrita.app a la carpeta Aplicaciones.

LA PRIMERA VEZ
Si macOS dice que no puede verificar al desarrollador, abrí Configuración del
Sistema > Privacidad y seguridad, y en la parte de abajo hacé clic en «Abrir igual».

CÓDIGO FUENTE Y LICENCIA
Cabrita es software libre (GPL v2 o posterior), derivado de GoatTracker 2.76
(© Lasse Öörni y colaboradores). El código fuente completo está en
cabrita-$VERSION-fuente.tar.gz, con las instrucciones para compilarlo en README.md,
y en https://github.com/esteban1982s/cabrita.
El aviso de licencia está en Cabrita > Acerca de Cabrita > Ver licencia.
TXT
cat > "$VOL/READ ME.txt" <<TXT
Cabrita $VERSION — a tracker for the Commodore 64 SID, for Apple Silicon Macs with
macOS 11 or later.
(En castellano: LÉEME.txt)

INSTALL
Drag Cabrita.app to the Applications folder ("Aplicaciones" in this window).

THE FIRST TIME
If macOS says it cannot verify the developer, open System Settings > Privacy &
Security and, near the bottom, click "Open Anyway".

SOURCE CODE AND LICENSE
Cabrita is free software (GPL v2 or later), derived from GoatTracker 2.76
(© Lasse Öörni and contributors). The complete source code is in
cabrita-$VERSION-fuente.tar.gz, with build instructions in README.md, and at
https://github.com/esteban1982s/cabrita.
The license notice is in Cabrita > About Cabrita > View License.
TXT
echo "  ok  LÉEME.txt y READ ME.txt"
paso "ícono del volumen" cp "$BASE/recursos/cabrita.icns" "$VOL/.VolumeIcon.icns"
SetFile -a C "$VOL" 2>/dev/null

echo "== Imagen de disco"
paso "Cabrita-$VERSION.dmg" hdiutil create -quiet -volname "Cabrita $VERSION" -srcfolder "$VOL" \
  -fs HFS+ -format UDZO -imagekey zlib-level=9 "$DMG"
if [[ -n "$FIRMA" && -e "$DMG" ]]; then
  paso "firma del dmg" codesign --force --timestamp --sign "$FIRMA" "$DMG"
fi
paso "verificación del dmg" hdiutil verify -quiet "$DMG"
rm -rf "$TMP"
ls -lh "$DMG" 2>/dev/null | awk '{print "  " $5 "  " $9}'

echo
if (( ${#FALLAS} )); then
  echo "TERMINÓ CON ${#FALLAS} PROBLEMA(S):"; printf '  - %s\n' "${FALLAS[@]}"
else
  echo "LISTO: $DMG"
fi
