# Cabrita

Cabrita es un tracker de música para el chip de sonido SID de la Commodore 64,
nativo para Mac con Apple Silicon. Está basado en **GoatTracker 2.76 «Silver Fork»**
(© Lasse Öörni y colaboradores) y es software libre bajo la licencia **GPL v2 o posterior**.

*English below.*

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

Cabrita is a music tracker for the Commodore 64 SID chip, native for Apple Silicon
Macs. It is based on **GoatTracker 2.76 “Silver Fork”** (© Lasse Öörni and
contributors) and is free software under the **GPL v2 or later**.

What it adds:

- A new macOS interface: Retina, color themes, native menus and windows, Spanish or
  English following the system language, Finder integration, Spanish keyboard support
  and mouse editing.
- Three-voice projects (one SID) or six-voice projects (two SIDs in stereo), exported to a
  single .sid. Six-voice songs use the GoatTracker Stereo format.
- Up to 127 instruments per project (GoatTracker: 63).
- SID emulation with the current reSIDfp engine (libresidfp 1.3.1), in the editor and in WAV
  export.
- Mute and solo per channel, with solos that add up, plus master mute and solo buttons.
- Safe saving: a power cut or a full disk does not leave a half-written project. If Cabrita
  is closed abruptly, it offers to recover the unsaved changes the next time it opens.
- Per-project settings, natural C64 tempos plus an optional exact CIA-timer tempo, correct
  NTSC tuning and an ADSR-bug-free SID write order.
- MIDI import, a project checker and WAV export that run the real 6502 player.

See [CAMBIOS.md](CAMBIOS.md) (in Spanish) for the full list of changes.

Compatibility: Apple Silicon Macs (no Intel version), macOS 11 or later. Tested on macOS 27;
earlier versions are untested so far. It opens GoatTracker 2 songs. Projects with 64 or more instruments only open in Cabrita 0.3 or later.

To build: install the Xcode command line tools and Homebrew, then run the commands
above. Licence: GPL v2 or later (see `goattracker2/copying`).
