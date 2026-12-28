#!/bin/zsh
# Arma Cabrita.app (nativo Apple Silicon; basado en GoatTracker 2.76) a partir del binario compilado
# en goattracker2/linux/goattrk2 y las bibliotecas SDL de bibliotecas/ (compilar-sdl.sh: macOS 11 o
# posterior) o, si no están, las de Homebrew (solo para el macOS de esta Mac).
#
# Cadena de SDL: goattrk2 -> libSDL-1.2.0 (sdl12-compat)
#                        -> libSDL2-2.0.0 (sdl2-compat, cargada en ejecución)
#                        -> libSDL3 (sdl3, cargada en ejecución)
# Las tres van dentro de la app, así no depende de Homebrew.
#
# Uso:  ./empaquetar-app.sh      (desde esta carpeta)
# No corta ante un error: sigue y al final lista lo que falló.

BASE="${0:A:h}"
APP="$BASE/Cabrita.app"
BIN="$BASE/goattracker2/linux/goattrk2"
REC="$BASE/recursos"
VERSION="0.3"

SDL12="$(brew --prefix sdl12-compat)/lib/libSDL-1.2.0.dylib"
SDL2="$(brew --prefix sdl2-compat)/lib/libSDL2-2.0.0.dylib"
SDL3="$(brew --prefix sdl3)/lib/libSDL3.dylib"
if [[ -e "$BASE/bibliotecas/lib/libSDL-1.2.0.dylib" ]]; then
  SDL12="$BASE/bibliotecas/lib/libSDL-1.2.0.dylib"
  SDL2="$BASE/bibliotecas/lib/libSDL2-2.0.0.dylib"
  SDL3="$BASE/bibliotecas/lib/libSDL3.dylib"
fi

FALLAS=()
paso() {  # paso "descripción" comando...
  local d="$1"; shift
  if "$@"; then echo "  ok  $d"; else echo "  ERR $d"; FALLAS+=("$d"); fi
}

echo "== Preparando"
for f in "$BIN" "$SDL12" "$SDL2" "$SDL3" "$REC/cabrita.icns"; do
  [[ -e "$f" ]] || { echo "  falta: $f"; FALLAS+=("falta $f"); }
done

# Si ya hay una app armada, se mueve a _backups (no se borra)
if [[ -e "$APP" ]]; then
  TS=$(date +%Y%m%d-%H%M%S)
  mkdir -p "$BASE/_backups"
  paso "app anterior a _backups/Cabrita.app.bak-$TS" mv "$APP" "$BASE/_backups/Cabrita.app.bak-$TS"
fi

MAC="$APP/Contents/MacOS"
FW="$APP/Contents/Frameworks"
RES="$APP/Contents/Resources"
mkdir -p "$MAC" "$FW" "$RES"

echo "== Copiando"
# El editor es el ejecutable principal (Contents/MacOS/Cabrita); goattrk2 queda como enlace
paso "editor (Cabrita)"        cp "$BIN" "$MAC/Cabrita"
paso "enlace goattrk2"         ln -sf Cabrita "$MAC/goattrk2"
# Verificar proyecto y Exportar WAV: exportador y reproductor 6502 real, junto al editor
paso "exportador gt2reloc"     cp "$BASE/goattracker2/linux/gt2reloc" "$MAC/gt2reloc"
paso "medidor cabrita-sid"     cp "$BASE/goattracker2/linux/cabrita-sid" "$MAC/cabrita-sid"
paso "libSDL-1.2.0.dylib"      cp -L "$SDL12" "$FW/libSDL-1.2.0.dylib"
paso "libSDL2-2.0.0.dylib"     cp -L "$SDL2"  "$FW/libSDL2-2.0.0.dylib"
paso "libSDL3.dylib"           cp -L "$SDL3"  "$FW/libSDL3.dylib"
chmod u+w "$FW"/*.dylib "$MAC/Cabrita" "$MAC/gt2reloc" "$MAC/cabrita-sid"
paso "ícono cabrita.icns" cp "$REC/cabrita.icns" "$RES/"
[[ -e "$BASE/goattracker2/goat_tracker_commands.pdf" ]] && cp "$BASE/goattracker2/goat_tracker_commands.pdf" "$RES/"
paso "aviso y licencia GPL" cp "$REC/AVISO.txt" "$RES/AVISO.txt"
# Idiomas: castellano e inglés (macOS elige según el idioma del sistema)
for lp in es en; do
  mkdir -p "$RES/$lp.lproj"
done
printf '"CFBundleDisplayName" = "Cabrita";\n"CFBundleName" = "Cabrita";\n"NSHumanReadableCopyright" = "Cabrita © 2026 Esteban Sebastiani. GoatTracker © Lasse Öörni y colaboradores. Licencia GPL v2 o posterior.";\n' > "$RES/es.lproj/InfoPlist.strings"
printf '"CFBundleDisplayName" = "Cabrita";\n"CFBundleName" = "Cabrita";\n"NSHumanReadableCopyright" = "Cabrita © 2026 Esteban Sebastiani. GoatTracker © Lasse Öörni and contributors. GPL v2 or later.";\n' > "$RES/en.lproj/InfoPlist.strings"
echo "  ok  idiomas es / en"

echo "== Apuntando bibliotecas a la app"
# sdl12-compat busca libSDL2-2.0.0.dylib junto a sí misma (@loader_path),
# y sdl2-compat busca libSDL3.dylib junto a sí misma: por eso van juntas en Frameworks.
for l in libSDL-1.2.0.dylib libSDL2-2.0.0.dylib libSDL3.dylib; do
  paso "id de $l" install_name_tool -id "@executable_path/../Frameworks/$l" "$FW/$l" 2>/dev/null
done
VIEJA=$(otool -L "$MAC/Cabrita" | awk '/libSDL-1.2/{print $1}')
paso "Cabrita -> Frameworks/libSDL-1.2.0.dylib" \
  install_name_tool -change "$VIEJA" "@executable_path/../Frameworks/libSDL-1.2.0.dylib" "$MAC/Cabrita" 2>/dev/null
VIEJA=$(otool -L "$MAC/gt2reloc" | awk '/libSDL-1.2/{print $1}')
[[ -n "$VIEJA" ]] && paso "gt2reloc -> Frameworks/libSDL-1.2.0.dylib" \
  install_name_tool -change "$VIEJA" "@executable_path/../Frameworks/libSDL-1.2.0.dylib" "$MAC/gt2reloc" 2>/dev/null
# la ruta a bibliotecas/ solo sirve para correr goattracker2/linux/ sin la app
for b in Cabrita gt2reloc; do
  install_name_tool -delete_rpath "@executable_path/../../bibliotecas/lib" "$MAC/$b" 2>/dev/null
done
# macOS mínimo: el mayor que pida cualquiera de los archivos (es lo que declara la app)
MINIMO=$(for b in "$MAC/Cabrita" "$MAC/gt2reloc" "$MAC/cabrita-sid" "$FW"/*.dylib; do
  otool -l "$b" | awk '/minos/{print $2}'; done | sort -t. -k1,1n -k2,2n | tail -1)
echo "  macOS mínimo: $MINIMO"

echo "== Info.plist"
cat > "$APP/Contents/Info.plist" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
	<key>CFBundleDevelopmentRegion</key>	<string>en</string>
	<key>CFBundleLocalizations</key>	<array><string>es</string><string>en</string></array>
	<key>CFBundleExecutable</key>		<string>Cabrita</string>
	<key>CFBundleIconFile</key>		<string>cabrita.icns</string>
	<key>CFBundleIdentifier</key>		<string>ar.esteban.cabrita</string>
	<key>CFBundleInfoDictionaryVersion</key>	<string>6.0</string>
	<key>CFBundleName</key>			<string>Cabrita</string>
	<key>CFBundleDisplayName</key>		<string>Cabrita</string>
	<key>CFBundlePackageType</key>		<string>APPL</string>
	<key>CFBundleShortVersionString</key>	<string>$VERSION</string>
	<key>CFBundleVersion</key>		<string>$VERSION</string>
	<key>CFBundleGetInfoString</key>	<string>Cabrita $VERSION, tracker para el SID (basado en GoatTracker 2.76)</string>
	<key>NSHumanReadableCopyright</key>	<string>Cabrita © 2026 Esteban Sebastiani. GoatTracker © Lasse Öörni y colaboradores. Licencia GPL v2 o posterior.</string>
	<key>LSMinimumSystemVersion</key>	<string>$MINIMO</string>
	<key>LSArchitecturePriority</key>	<array><string>arm64</string></array>
	<key>CFBundleDocumentTypes</key>
	<array>
		<dict>
			<key>CFBundleTypeName</key>	<string>Proyecto de Cabrita</string>
			<key>CFBundleTypeRole</key>	<string>Editor</string>
			<key>LSHandlerRank</key>	<string>Owner</string>
			<key>LSItemContentTypes</key>	<array><string>ar.esteban.cabrita.sng</string></array>
		</dict>
		<dict>
			<key>CFBundleTypeName</key>	<string>Instrumento de Cabrita</string>
			<key>CFBundleTypeRole</key>	<string>Editor</string>
			<key>LSHandlerRank</key>	<string>Owner</string>
			<key>LSItemContentTypes</key>	<array><string>ar.esteban.cabrita.ins</string></array>
		</dict>
	</array>
	<key>UTExportedTypeDeclarations</key>
	<array>
		<dict>
			<key>UTTypeIdentifier</key>	<string>ar.esteban.cabrita.sng</string>
			<key>UTTypeDescription</key>	<string>Proyecto de Cabrita / GoatTracker</string>
			<key>UTTypeConformsTo</key>	<array><string>public.data</string></array>
			<key>UTTypeTagSpecification</key>	<dict><key>public.filename-extension</key><array><string>sng</string></array></dict>
		</dict>
		<dict>
			<key>UTTypeIdentifier</key>	<string>ar.esteban.cabrita.ins</string>
			<key>UTTypeDescription</key>	<string>Instrumento de Cabrita / GoatTracker</string>
			<key>UTTypeConformsTo</key>	<array><string>public.data</string></array>
			<key>UTTypeTagSpecification</key>	<dict><key>public.filename-extension</key><array><string>ins</string></array></dict>
		</dict>
	</array>
	<key>NSHighResolutionCapable</key>	<true/>
	<key>NSPrincipalClass</key>		<string>NSApplication</string>
</dict>
</plist>
EOF
paso "Info.plist válido" plutil -lint -s "$APP/Contents/Info.plist"

# Firma: ad-hoc (solo para esta Mac) salvo que FIRMA tenga una identidad
# "Developer ID Application: …" del llavero; con ella se firma con runtime endurecido
# y sello de tiempo, como pide la notarización de Apple.
#   FIRMA="Developer ID Application: Nombre (EQUIPO)" ./empaquetar-app.sh
xattr -cr "$APP" 2>/dev/null
if [[ -n "$FIRMA" ]]; then
  echo "== Firma Developer ID: $FIRMA"
  OPC=(--force --options runtime --timestamp --sign "$FIRMA")
else
  echo "== Firma (ad-hoc, local)"
  OPC=(--force --sign -)
fi
for l in "$FW"/*.dylib "$MAC/Cabrita" "$MAC/gt2reloc" "$MAC/cabrita-sid"; do
  paso "firma ${l:t}" codesign "${OPC[@]}" "$l" 2>/dev/null
done
paso "firma Cabrita.app" codesign "${OPC[@]}" "$APP" 2>/dev/null
paso "verificación de firma" codesign --verify --deep --strict "$APP" 2>/dev/null

echo "== Dependencias del editor"
otool -L "$MAC/Cabrita" | grep -i sdl
if otool -L "$MAC/Cabrita" "$MAC/gt2reloc" "$MAC/cabrita-sid" "$FW"/*.dylib | grep -q /opt/homebrew; then
  echo "  ERR todavía hay rutas a /opt/homebrew"; FALLAS+=("rutas a homebrew")
else
  echo "  ok  sin rutas a /opt/homebrew"
fi

echo
if (( ${#FALLAS} )); then
  echo "TERMINÓ CON ${#FALLAS} PROBLEMA(S):"; printf '  - %s\n' "${FALLAS[@]}"
else
  echo "LISTO: $APP"
fi
