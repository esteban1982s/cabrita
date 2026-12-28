# Cambios de Cabrita respecto de GoatTracker 2.76 «Silver Fork»

*In English: [CHANGES.md](CHANGES.md).*

Modificaciones hechas por Esteban Sebastiani en diciembre de 2026. Cada archivo
modificado lleva una nota al principio; los archivos nuevos llevan su propio aviso.
Las rutas de las tablas son relativas a `goattracker2/`.

## Archivos nuevos

| Archivo | Qué hace |
|---|---|
| `src/gskin.m`, `src/gskin.h` | Interfaz para macOS: dibujo de la grilla (Retina, temas, paneles), menús, ventanas de Preferencias, Ajustes del proyecto, Acerca de, Importar MIDI, Verificar proyecto y Exportar WAV; teclado en castellano; apertura desde el Finder. |
| `src/gcabrita.c`, `src/gcabrita.h` | Ajustes por proyecto (bloque `CBRT` al final del .sng), afinación según el reloj, tempos naturales y tempo libre, chequeo de notas fuera de rango. |
| `src/grecover.c`, `src/grecover.h` | Copias de recuperación del proyecto con cambios sin guardar. |
| `src/gverif.c`, `src/gverif.h` | Emulador 6502 que corre el reproductor del .sid exportado: tiempo de CPU, «ADSR bug», duración. |
| `src/cabrita-sid.cpp` | Herramienta que mide un .sid y lo graba a WAV con reSID (en estéreo si el .sid tiene dos SID). |
| `src/player2.s`, `src/altplayer2.s` | Reproductores para dos SID, tomados sin cambios de GoatTracker Stereo 2.77 (Cadaver). |
| `src/libresidfp/` | libresidfp 1.3.1, el motor reSIDfp actual (Leandro Nini y colaboradores), con un agregado marcado. |

## Seis voces (dos SID)

Un mismo Cabrita abre proyectos de tres voces (un SID) y de seis (dos SID, como GoatTracker Stereo
2.77 de Cadaver, con el mismo formato .sng). Las voces 1-3 van al primer SID y las 4-6 al segundo,
cada uno con su filtro; se escuchan a la izquierda y a la derecha. Los proyectos de tres voces quedan
exactamente como antes (exportación, sonido y pantalla verificados byte a byte).

- `MAX_CHN` es 6 y `numchannels` (en `gsong.c`) dice cuántas voces tiene el proyecto: 3 o 6, según las
  listas de orden que trae el archivo. Los recorridos de canales usan `numchannels`.
- Motor: `gplay.c` escribe las voces 4-6 y el segundo filtro en `sidreg2`; `gsid.cpp` emula el segundo
  chip (`sid_fillbuffer2`); `gsound.c` abre el audio en estéreo.
- Exportación: con seis voces `greloc.c` usa `player2.s` / `altplayer2.s`, escribe un PSID v3 con la
  dirección del segundo SID ($D500 por defecto; `-L` con ocho cifras, p. ej. `-LD420D400`, la cambia) y el
  modelo de los dos chips.
- Pantalla: con seis voces la grilla pasa de 100 x 37 a 145 x 40; los canales 4-6 van al lado de los
  primeros y la lista de orden tiene seis filas (`gconsole.c` traduce las coordenadas del editor).
- Ajustes del proyecto: «3 voces · 1 SID / 6 voces · 2 SID» pasa el proyecto de una a otra. Las voces
  nuevas arrancan con un patrón vacío propio. Al pasar a tres, avisa si las voces 4-6 tienen notas y las
  deja de lado: volviendo a seis antes de guardar o de abrir otro proyecto, vuelven como estaban.
- `gverif.c` sigue las seis envolventes; `cabrita-sid` graba el WAV en estéreo.
- `sngspli2.c` e `ins2snd2.c` siguen siendo de tres voces.

## Hasta 127 instrumentos

GoatTracker admite 63 instrumentos (01-3F); Cabrita admite 127 (01-7F). Hasta 63, el `.sng` y el `.sid`
salen como antes (verificado byte a byte con los cinco tracks de `tracks/`).

- `MAX_INSTR` es 128. El instrumento 3F sigue siendo el que, con AD de 02 o más y sin tabla de onda, fija
  el tempo inicial (`TEMPO_INSTR`), aunque ya no sea el último.
- Proyecto: con 64 instrumentos o más el `.sng` empieza con `CBS5` en lugar de `GTS5` (el resto del formato
  no cambia), para que GoatTracker no lo abra: leería los instrumentos 64 en adelante fuera de su memoria.
  Cabrita abre los dos. «Optimizar» compacta los instrumentos 1-7F sin mover el 3F.
- `.sid`: en los patrones empaquetados el cambio de instrumento ocupa los bytes 01-3F. Si el `.sid` lleva
  más de 63 instrumentos, `greloc.c` escribe 3F seguido del número (`BIGINSTR`), y los cuatro
  reproductores (`player.s`, `player2.s`, `altplayer.s`, `altplayer2.s`) leen ese byte de más. Sin
  `BIGINSTR`, el reproductor queda igual que antes.
- `portar/sngkit.py` acepta hasta 127 instrumentos y `portar/leersng.py` lee `CBS5`.
- Atención: en la primera app armada con este cambio el editor todavía no llegaba a los instrumentos 64 a 127
  (ver «Compilación: objetos viejos»); quedó resuelto el mismo día con la recompilación completa.
- Esteban lo probó en la app el 2026-12-28: con la tecla + el número de instrumento pasa del 3F al 40.

## Verificar proyecto: ubicación de los ataques demorados y filtro que da la vuelta

- Ataques demorados: `gverif.c` anota la voz y el cuadro de cada uno (`eventos=` en `cabrita-sid
  --verificar`). `gt2reloc --filas tema.sng cuadros` corre el reproductor del editor sin sonido y dice qué
  fila lee cada voz en cada cuadro; la nota que suena en un cuadro F es la última fila leída hasta F - 2
  (el hard restart y el arranque del `.sid`). Medido con todos los ataques de los cinco tracks: ubica bien
  entre el 99,6 y el 100 %. La ventana dice dónde está el primero y las notas quedan en rojo en la grilla
  hasta la verificación siguiente, o hasta que se cambia esa nota o su instrumento en la fila.
- La ventana ahora cuenta los ataques demorados de las seis voces (antes sumaba solo las voces 1-3).
- La ventana quedaba en «midiendo» si no se tocaba nada: el resultado solo se buscaba cuando había otro
  evento de la interfaz pendiente. Ahora se busca en cada vuelta del editor y la grilla se redibuja.
- Filtro: `cabrita_checkfilter` (`gcabrita.c`) sigue la tabla de filtro desde cada instrumento y cada
  comando A, con el corte que lleva, y marca las filas de modulación que lo llevan más allá de 00 o de FF
  (el corte da la vuelta y el sonido se abre o se cierra de golpe). Se calcula al dibujar, así que la
  fila queda en rojo en la tabla mientras se edita; Verificar proyecto lo informa en su propia fila.
- Los textos de la ventana con «patrón» o comillas se veían mal (`%s` con texto UTF-8): corregido.
- Se probó también marcar los ataques con chasquido (el volumen sube sin forma de onda): no sirve, porque
  el primer cuadro de prueba que GoatTracker usa por defecto da ese patrón en cientos de notas de
  proyectos que suenan bien. No se incluyó.
- Para probar sin ventanas: `CABRITA_PROBAR_MARCAS="pp:rr,..."` marca filas en la grilla (con
  `CABRITA_CAPTURA`).

## Rendimiento del audio en Apple Silicon (2026-12-27)

Medido con una prueba que corre el camino de audio del editor sin dispositivo (dos SID, reSID-fp con
remuestreo, 44 100 Hz) en un núcleo rápido; en la app el hilo de audio corre más lento y el editor parado
usaba cerca del 28 % de un núcleo.

- `resid-fp/sidfp.cpp`: el filtro de remuestreo (un producto escalar de unos 740 valores, dos veces por
  muestra) solo tenía código vectorial para Intel (SSE); en arm64 iba de a un valor. Versión NEON con cuatro
  acumuladores: de 7,5 % a 2,5 % de un núcleo. La salida difiere a lo sumo en 1 de 65 536 (redondeo), en el
  0,1 % de las muestras.
- `gsid.cpp`: con el proyecto parado los chips se seguían emulando ciclo por ciclo para producir silencio.
  Un chip descansa cuando sus registros no cambian, las tres compuertas están cerradas, las tres envolventes
  en cero y el último bloque que produjo ya era plano; mientras descansa no se emula y el primer cambio de
  registro lo despierta. Sonando, la salida es idéntica bit a bit; parado, de 6,7 % a 0.
- `goattrk2.c`, `gskin.m`: el editor genera el audio a la frecuencia del dispositivo de salida (48 000 Hz en
  casi todas las Mac; `-M` la fija a mano). Antes generaba a 44 100 y el sistema lo remuestreaba otra vez.
- `makefile`: `-Wl,-dead_strip` deja fuera unas 170 funciones que nadie llama (restos de otras plataformas).
- Lo que se exporta no cambia: los `.sid`, las mediciones y el WAV de los cinco tracks salen idénticos.
- Probado y descartado: optimización entre archivos (`-flto`) da un 10 % más en la emulación y complica la
  compilación; el dibujo de la pantalla ya repinta solo las celdas que cambian.

## Motor de emulación reSIDfp (2026-12-27)

Hasta acá Cabrita sonaba con dos motores de la época de GoatTracker: el editor con reSID-fp (2008) y
«Exportar WAV» con reSID 0.16 (2004). Se agregó el reSIDfp actual: **libresidfp 1.3.1**, del proyecto
libsidplayfp (https://github.com/libsidplayfp/libresidfp, GPL v2 o posterior), con modelos más nuevos de los
filtros, las envolventes, las formas de onda combinadas y la fuga de las voces con la envolvente en cero.

- `src/libresidfp/`: el código del paquete tal como viene (sin sus pruebas), más los dos encabezados que genera
  su `configure` (`siddefs-fp.h`, `residfp/sidversion.h`). Único cambio, marcado «Cabrita»: `cabritaEnvelope()`
  en `SID.h` y `residfp/residfp.{h,cpp}`, para leer el nivel de las envolventes (medidores y descanso).
  Se compila con sus propias opciones (`makefile.common`, `LIBRESIDFP`).
- Ese día no cambió el motor por defecto; cambió el 2026-12-28 (sección siguiente).
- `cabrita-sid --wav … --motor resid | residfp-viejo | residfp` (o `CABRITA_MOTOR`): reSID 0.16 (WAV idéntico
  al de antes), el reSID-fp del editor, o el nuevo. `--frecuencia Hz` cambia la frecuencia del WAV.
- Editor: pastilla **FP2** en la barra de arriba, al lado de INT y FP. FP2 encendida = motor nuevo (INT elige
  remuestreo o decimación); apagarla o tocar FP vuelve al de siempre. Se guarda en la configuración como
  «interpolación» 4 o 5 (`-I5`).
- El motor nuevo sale unos 3 dB más bajo que los otros dos, casi sin componente continua (el reSID 0.16 deja
  +0,014 de continua en el WAV) y con un piso de ruido muy bajo (−71 dB) que el paquete agrega a propósito.
  Por bandas, los tres difieren en menos de 1 dB en 16mm, Matrix y Pacific 202; el segundo SID queda
  0,8 dB más abajo respecto del primero en Matrix.
- Descanso (ver «Rendimiento del audio»): con el proyecto parado, las tablas de pulso y de filtro de los
  instrumentos siguen corriendo y cambian registros en silencio; ya no impiden el descanso (cuentan las
  compuertas, el volumen y, en el 6581, el filtro). El motor nuevo modela la fuga de las voces: sonando se
  emula siempre; parado se deja afuera, y queda en silencio con su piso de ruido.
- Costo del audio del editor con dos SID, en un núcleo rápido: reSID-fp 2,6 %, reSIDfp nuevo 4,2 %
  (a la mañana, 7,5 %).
- `herramientas/comparar-motores.sh tema.sid inicio duración carpeta`: renderiza un fragmento con los tres
  motores, igualados de nivel, en m4a (es de uso propio: no va en el código fuente publicado).

## Motor por defecto: reSIDfp (2026-12-28)

Esteban comparó de oído los tres motores (fragmentos de 16mm, Matrix y Pacific 202 igualados de nivel) y eligió
el reSIDfp actual, para el editor y para «Exportar WAV».

- Editor: arranca con FP2 e INT encendidas (interpolación 5; `-I3` vuelve al reSID-fp). Una configuración
  guardada con el valor por defecto anterior (3) pasa una sola vez a 5; cualquier otro valor fue elegido a mano
  y queda. Para saber si ya pasó, `~/.goattrk/goattrk2.cfg` lleva un renglón de comentario,
  `;Cabrita defaults: 2`: al ser un comentario, la disposición del archivo sigue siendo la de GoatTracker.
  A partir de ahí, volver a FP desde el editor se respeta.
- MAYÚS+F9 recorre apagado, INT, FP con INT y FP2 con INT. Con los valores 4 y 5 la cuenta de GoatTracker
  terminaba en «FP sin INT», el modo que el original salteaba.
- `cabrita-sid --wav` (y con él «Exportar WAV») usa reSIDfp si no se pide otro. `--motor resid` da el WAV de
  antes, byte por byte; `--motor residfp-viejo`, el del editor de antes.
- Final de los WAV con reSIDfp: se conservan 1,5 s después de la última muestra por encima del umbral y se
  funden a cero (con los otros motores, 0,3 s y corte, como siempre). Con reSID 0.16, cuatro de los cinco tracks
  terminaban con varios segundos de pura componente continua, que el recorte no reconoce como silencio
  (Pacific 202: 7 s), y un escalón al final. Con reSIDfp terminan cuando la música se apaga, así que los WAV
  salen más cortos (Pacific 202: 222,6 s en lugar de 229,4 s) además de unos 3 dB más bajos.
- Prueba: `CABRITA_PROBAR_MOTOR=1` (con otro `HOME`) dice con qué motor arranca el editor, da la vuelta de
  MAYÚS+F9 y sale por el camino normal, que guarda la configuración.
- Comprobado: sin `--motor`, el WAV es el de `--motor residfp` del 27/12 salvo el final fundido; `--motor resid`
  y `residfp-viejo`, idénticos a los del 27/12 en los cinco tracks; `--verificar`, idéntico. El editor con el
  motor por defecto, a 48 000 Hz y 1024 muestras por llamada, tarda como máximo 4,3 ms por llamada sobre un
  período de 21,3 ms (Matrix, dos SID); con el reSID-fp, 2,0 ms.

## Mute y solo: solos que se suman y botones generales (2026-12-28)

Pedido por Esteban al probar los botones M y S de cada canal: el solo era excluyente (poner un canal en solo
sacaba el de los demás) y quería poder sumarlos, más dos botones generales como los de un DAW.

- Solo con estado propio (`chn[c].solo`); antes «solo» era «los demás silenciados». Con uno o más canales en
  solo suenan solo esos; sin ninguno, todos. Otro clic en S saca ese canal del solo y deja los demás.
- Un canal silenciado (M) no suena nunca, esté o no en solo. Poner un canal en solo le saca el silencio
  (S es «quiero escuchar este»); silenciar no toca los solos.
- Los canales que no suenan, por M o porque hay otros en solo, se ven atenuados en la grilla y en los medidores.
  La pastilla M de cada canal solo se enciende por su propio silencio.
- Botones generales M y S en la fila de arriba, a la izquierda de FV, con el diseño de las pastillas:
  - **M general:** si hay algún canal silenciado, los libera a todos; si no hay ninguno, los silencia a todos.
    Encendida mientras haya alguno silenciado.
  - **S general:** si hay canales en solo, se los saca a todos y los recuerda (vuelve el tutti); si no hay
    ninguno, repone los que había sacado. Encendida mientras haya alguno en solo.
- Solo afecta lo que se escucha en el editor: no cambia el proyecto ni lo exportado. Con un proyecto nuevo o
  recién abierto, todo en cero. Al pasar a tres voces se olvidan los solos de las voces 4 a 6.
- El nombre del proyecto en esa fila se corta a 40 caracteres con tres voces (antes 49), para dejar lugar a las
  dos pastillas; con seis voces, a 46.
- Pruebas: `CABRITA_PROBAR_MUTE` acepta `M` y `S` en mayúscula para los botones generales, con el clic en su lugar
  real de la grilla, e informa M, S y qué canales suenan.
- `CABRITA_PROBAR_GUARDAR` ya no acepta un proyecto que no esté en una carpeta temporal: guarda sobre el archivo
  abierto, y el 28/12 la corrí por error sobre `tracks/matrix/matrix.sng` (un byte cambiado: el instrumento de la
  primera fila, 24 por 25). Restaurado desde el generador; el archivo es idéntico al regenerado y su exportación
  da el `.sid` aprobado, byte por byte. La copia dañada quedó en `_backups/`.
- Archivos: `gplay.c`, `gplay.h`, `gdisplay.c`, `goattrk2.c`, `gsong.c`, `gconsole.h` (`TOPX`) y `gskin.m` (el aire
  de las dos pastillas en la fila de arriba).
- `Cabrita.app` rearmada el 2026-12-28 a las 10:27 con este cambio. Esteban lo probó en la app ese día: los solos
  se suman y, de los botones generales, «todo funciona perfectamente».

## Guardado seguro y copia de recuperación (2026-12-28)

Antes, guardar vaciaba el archivo y lo volvía a escribir en el lugar, sin mirar si la escritura salía bien:
un corte de luz o un disco lleno en ese momento lo dejaba roto.

- Proyectos e instrumentos (`gsong.c`, `safeopen` y `safeclose`): lo nuevo se escribe en un archivo oculto al
  lado (`.cabrita-<proceso>.tmp`), se fuerza al disco (`F_FULLFSYNC`) y recién entonces toma el nombre del
  original. Se conservan permisos, etiquetas del Finder y fecha de creación; un enlace sigue siendo enlace. Si en
  la carpeta no se pueden crear archivos, o el archivo tiene más de un enlace duro, se escribe en el lugar, como antes.
  Un archivo oculto que quedó de un corte lo borra el siguiente guardado en esa carpeta.
- Si no se puede guardar o abrir, la app avisa. Antes el panel volvía a aparecer sin explicación, y al abrir no
  decía nada (`loadsong()` ahora devuelve si pudo).
- Copia de recuperación (`grecover.c`): mientras hay cambios sin guardar, cada 15 segundos como mucho se escribe
  una copia en `~/.goattrk/recuperacion/`, solo si el proyecto cambió desde la anterior. Se borra al guardar o al
  elegir «No guardar». Si Cabrita termina de otra manera (corte, cuelgue), la próxima vez ofrece «Recuperar»,
  «Ahora no» (la vuelve a ofrecer en el siguiente inicio) o «Descartar». Lo recuperado conserva nombre y carpeta y
  queda con cambios sin guardar: el original no se toca hasta guardar. Cada sesión retiene su copia con `flock`,
  así que dos Cabrita abiertas a la vez no se ofrecen las copias entre sí.
- Pruebas sin ventanas: `CABRITA_PROBAR_RECUPERACION`, `CABRITA_PROBAR_RECUPERAR` (`recuperar`, `descartar`),
  `CABRITA_PROBAR_NOGUARDAR`, `CABRITA_PROBAR_CORTE` (corta justo antes del cambio de nombre) y
  `CABRITA_RECUPERACION_MS`. Con SDL en modo dummy los diálogos se escriben en la terminal en lugar de abrirse.
- Esteban lo probó en la app el 2026-12-28: cerrada de golpe con dos notas sin guardar, al abrirla «Recuperar» las trajo.

## Nombres y rutas largas (2026-12-28)

`MAX_FILENAME` pasó de 60 a 1024 y `MAX_PATHNAME` de 256 a 1024 (`gfile.h`): un proyecto con un nombre de más de
59 bytes no abría, y `gt2reloc` se caía con rutas largas. Ahora vale cualquier nombre que admita macOS (255 bytes);
`gt2reloc` avisa y sale con error si la ruta pasa de 1023 o si el proyecto no se puede abrir (antes exportaba uno
vacío). El selector de archivos en modo texto sigue mostrando 60 columnas (`FILESEL_WIDTH`).
Los acentos del nombre del proyecto se ven bien arriba de la grilla (`skin_gridname`); antes salían símbolos.

## Compatible desde macOS 11 (2026-12-28)

La app declaraba macOS 11, pero sus archivos estaban compilados para el macOS de la Mac donde se armó (27), y las
bibliotecas SDL de Homebrew también. Ahora los seis piden macOS 11.0. Sigue siendo solo para Apple Silicon.

- `compilar-sdl.sh` compila SDL 3.4.22, sdl2-compat 2.32.74 y sdl12-compat 1.2.78 (las mismas versiones) desde los
  archivos oficiales, comprobando su SHA-256, y las deja en `bibliotecas/`. El `makefile` y `empaquetar-app.sh` las
  usan si están; si no, siguen con las de Homebrew.
- `empaquetar-app.sh` declara en la app el macOS que piden de verdad sus archivos, en lugar de un número fijo.
- `gskin.m`: en macOS 11 no existen los colores jerárquicos de los íconos y uno tiene otro nombre; se dibujan
  por otro camino. `CABRITA_PROBAR_MACOS11` lo prueba en un sistema nuevo.
- Comprobado con los cinco tracks contra la app anterior: `.sid`, `.sng`, WAV completos y mediciones, idénticos.
  Falta probarla en una Mac con un sistema anterior al 27.

## Latencia del audio (2026-12-27)

- El búfer de audio de GoatTracker era de 100 ms (4096 muestras: una nota tocada en el teclado sonaba unos
  85-93 ms tarde). Una configuración que sigue en ese valor usa 25 ms, que son 1024 muestras (21,3 ms a
  48 000 Hz). Cualquier otro valor del archivo de configuración, o `-B`, vale tal cual: con 99 en el primer
  renglón de `~/.goattrk/goattrk2.cfg` vuelve el búfer de antes.
- Medido con el dispositivo de audio real y Pacific 202 (dos SID), enviando silencio al dispositivo
  (`CABRITA_PROBAR_AUDIO=segundos`, sin ventana con `SDL_VIDEODRIVER=dummy`): con 1024 muestras la llamada
  de audio más larga tardó 2,0 ms con el motor de siempre y 4,2 ms con el reSIDfp nuevo, de un período de
  21,3 ms, y ninguna llamada llegó tarde (espera máxima 21,5 ms). Con 512 muestras también alcanza.
- `bme/bme_snd.c`: contadores de esas llamadas, solo mientras corre la prueba.
- Esteban confirmó de oído en la app el 2026-12-28, ya con el reSIDfp nuevo por defecto, que no hay cortes
  («Suena bien») y que la fila que suena sigue en sincronía con el sonido («Va en sincronía»).
  `CABRITA_LATENCIA_MS` la ajusta si hiciera falta.

## Limpieza de código heredado (2026-12-27)

GoatTracker traía código para otras plataformas y para placas con un SID real que en macOS no se puede usar.
Se sacó del código; todo lo sacado quedó guardado en `_backups/heredado-20261227-180802/`.

- Ramas `__WIN32__` y `__amigaos__` de `gfile.c`, `goattrk2.c`, `greloc.c`, `gsound.c`, `gt2reloc.c` y
  `gsound.h`, quitadas con `unifdef` (no toca el resto del código).
- Salida por HardSID y CatWeasel (`gsound.c`, `cwsid.h`) y sus opciones `-C`, `-H`, `-T` y `-U`. Los cuatro
  valores siguen en el archivo de configuración, que conserva el formato de GoatTracker.
  `sound_init` ya no recibe esos dos parámetros.
- Archivos: `makefile.win`, `makefile.mos`, `makefile.xmingw32`, `bme/makefile.win`, `bme/dat2inc.exe`,
  `bme/datafile.exe`, `goattrk2.rc`, `goattrk2.res`, `goattrk2.ico` y la carpeta `morphos/`.
- `readme.txt`, el manual original de GoatTracker, todavía describe esas opciones.
- Quedan como estaban `ins2snd2`, `sngspli2` y `mod2sng` (herramientas de GoatTracker para proyectos de tres
  voces; no van en la app) y el ensamblador y la biblioteca `bme`, que son de terceros.

## Compilación: objetos viejos (2026-12-27)

- El `makefile` no recompilaba un `.c` cuando cambiaba un encabezado. `ginstr.o`, `gtable.o` y `gundo.o`
  venían del 23/12 (antes de las seis voces), `gorder.o` del 25/12 y `gpattern.o` y `ghelp.o` del 26/12: seguían
  con los valores viejos de `MAX_CHN` y `MAX_INSTR`. En la app armada el 27/12 a la tarde, el editor de
  instrumentos, las tablas, los patrones y deshacer no llegaban a los instrumentos 64 a 127 (el formato, el
  guardado y la exportación sí), y deshacer trabajaba con la disposición de tres voces.
- `makefile.common`: todos los objetos del editor dependen de todos los encabezados (recompilar todo tarda
  5 segundos); `make clean` borra también los objetos de `libresidfp/`.
- Recompilado desde cero. `CABRITA_PROBAR_INSTR=1` comprueba sin ventanas el editor con instrumentos por encima
  de 63: ir al 100, avanzar hasta el 7F, insertar y borrar una fila de tabla (ajusta los punteros de los
  instrumentos 20, 100 y 127), deshacer un cambio en el instrumento 100 y pasar de 3F a 40 en la columna de
  instrumento de un patrón.
- `gsong.c`: con el reproductor parado, al abrir un proyecto la posición de cada canal queda como después de un
  «parar». Antes dependía de una carrera entre el hilo de audio y la carga (y con ella, un detalle de las
  notas de prueba: la tabla de pulso saltea un paso cuando esa posición es 0).

## Compilar desde el repositorio (2026-12-28)

`make` arma `bme/datafile` y `bme/dat2inc` cuando los necesita (`makefile.common`). Antes, quien bajaba el código con
git podía encontrarse con que faltaban, porque cambian las fechas de los archivos. No van compilados en la fuente.
`make` también crea la carpeta `linux/`, que git no traía.

## Archivos modificados

| Archivo | Cambio |
|---|---|
| `src/goattrk2.c`, `src/goattrk2.h` | Nombre del programa; ajustes por proyecto; apertura de archivos; seguir la reproducción por defecto; edición con el mouse; botones de reproducción; cambio de tempo inicial; corrección de un desborde con rutas largas. |
| `src/gconsole.c` | Integración con la interfaz nueva: dibujo, márgenes, mouse, texto UTF-8, menús. |
| `src/gdisplay.c` | Paneles de la pantalla principal, textos traducibles, botones de reproducción. |
| `src/ghelp.c` | Ayuda en castellano y en dos columnas. |
| `src/gfile.c` | Selector de archivos nativo de macOS. |
| `src/gpattern.c` | La ñ continúa la fila de notas. |
| `src/goattrk2.c`, `src/gsong.c`, `src/gskin.m` (guardar) | Archivo › «Guardar» (Cmd+S) escribe sobre el archivo del proyecto; «Guardar como…» (Cmd+Mayús+S) pide nombre. Al salir o al abrir otro proyecto con cambios sin guardar, pregunta «Guardar / No guardar / Cancelar». |
| `src/gplay.c` | La reproducción frena sola cuando los tres canales terminan en un patrón de silencio que se repite solo (puede llevar los comandos 800, 900 y A00, que detienen las tablas), sin chasquido al frenar. |
| `src/gsong.c` | Guarda y lee el bloque de ajustes del proyecto. |
| `src/greloc.c`, `src/gt2reloc.c` | gt2reloc respeta sus opciones y los ajustes del proyecto; reproductor con orden de escritura seguro; tempo libre por CIA; textos traducibles; correcciones de opciones `-I` y `-J`. |
| `src/gsid.cpp`, `src/gsid.h` | Orden de escritura del SID sin «ADSR bug» por defecto (`CABRITA_ORDEN_CLASICO=1` vuelve al original). |
| `src/gsound.c`, `src/bme/bme_snd.c`, `src/bme/bme_snd.h` | El editor llama al reproductor al mismo ritmo que el .sid exportado. |
| `src/bme/bme_gfx.c` | Profundidad de color de 32 bits para la interfaz nueva. |
| `src/makefile`, `src/makefile.common`, `src/goattrk2.seq` | Compila los archivos nuevos y `cabrita-sid`; empaqueta los reproductores de dos SID. |
| `src/gcommon.h`, `src/gsong.c`, `src/gsong.h`, `src/gplay.c`, `src/gorder.c`, `src/gpattern.c`, `src/gskin.m`, `src/gverif.c` | Seis voces (ver arriba). |
| `src/gcommon.h`, `src/gsong.c`, `src/gplay.c`, `src/greloc.c`, `src/player.s`, `src/player2.s`, `src/altplayer.s`, `src/altplayer2.s` | Hasta 127 instrumentos (ver arriba). |
| `src/gverif.c`, `src/gverif.h`, `src/cabrita-sid.cpp`, `src/gt2reloc.c`, `src/gcabrita.c`, `src/gcabrita.h`, `src/gdisplay.c`, `src/gdisplay.h`, `src/gskin.m`, `src/goattrk2.c` | Verificar proyecto: ataques demorados en la grilla y filtro que da la vuelta (ver arriba). |
| `src/resid-fp/sidfp.cpp`, `src/gsid.cpp`, `src/goattrk2.c`, `src/gskin.m`, `src/gskin.h`, `src/gconsole.c`, `src/makefile` | Rendimiento del audio en Apple Silicon (ver arriba). |
| `src/cabrita-sid.cpp`, `src/gsid.cpp`, `src/gsid.h`, `src/gsound.c`, `src/gdisplay.c`, `src/goattrk2.c`, `src/gskin.m`, `src/makefile.common` | Motor de emulación reSIDfp (ver arriba). |
| `src/goattrk2.c`, `src/bme/bme_snd.c` | Latencia del audio (ver arriba). |
| `src/gfile.c`, `src/goattrk2.c`, `src/goattrk2.h`, `src/greloc.c`, `src/gsound.c`, `src/gsound.h`, `src/gt2reloc.c` | Limpieza de código heredado (ver arriba). |
| `src/makefile.common`, `src/gsong.c` | Compilación: objetos viejos (ver arriba). |
| `src/gplay.c`, `src/gplay.h`, `src/gdisplay.c`, `src/goattrk2.c`, `src/goattrk2.h`, `src/gpattern.c`, `src/gskin.m`, `src/ghelp.c` | Botones de mute y solo en el título de cada canal, en 3 y en 6 voces: «C1  M  S  00», pastillas con el mismo diseño que las de la barra de arriba (FV, NTSC, 8580…). M silencia el canal y se enciende mientras está silenciado. S deja sonar solo ese canal (silencia los demás) y se enciende mientras es el único que suena; otro clic en S vuelve a sonar todo. (Desde el 2026-12-28 los solos se suman y hay dos botones generales: ver «Mute y solo: solos que se suman y botones generales».) El número de patrón se sigue cambiando con clic. Mayús+1 a 6 silencia por teclado también las voces 4 a 6. Solo afecta lo que se escucha en el editor: no cambia el proyecto ni lo exportado. Para probar sin ventanas: `CABRITA_PROBAR_MUTE` y `CABRITA_PROBAR_MUTE_LUEGO`. |
| `src/gsong.c`, `src/gsong.h`, `src/goattrk2.c`, `src/gconsole.c`, `src/gconsole.h`, `src/gskin.m`, `src/gskin.h`, `src/makefile.common` | Guardado seguro y copia de recuperación (ver arriba). |
| `src/gfile.h`, `src/gfile.c`, `src/goattrk2.c`, `src/goattrk2.h`, `src/gt2reloc.c`, `src/gdisplay.c`, `src/gskin.m` | Nombres y rutas largas (ver arriba). |

## Fuera de `goattracker2/`

- `empaquetar-app.sh`: arma `Cabrita.app` (bibliotecas SDL adentro, tipos de documento, idiomas, firma).
- `empaquetar-dmg.sh`: arma el instalador `.dmg` con la app y el código fuente.
- `preparar-fuente.sh`: arma la carpeta y el `.tar.gz` del código fuente.
- `compilar-sdl.sh`: compila las bibliotecas SDL para macOS 11 o posterior.
- `recursos/`: ícono (`cabrita.svg`, `cabrita.icns`) y aviso de licencia (`AVISO.txt`).
- `herramientas/`: utilidades de medición (`gt2wav.c`, `espectro.c`, `altura.c`) y `svg2icns.swift`. `gt2wav`
  graba en estéreo los proyectos de seis voces.
