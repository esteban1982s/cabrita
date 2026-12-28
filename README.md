# Cabrita

Cabrita es un tracker de música para el chip de sonido SID de la Commodore 64,
nativo para Mac con Apple Silicon. Está basado en **GoatTracker 2.76 «Silver Fork»**
(© Lasse Öörni y colaboradores) y es software libre bajo la licencia **GPL v2 o posterior**.

*[English below](#cabrita-english).*

## Qué agrega Cabrita

- Interfaz nueva para macOS: pantalla Retina, cinco temas de color, menús nativos,
  ventanas de Preferencias, Ajustes del proyecto y Acerca de; castellano o inglés según
  el idioma del sistema.
- Proyectos de tres voces (un SID) o de seis (dos SID en estéreo), que se exportan a un
  solo .sid. El formato de seis voces es el de GoatTracker Stereo.
- Hasta 127 instrumentos por proyecto (GoatTracker: 63).
- Emulación del SID con el motor reSIDfp actual (libresidfp 1.3.1), en el editor y al
  exportar WAV. Los motores de GoatTracker siguen disponibles en el editor.
- Mute y solo por canal, con solos que se suman, y botones generales de mute y de solo.
- Guardado seguro: un corte de luz o un disco lleno no dejan el proyecto a medio escribir.
  Si Cabrita se cierra de golpe, al volver a abrir ofrece recuperar los cambios sin guardar.
- Ajustes guardados dentro de cada proyecto (.sng): reloj PAL/NTSC, chip 6581/8580,
  afinación del la4, velocidad, hard restart y tempo.
- Tempos naturales de la Commodore (cuadros enteros por fila, o dos alternados) y,
  si se pide, tempo libre exacto con el temporizador CIA.
- Afinación correcta en NTSC y orden de escritura del SID sin «ADSR bug».
- Importar MIDI, Verificar proyecto (CPU, ataques demorados, notas fuera de rango,
  duración) y Exportar WAV con el reproductor 6502 real: suena igual que el .sid.
  Verificar proyecto marca en rojo, en la grilla, las notas que atacan tarde y las filas
  de la tabla de filtro que se pasan de rango.
- Abrir con doble clic desde el Finder, arrastrar archivos, Abrir reciente.
- Teclado en castellano (ñ y º), botones de reproducción y edición con el mouse.

La lista detallada de cambios está en [CAMBIOS.md](CAMBIOS.md).

Código fuente y versiones: https://github.com/esteban1982s/cabrita

## Compatibilidad

- Mac con Apple Silicon y macOS 11 o posterior. Probada en macOS 27; de las versiones
  anteriores todavía no hay pruebas. No hay versión para Intel.
- Abre los proyectos de GoatTracker 2. Hasta 63 instrumentos, guarda con el formato de
  GoatTracker. Con 64 o más el proyecto solo se abre en Cabrita 0.3 o posterior: GoatTracker
  no lo reconoce. El .sid exportado funciona en cualquier caso.

## Compilar

Hace falta una Mac con Apple Silicon, las herramientas de línea de comandos de Xcode
y [Homebrew](https://brew.sh).

```bash
xcode-select --install
brew install sdl12-compat sdl2-compat sdl3
cd goattracker2/src && make CC=clang CXX=clang++
cd ../.. && ./empaquetar-app.sh
```

Así queda una app para la versión de macOS de esa Mac. Para que sirva desde macOS 11,
antes de `make` hay que compilar las bibliotecas SDL con `./compilar-sdl.sh` (al principio
del script dice qué archivos bajar; también hace falta CMake).

`empaquetar-app.sh` arma `Cabrita.app` con las bibliotecas SDL adentro. Después,
`./empaquetar-dmg.sh` arma el instalador `.dmg` con la app y este código fuente.

## Licencia

Cabrita © 2026 Esteban Sebastiani. GoatTracker © Lasse Öörni y colaboradores.
reSID / reSID-fp © Dag Lem y Antti S. Lankila. libresidfp © Dag Lem, Antti S. Lankila,
Leandro Nini y colaboradores ([proyecto libsidplayfp](https://github.com/libsidplayfp/libresidfp)).
Los reproductores de dos SID son de GoatTracker Stereo 2.77. Licencia GPL v2 o posterior: ver
[goattracker2/copying](goattracker2/copying) y [recursos/AVISO.txt](recursos/AVISO.txt).
Las bibliotecas SDL 3, sdl2-compat y sdl12-compat (Sam Lantinga y colaboradores)
tienen licencia zlib.

---

# Cabrita (English)

Cabrita is a music tracker for the SID, the sound chip of the Commodore 64, native for
Apple Silicon Macs. It is based on **GoatTracker 2.76 “Silver Fork”** (© Lasse Öörni and
contributors) and is free software under the **GPL v2 or later**.

## What Cabrita adds

- A new macOS interface: Retina screen, five color themes, native menus, windows for
  Preferences, Project Settings and About; Spanish or English following the system language.
- Projects with three voices (one SID) or six (two SIDs in stereo), exported to a single
  .sid. The six-voice format is GoatTracker Stereo's.
- Up to 127 instruments per project (GoatTracker: 63).
- SID emulation with the current reSIDfp engine (libresidfp 1.3.1), in the editor and when
  exporting WAV. GoatTracker's engines are still available in the editor.
- Mute and solo per channel, with solos that add up, and master mute and solo buttons.
- Safe saving: a power cut or a full disk does not leave a half-written project. If Cabrita
  closes abruptly, it offers to recover the unsaved changes the next time it opens.
- Settings stored inside each project (.sng): PAL/NTSC clock, 6581/8580 chip, tuning of A4,
  speed, hard restart and tempo.
- The Commodore's natural tempos (whole frames per row, or two alternating values) and, on
  request, an exact free tempo using the CIA timer.
- Correct tuning in NTSC and a SID write order free of the “ADSR bug”.
- Import MIDI, Check Project (CPU, late attacks, out-of-range notes, duration) and Export WAV
  with the real 6502 player: it sounds the same as the .sid. Check Project marks in red, in the
  grid, the notes that start late and the filter table rows that go out of range.
- Open with a double click from the Finder, drag files in, Open Recent.
- Spanish keyboard (ñ and º), playback buttons and mouse editing.

The detailed list of changes is in [CHANGES.md](CHANGES.md).

Source code and releases: https://github.com/esteban1982s/cabrita

## Compatibility

- Apple Silicon Macs with macOS 11 or later. Tested on macOS 27; earlier versions have not
  been tested yet. There is no Intel version.
- It opens GoatTracker 2 projects. Up to 63 instruments, it saves in GoatTracker's format.
  With 64 or more, the project only opens in Cabrita 0.3 or later: GoatTracker does not
  recognize it. The exported .sid works in any case.

## Building

You need an Apple Silicon Mac, the Xcode command line tools and [Homebrew](https://brew.sh).

```bash
xcode-select --install
brew install sdl12-compat sdl2-compat sdl3
cd goattracker2/src && make CC=clang CXX=clang++
cd ../.. && ./empaquetar-app.sh
```

This gives an app for the macOS version of that Mac. For one that works from macOS 11 on,
build the SDL libraries with `./compilar-sdl.sh` before running `make`: it takes the folder with
the official archives SDL3-3.4.22, sdl2-compat-2.32.74 and sdl12-compat-1.2.78 (`.tar.gz`, from
https://github.com/libsdl-org) and also needs CMake.

`empaquetar-app.sh` builds `Cabrita.app` with the SDL libraries inside. Then
`./empaquetar-dmg.sh` builds the `.dmg` installer with the app and this source code.

## Licence

Cabrita © 2026 Esteban Sebastiani. GoatTracker © Lasse Öörni and contributors.
reSID / reSID-fp © Dag Lem and Antti S. Lankila. libresidfp © Dag Lem, Antti S. Lankila,
Leandro Nini and contributors ([libsidplayfp project](https://github.com/libsidplayfp/libresidfp)).
The two-SID players come from GoatTracker Stereo 2.77. GPL v2 or later: see
[goattracker2/copying](goattracker2/copying) and [recursos/AVISO.txt](recursos/AVISO.txt).
The SDL 3, sdl2-compat and sdl12-compat libraries (Sam Lantinga and contributors) are under
the zlib licence.
