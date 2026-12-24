# Cambios de Cabrita respecto de GoatTracker 2.76 «Silver Fork»

Modificaciones hechas por Esteban Sebastiani en diciembre de 2026. Cada archivo
modificado lleva una nota al principio; los archivos nuevos llevan su propio aviso.
Las rutas de las tablas son relativas a `goattracker2/`.

## Archivos nuevos

| Archivo | Qué hace |
|---|---|
| `src/gskin.m`, `src/gskin.h` | Interfaz para macOS: dibujo de la grilla (Retina, temas, paneles), menús, ventanas de Preferencias, Ajustes del proyecto, Acerca de, Importar MIDI, Verificar proyecto y Exportar WAV; teclado en castellano; apertura desde el Finder. |
| `src/gcabrita.c`, `src/gcabrita.h` | Ajustes por proyecto (bloque `CBRT` al final del .sng), afinación según el reloj, tempos naturales y tempo libre, chequeo de notas fuera de rango. |
| `src/gverif.c`, `src/gverif.h` | Emulador 6502 que corre el reproductor del .sid exportado: tiempo de CPU, «ADSR bug», duración. |
| `src/cabrita-sid.cpp` | Herramienta que mide un .sid y lo graba a WAV con reSID. |

## Archivos modificados

| Archivo | Cambio |
|---|---|
| `src/goattrk2.c`, `src/goattrk2.h` | Nombre del programa; ajustes por proyecto; apertura de archivos; seguir la reproducción por defecto; edición con el mouse; botones de reproducción; cambio de tempo inicial; corrección de un desborde con rutas largas. |
| `src/gconsole.c` | Integración con la interfaz nueva: dibujo, márgenes, mouse, texto UTF-8, menús. |
| `src/gdisplay.c` | Paneles de la pantalla principal, textos traducibles, botones de reproducción. |
| `src/ghelp.c` | Ayuda en castellano y en dos columnas. |
| `src/gfile.c` | Selector de archivos nativo de macOS. |
| `src/gpattern.c` | La ñ continúa la fila de notas. |
| `src/gplay.c` | La reproducción frena sola cuando los tres canales terminan en un patrón de silencio que se repite solo, sin chasquido al frenar. |
| `src/gsong.c` | Guarda y lee el bloque de ajustes del proyecto. |
| `src/greloc.c`, `src/gt2reloc.c` | gt2reloc respeta sus opciones y los ajustes del proyecto; reproductor con orden de escritura seguro; tempo libre por CIA; textos traducibles; correcciones de opciones `-I` y `-J`. |
| `src/gsid.cpp`, `src/gsid.h` | Orden de escritura del SID sin «ADSR bug» por defecto (`CABRITA_ORDEN_CLASICO=1` vuelve al original). |
| `src/gsound.c`, `src/bme/bme_snd.c`, `src/bme/bme_snd.h` | El editor llama al reproductor al mismo ritmo que el .sid exportado. |
| `src/bme/bme_gfx.c` | Profundidad de color de 32 bits para la interfaz nueva. |
| `src/makefile`, `src/makefile.common` | Compila los archivos nuevos y `cabrita-sid`. |

## Fuera de `goattracker2/`

- `empaquetar-app.sh`: arma `Cabrita.app` (bibliotecas SDL adentro, tipos de documento, idiomas, firma).
- `empaquetar-dmg.sh`: arma el instalador `.dmg` con la app y el código fuente.
- `preparar-fuente.sh`: arma la carpeta y el `.tar.gz` del código fuente.
- `recursos/`: ícono (`cabrita.svg`, `cabrita.icns`) y aviso de licencia (`AVISO.txt`).
- `herramientas/`: utilidades de medición (`gt2wav.c`, `espectro.c`, `altura.c`) y `svg2icns.swift`.
