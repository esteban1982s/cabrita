# Cabrita

Cabrita es un tracker de música para el chip de sonido SID de la Commodore 64,
nativo para Mac con Apple Silicon. Está basado en **GoatTracker 2.76 «Silver Fork»**
(© Lasse Öörni y colaboradores) y es software libre bajo la licencia **GPL v2 o posterior**.

*English below.*

## Qué agrega Cabrita

- Interfaz nueva para macOS: pantalla Retina, cinco temas de color, menús nativos,
  ventanas de Preferencias, Ajustes del proyecto y Acerca de; castellano o inglés según
  el idioma del sistema.
- Ajustes guardados dentro de cada proyecto (.sng): reloj PAL/NTSC, chip 6581/8580,
  afinación del la4, velocidad, hard restart y tempo.
- Tempos naturales de la Commodore (cuadros enteros por fila, o dos alternados) y,
  si se pide, tempo libre exacto con el temporizador CIA.
- Afinación correcta en NTSC y orden de escritura del SID sin «ADSR bug».
- Importar MIDI, Verificar proyecto (CPU, ataques demorados, notas fuera de rango,
  duración) y Exportar WAV con el reproductor 6502 real: suena igual que el .sid.
- Abrir con doble clic desde el Finder, arrastrar archivos, Abrir reciente.
- Teclado en castellano (ñ y º), botones de reproducción y edición con el mouse.

La lista detallada de cambios está en [CAMBIOS.md](CAMBIOS.md).

Código fuente y versiones: https://github.com/esteban1982s/cabrita

## Compilar

Hace falta una Mac con Apple Silicon, las herramientas de línea de comandos de Xcode
y [Homebrew](https://brew.sh).

```bash
xcode-select --install
brew install sdl12-compat sdl2-compat sdl3
cd goattracker2/src && make CC=clang CXX=clang++
cd ../.. && ./empaquetar-app.sh
```

`empaquetar-app.sh` arma `Cabrita.app` con las bibliotecas SDL adentro. Después,
`./empaquetar-dmg.sh` arma el instalador `.dmg` con la app y este código fuente.

## Licencia

Cabrita © 2026 Esteban Sebastiani. GoatTracker © Lasse Öörni y colaboradores.
reSID / reSID-fp © Dag Lem y Antti S. Lankila. Licencia GPL v2 o posterior: ver
[goattracker2/copying](goattracker2/copying) y [recursos/AVISO.txt](recursos/AVISO.txt).
Las bibliotecas SDL 3, sdl2-compat y sdl12-compat (Sam Lantinga y colaboradores)
tienen licencia zlib.

---

# Cabrita (English)

Cabrita is a music tracker for the Commodore 64 SID chip, native for Apple Silicon
Macs. It is based on **GoatTracker 2.76 “Silver Fork”** (© Lasse Öörni and
contributors) and is free software under the **GPL v2 or later**.

It adds a new macOS interface (Retina, color themes, native menus and windows,
Spanish or English following the system language), per-song settings, natural C64
tempos plus an optional exact CIA-timer tempo, correct NTSC tuning, an ADSR-bug-free
SID write order, MIDI import, a song checker and WAV export that run the real 6502
player, Finder integration, Spanish keyboard support and mouse editing. See
[CAMBIOS.md](CAMBIOS.md) (in Spanish) for the full list of changes.

To build: install the Xcode command line tools and Homebrew, then run the commands
above. Licence: GPL v2 or later (see `goattracker2/copying`).
