// Cabrita: archivo modificado por Esteban Sebastiani (diciembre de 2026) a partir de
// GoatTracker 2.76 "Silver Fork". Lista de cambios en CAMBIOS.md. Licencia GPL v2 o posterior.
//
//
// GOATTRACKER v2 online help
//

#define GHELP_C

#include "goattrk2.h"
#include "gskin.h"

#define HELP_HEADER 15
#define HELP_NORMAL 7

int printrows(int column, int row, int color, char *strings[] ) {
  int n = 0;
  while(strings[n]) {
    printtext(column, row++, color, strings[n++]);
  }
  return row;
}

// Cabrita: number of screen cells of a text (UTF-8 Latin-1 letters count as one)
static int helpcells(const char *t, int bytes)
{
  int n = 0, i = 0;
  while (t[i] && (bytes < 0 || i < bytes))
  {
    unsigned char c = (unsigned char)t[i];
    if (((c == 0xc2) || (c == 0xc3)) && (((unsigned char)t[i+1] & 0xc0) == 0x80)) i++;
    n++; i++;
  }
  return n;
}

// Bytes of the "key" part of a help line, painted in the accent color.
// mode 1: leading tokens without lowercase letters ("SHIFT+F1-F3", "- +", "0-9 & A-F")
// mode 2: up to the first ':' of a "Command XY:" line; mode 3: the 22-column label
static int helpkeylen(const char *l, int mode)
{
  int i = 0, last = 0;
  if (mode == 1)
  {
    while (l[i])
    {
      int j = i, lower = 0;
      while (l[j] && l[j] != ' ')
      {
        unsigned char c = (unsigned char)l[j];
        if ((c >= 'a' && c <= 'z') || c == 0xc3) lower = 1;   // 0xc3: accented lowercase in UTF-8
        j++;
      }
      if (lower || j == i) break;
      last = j;
      while (l[j] == ' ') j++;
      i = j;
    }
    return last;
  }
  if (mode == 2)
  {
    const char *c = strchr(l, ':');
    if ((!strncmp(l, "Command", 7) || !strncmp(l, "Comando", 7)) && c) return (int)(c - l) + 1;
    return 0;
  }
  if (mode == 3)
  {
    int n = 0;
    while (l[i] && n < 22) { unsigned char c = (unsigned char)l[i]; if ((c == 0xc2 || c == 0xc3)) i++; i++; n++; }
    return i;
  }
  return 0;
}

#define HELP_KEY 10
#define HELP_TEXT (skin_active ? 8 : HELP_NORMAL)

// A titled box with the lines of one help section. Returns the next free row.
static int helpbox(int x, int w, int row, const char *title, char **lines, int keymode)
{
  int r = row + 1, n = 0;
  char tmp[160];
  printtext(x + 1, row, HELP_HEADER, title);
  if (skin_active) r++;   // Cabrita: a real empty row under the title (it scrolls with the text)
  while (lines[n])
  {
    const char *l = lines[n];
    int k;
    // Cabrita: no blank separator lines inside a section (all sections look the same)
    { const char *q = l; while (*q == ' ') q++; if (!*q) { n++; continue; } }
    k = keymode ? helpkeylen(l, keymode) : 0;
    if (k > 0 && k < (int)sizeof tmp)
    {
      memcpy(tmp, l, k); tmp[k] = 0;
      printtext(x + 1, r, HELP_KEY, tmp);
      printtext(x + 1 + helpcells(tmp, -1), r, HELP_TEXT, l + k);
    }
    else printtext(x + 1, r, HELP_TEXT, l);
    r++; n++;
  }
  skin_box(x + 1, row, x + w - 2, r - 1, 1);
  return r + 1;
}

void onlinehelp(int standalone,int context)
{
  char *mackeys[] = {
    "FN+SHIFT+BACKSPACE  Insert",
    "OPTION+BACKSPACE    Insert",
    "FN+BACKSPACE        Delete",
    "CMD+Z, CTRL+Z       Undo",
    "CLICK               Place the cursor",
    "CLICK AGAIN         Raise the value",
    "OPTION+CLICK        Lower the value",
    NULL
  };

  char *genkeys[] = {
    "F1  Play from beginning",
    "F2  Play from current position",
    "F3  Play current pattern",
    "F4  Stop playing",
    "F5  Go to pattern editor",
    "F6  Go to orderlist editor",
    "F7  Go to instrument/table editor",
    "F8  Go to songname editor",
    "F9  Pack, relocate & save PRG,SID etc.",
    "F10 Load song/instrument",
    "F11 Save song/instrument",
    "F12 This screen",
    "SHIFT+F1-F3 Follow play begin/pos/patt.",
    "SHIFT+F4 Mute current channel",
    "SHIFT+F5-F6 Change speed multiplier",
    "SHIFT+F7 Change hardrestart ADSR",
    "SHIFT+F8 Switch between 6581/8580 SID",
    "SHIFT+F9 Toggle ReSID interpolation",
    "SHIFT+F10 Merge-load song",
    "SHIFT+, . Move song startpos & restart",
    "TAB Cycle between editing modes",
    "INS Insert row (Press on endmark to",
    "DEL Delete row change patt. length)",
    "SHIFT+ESC Clear/optimize all musicdata",
    "ESC Exit program",
    NULL
  };

  char *patternkeys[] = {
    "Enter notes like on a piano",
    "0-9 & A-F to enter commands",
    "SPC Switch between jam/editmode",
    "BACKSPC Insert rest",
    "RET Keyoff (/w SHIFT = Keyon)",
    "- + Select instrument",
    "/ * Select octave",
    "< > Select pattern",
    "BACKQUOTE Select channel",
    "SHIFT+SPC Play from cursor pos",
    "SHIFT+CRSR Mark pattern",
    "SHIFT+Q,W Transpose half/octave up",
    "SHIFT+A,S Transpose half/octave down",
    "SHIFT+E,R Copy,paste effects",
    "SHIFT+H Make hifi vib/portaspeed",
    "SHIFT+I Invert selection/pattern",
    "SHIFT+J,K Join/split pattern",
    "SHIFT+L Mark/unmark whole pattern",
    "SHIFT+M,N Choose highlighting step",
    "SHIFT+O,P Shrink/expand pattern",
    "SHIFT+X,C,V Cut,copy,paste pattern",
    "SHIFT+Z Cycle autoadvance-mode",
    "SHIFT+1-6 Mute channel",
    "Click M,S Mute / solo channel",
    NULL
  };

  char *songkeys[] = {
    "0-9 & A-F to enter pattern numbers",
    "SPC Set start position for F2 key",
    "BACKSPC Set end position for F2 key",
    "RET Go to pattern (/w SHIFT=all chns.)",
    "< > Select subtune",
    "- + Insert transpose down/up command",
    "SHIFT+CRSR LEFT/RIGHT Mark orderlist",
    "SHIFT+L Mark/unmark whole orderlist",
    "SHIFT+R Insert repeat command",
    "SHIFT+X,C,V Cut,copy,paste orderlist",
    "SHIFT+1,2,3 Swap orderlist with chn.",
    NULL
  };

  char *instkeys[] = {
    "0-9 & A-F to enter parameters",
    "SPC Play test note",
    "SHIFT+SPC Silence test note",
    "RET Go to table",
    "- + Select instrument",
    "/ * Select octave",
    "BACKQUOTE Select table",
    "SHIFT+CRSR Mark table",
    "SHIFT+Q,W Trans. speed half/octave up",
    "SHIFT+A,S Trans. speed half/octave down",
    "SHIFT+L Convert pulse/filter limit",
    "SHIFT+N Edit name/negate value or note",
    "SHIFT+O Optimize table (remove unused)",
    "SHIFT+R Convert absolute/relative note",
    "SHIFT+S ""Smart"" instrument paste",
    "SHIFT+U Unlock/lock table view",
    "SHIFT+X,C,V Cut,copy,paste instr./table",
    "SHIFT+DEL Delete instrument+tabledata",
    "SHIFT+RET Convert vibrato parameter",
    NULL
  };

  char *pattcmds[] = {
    "                                                                               ",
    "Command 0XY: Do nothing. Databyte will always be 00.                           ",
    "                                                                               ",
    "Command 1XY: Portamento up. XY is index to a 16-bit speed in speedtable.       ",
    "                                                                               ",
    "Command 2XY: Portamento down. XY is index to a 16-bit speed in speedtable.     ",
    "                                                                               ",
    "Command 3XY: Toneportamento. Raise or lower pitch until target note has been   ",
    "             reached. XY is index to a 16-bit speed or 00 for ""tie note"".      ",
    "                                                                               ",
    "Command 4XY: Vibrato. XY is index to speedtable. Left side value determines how",
    "             long until the direction changes (speed) and right side value is  ",
    "             the amount of pitch change each tick (depth).                     ",
    "                                                                               ",
    "Command 5XY: Set attack/decay register to value XY.                            ",
    "                                                                               ",
    "Command 6XY: Set sustain/release register to value XY.                         ",
    "                                                                               ",
    "Command 7XY: Set waveform register to value XY. If a wavetable is actively     ",
    "             changing the channel's waveform at the same time, will be         ",
    "             ineffective.                                                      ",
    "                                                                               ",
    "Command 8XY: Set wavetable pointer. 00 stops wavetable execution.              ",
    "                                                                               ",
    "Command 9XY: Set pulsetable pointer. 00 stops pulsetable execution.            ",
    "                                                                               ",
    "Command AXY: Set filtertable pointer. 00 stops filtertable execution.          ",
    "                                                                               ",
    "Command BXY: Set filter control. X is resonance and Y is channel bitmask.      ",
    "             00 turns filter off and also stops filtertable execution.         ",
    "                                                                               ",
    "Command CXY: Set filter cutoff to XY. Can be ineffective if the filtertable is ",
    "             active and also changing the cutoff.                              ",
    "                                                                               ",
    "Command DXY: Set mastervolume to Y, if X is 0. If X is not 0, value XY is      ",
    "             copied to the timing mark location, which is playeraddress+$3F.   ",
    "                                                                               ",
    "Command EXY: Funktempo. XY is an index to speedtable. Will alternate left side ",
    "             and right side tempo values on each pattern step.                 ",
    "                                                                               ",
    "Command FXY: Set tempo. Values 03-7F set tempo on all channels, values 83-FF   ",
    "             only on current channel (subtract 80 to get actual tempo). Tempos ",
    "             00 and 01 recall the funktempos set by EXY command.               ",
    NULL
  };

  char *instparm[] = {
    "                                                                               ",
    "Attack/Decay          0 is fastest attack or decay, F is slowest               ",
    "                                                                               ",
    "Sustain/Release       Sustain level 0 is silent and F is the loudest. Release  ",
    "                      behaves like Attack & Decay (F slowest).                 ",
    "                                                                               ",
    "Wavetable Pos         Wavetable startposition. Value 00 stops the wavetable    ",
    "                      execution and is not very useful.                        ",
    "                                                                               ",
    "Pulsetable Pos        Pulsetable startposition. Value 00 will leave pulse      ",
    "                      execution untouched.                                     ",
    "                                                                               ",
    "Filtertable Pos       Filtertable startposition. Value 00 will leave filter    ",
    "                      execution untouched. In most cases it makes sense to have",
    "                      a filter-controlling instrument only on one channel at a ",
    "                      time.                                                    ",
    "                                                                               ",
    "Vibrato Param         Instrument vibrato parameters. An index to the speed-    ",
    "                      table, see command 4XY.                                  ",
    "                                                                               ",
    "Vibrato Delay         How many ticks until instrument vibrato starts. Value 00 ",
    "                      turns instrument vibrato off.                            ",
    "                                                                               ",
    "HR/Gate Timer         How many ticks before note start note fetch, gateoff and ",
    "                      hard restart happen. Can be at most tempo-1. So on tempo ",
    "                      4 highest acceptable value is 3. Bitvalue 80 disables    ",
    "                      hard restart and bitvalue 40 disables gateoff.           ",
    "                                                                               ",
    "1stFrame Wave         Waveform used on init frame of the note, usually 09 (gate",
    "                      + testbit). Values 00, FE and FF have special meaning:   ",
    "                      leave waveform unchanged and additionally set gate off   ",
    "                      (FE), gate on (FF), or gate unchanged (00).              ",
    NULL
  };

  char *tables[] = {
    "                                                                               ",
    "Wavetable left side:  00    Leave waveform unchanged                           ",
    "                      01-0F Delay this step by 1-15 frames                     ",
    "                      10-DF Waveform values                                    ",
    "                      E0-EF Inaudible waveform values 00-0F                    ",
    "                      F0-FE Execute command 0XY-EXY. Right side is parameter   ",
    "                      FF    Jump. Right side tells jump position (00 = stop)   ",
    "                                                                               ",
    "Wavetable right side: 00-5F Relative notes                                     ",
    "                      60-7F Negative relative notes (lower pitch)              ",
    "                      80    Keep frequency unchanged                           ",
    "                      81-DF Absolute notes C#0 - B-7                           ",
    "                                                                               ",
    "Pulsetable left side: 01-7F Pulse modulation step. Left side indicates time and",
    "                            right side the speed (8bit signed value).          ",
    "                      8X-FX Set pulse width. X is the high 4 bits, right side  ",
    "                            tells the 8 low bits.                              ",
    "                      FF    Jump. Right side tells jump position (00 = stop)   ",
    "                                                                               ",
    "Filt.table left side: 00    Set cutoff, indicated by right side                ",
    "                      01-7F Filter modulation step. Left side indicates time   ",
    "                            and right side the speed (signed 8bit value)       ",
    "                      80-F0 Set filter parameters. Left side high nybble tells ",
    "                            the passband (90 = lowpass, A0 = bandpass etc.) and",
    "                            right side tells resonance/channel bitmask, as in  ",
    "                            command BXY.                                       ",
    "                      FF    Jump. Right side tells jump position (00 = stop)   ",
    "                                                                               ",
    "Speedtbl. vibrato:    XX YY Left side tells how long until vibrato direction   ",
    "                            changes (speed), right side is the value added to  ",
    "                            pitch each tick (depth).                           ",
    "                                                                               ",
    "Speedtbl. portamento: XX YY A 16-bit value added to pitch each tick. Left side ",
    "                            is the MSB and the right side the LSB.             ",
    "                                                                               ",
    "Speedtbl. funktempo:  XX YY Two 8-bit tempo values that are alternated on each ",
    "                            pattern row, starting from the left side.          ",
    "                                                                               ",
    "For both vibrato and portamento, if XX has the high bit ($80) set, note        ",
    "independent vibrato depth / portamento speed calculation is enabled, and YY    ",
    "specifies the divisor (higher value -> lower result and more rastertime taken).",
    NULL
  };

  char *mackeys_es[] = {
    "FN+SHIFT+BORRAR  Insertar",
    "OPCIÓN+BORRAR    Insertar",
    "FN+BORRAR        Eliminar",
    "CMD+Z, CTRL+Z    Deshacer",
    "CLIC             Ubicar el cursor",
    "CLIC OTRA VEZ    Subir el valor",
    "OPCIÓN+CLIC      Bajar el valor",
    NULL
  };

  char *genkeys_es[] = {
    "F1  Tocar desde el principio",
    "F2  Tocar desde la posición actual",
    "F3  Tocar el patrón actual",
    "F4  Parar",
    "F5  Ir al editor de patrones",
    "F6  Ir al orden de patrones",
    "F7  Ir a instrumento / tablas",
    "F8  Ir a los datos del proyecto",
    "F9  Exportar PRG, SID, etc.",
    "F10 Abrir proyecto / instrumento",
    "F11 Guardar proyecto / instrumento",
    "F12 Esta pantalla",
    "SHIFT+F1-F3 Tocar sin seguir la música",
    "SHIFT+F4 Silenciar el canal actual",
    "SHIFT+F5-F6 Cambiar el multiplicador",
    "SHIFT+F7 Cambiar ADSR del hard restart",
    "SHIFT+F8 Cambiar SID 6581 / 8580",
    "SHIFT+F9 Interpolación de reSID",
    "SHIFT+F10 Combinar con otro proyecto",
    "SHIFT+, . Mover el inicio y tocar",
    "TAB Pasar al siguiente modo de edición",
    "INS Insertar fila (en la marca de fin",
    "DEL Borrar fila    cambia el largo)",
    "SHIFT+ESC Borrar / optimizar todo",
    "ESC Salir del programa",
    NULL
  };

  char *patternkeys_es[] = {
    "Notas: el teclado como un piano",
    "0-9 y A-F: escribir comandos",
    "ESP Cambiar zapada / edición",
    "BORRAR Insertar silencio",
    "RET Keyoff (con SHIFT = keyon)",
    "- + Elegir instrumento",
    "/ * Elegir octava",
    "< > Elegir patrón",
    "TECLA ` o º Elegir canal",
    "SHIFT+ESP Tocar desde el cursor",
    "SHIFT+FLECHAS Marcar en el patrón",
    "SHIFT+Q,W Transponer +1 st / +8va",
    "SHIFT+A,S Transponer -1 st / -8va",
    "SHIFT+E,R Copiar / pegar efectos",
    "SHIFT+H Vibrato / porta. hi-fi",
    "SHIFT+I Invertir selección / patrón",
    "SHIFT+J,K Unir / dividir patrón",
    "SHIFT+L Marcar todo el patrón",
    "SHIFT+M,N Paso del resaltado",
    "SHIFT+O,P Comprimir / expandir",
    "SHIFT+X,C,V Cortar / copiar / pegar",
    "SHIFT+Z Avance automático",
    "SHIFT+1-6 Silenciar canal",
    "Clic en M,S Silenciar / solo",
    NULL
  };

  char *songkeys_es[] = {
    "0-9 y A-F: números de patrón",
    "ESP Inicio para tocar con F2",
    "BORRAR Fin para tocar con F2",
    "RET Ir al patrón (con SHIFT, todos)",
    "< > Elegir subtema",
    "- + Insertar transposición - / +",
    "SHIFT+FLECHAS IZQ/DER Marcar",
    "SHIFT+L Marcar todo el orden",
    "SHIFT+R Insertar repetición",
    "SHIFT+X,C,V Cortar / copiar / pegar",
    "SHIFT+1,2,3 Intercambiar con canal",
    NULL
  };

  char *instkeys_es[] = {
    "0-9 y A-F: escribir parámetros",
    "ESP Tocar nota de prueba",
    "SHIFT+ESP Callar nota de prueba",
    "RET Ir a la tabla",
    "- + Elegir instrumento",
    "/ * Elegir octava",
    "TECLA ` o º Elegir tabla",
    "SHIFT+FLECHAS Marcar en la tabla",
    "SHIFT+Q,W Transp. vel. +1 st / +8va",
    "SHIFT+A,S Transp. vel. -1 st / -8va",
    "SHIFT+L Convertir límite pulso/filtro",
    "SHIFT+N Editar nombre / negar valor",
    "SHIFT+O Optimizar tabla (quita sobrantes)",
    "SHIFT+R Nota absoluta / relativa",
    "SHIFT+S Pegado «inteligente»",
    "SHIFT+U Trabar / destrabar la tabla",
    "SHIFT+X,C,V Cortar / copiar / pegar",
    "SHIFT+DEL Borrar instrumento y tablas",
    "SHIFT+RET Convertir parámetro vibrato",
    NULL
  };

  char *pattcmds_es[] = {
    "                                                                               ",
    "Comando 0XY: No hace nada. El dato siempre es 00.                              ",
    "                                                                               ",
    "Comando 1XY: Portamento hacia arriba. XY es un índice a una velocidad de 16 bits",
    "             en la tabla de velocidad.                                         ",
    "                                                                               ",
    "Comando 2XY: Portamento hacia abajo. XY es un índice a una velocidad de 16 bits.",
    "                                                                               ",
    "Comando 3XY: Portamento a la nota. Sube o baja la altura hasta llegar a la nota",
    "             destino. XY es un índice a una velocidad de 16 bits, o 00 para    ",
    "             «ligar» la nota.                                                  ",
    "                                                                               ",
    "Comando 4XY: Vibrato. XY es un índice a la tabla de velocidad. El valor de la  ",
    "             izquierda dice cuánto tarda en cambiar de dirección (velocidad) y ",
    "             el de la derecha cuánto cambia la altura en cada tick (profundidad).",
    "                                                                               ",
    "Comando 5XY: Pone el registro de ataque/caída en XY.                           ",
    "                                                                               ",
    "Comando 6XY: Pone el registro de sostén/relajación en XY.                      ",
    "                                                                               ",
    "Comando 7XY: Pone el registro de forma de onda en XY. No tiene efecto si una   ",
    "             tabla de onda está cambiando la onda del canal al mismo tiempo.   ",
    "                                                                               ",
    "Comando 8XY: Apunta la tabla de onda a XY. 00 detiene la tabla de onda.        ",
    "                                                                               ",
    "Comando 9XY: Apunta la tabla de pulso a XY. 00 detiene la tabla de pulso.      ",
    "                                                                               ",
    "Comando AXY: Apunta la tabla de filtro a XY. 00 detiene la tabla de filtro.    ",
    "                                                                               ",
    "Comando BXY: Control del filtro. X es la resonancia e Y la máscara de canales. ",
    "             00 apaga el filtro y también detiene la tabla de filtro.          ",
    "                                                                               ",
    "Comando CXY: Pone el corte del filtro en XY. Puede no tener efecto si la tabla ",
    "             de filtro está activa y también cambia el corte.                  ",
    "                                                                               ",
    "Comando DXY: Si X es 0, pone el volumen general en Y. Si X no es 0, copia XY a ",
    "             la marca de sincronía, en la dirección del reproductor + $3F.     ",
    "                                                                               ",
    "Comando EXY: Funktempo. XY es un índice a la tabla de velocidad. Alterna el    ",
    "             tempo de la izquierda y el de la derecha en cada fila del patrón. ",
    "                                                                               ",
    "Comando FXY: Tempo. De 03 a 7F cambia el tempo de todos los canales; de 83 a FF",
    "             solo el del canal actual (restá 80 para obtener el tempo). Los    ",
    "             tempos 00 y 01 recuperan los funktempos fijados con el comando EXY.",
    NULL
  };

  char *instparm_es[] = {
    "                                                                               ",
    "Ataque/Caída          0 es el ataque o la caída más rápidos; F, el más lento.  ",
    "                                                                               ",
    "Sostén/Relajación     Nivel de sostén: 0 es silencio y F el más fuerte. La     ",
    "                      relajación funciona como el ataque y la caída (F, la     ",
    "                      más lenta).                                              ",
    "                                                                               ",
    "Tabla de onda         Posición inicial en la tabla de onda. 00 detiene la tabla",
    "                      y no suele servir.                                       ",
    "                                                                               ",
    "Tabla de pulso        Posición inicial en la tabla de pulso. 00 deja la tabla  ",
    "                      de pulso como estaba.                                    ",
    "                                                                               ",
    "Tabla de filtro       Posición inicial en la tabla de filtro. 00 deja el filtro",
    "                      como estaba. Conviene que un solo canal a la vez use un  ",
    "                      instrumento que controle el filtro.                      ",
    "                                                                               ",
    "Vibrato (vel.)        Parámetro del vibrato del instrumento: un índice a la    ",
    "                      tabla de velocidad (ver el comando 4XY).                 ",
    "                                                                               ",
    "Vibrato retardo       Cuántos ticks tarda en empezar el vibrato del            ",
    "                      instrumento. 00 lo apaga.                                ",
    "                                                                               ",
    "HR/compuerta          Cuántos ticks antes de la nota se leen la nota, el cierre",
    "                      de compuerta y el hard restart. Puede ser como máximo    ",
    "                      tempo-1 (con tempo 4, el máximo es 3). El bit 80 apaga   ",
    "                      el hard restart y el bit 40 apaga el cierre de compuerta.",
    "                                                                               ",
    "Onda 1er cuadro       Forma de onda del primer cuadro de la nota, casi siempre ",
    "                      09 (compuerta + bit de test). 00, FE y FF son especiales:",
    "                      dejan la onda como estaba y además cierran la compuerta  ",
    "                      (FE), la abren (FF) o no la tocan (00).                  ",
    NULL
  };

  char *tables_es[] = {
    "                                                                               ",
    "Onda, izquierda:      00    Deja la forma de onda como estaba                  ",
    "                      01-0F Demora este paso de 1 a 15 cuadros                 ",
    "                      10-DF Valores de forma de onda                           ",
    "                      E0-EF Formas de onda inaudibles 00-0F                    ",
    "                      F0-FE Ejecuta los comandos 0XY-EXY; a la derecha, el dato",
    "                      FF    Salto. A la derecha, adónde salta (00 = detener)   ",
    "                                                                               ",
    "Onda, derecha:        00-5F Notas relativas                                    ",
    "                      60-7F Notas relativas negativas (más graves)             ",
    "                      80    Deja la frecuencia como estaba                     ",
    "                      81-DF Notas absolutas de C#0 a B-7                       ",
    "                                                                               ",
    "Pulso, izquierda:     01-7F Paso de modulación de pulso: a la izquierda, el    ",
    "                            tiempo; a la derecha, la velocidad (8 bits con signo).",
    "                      8X-FX Fija el ancho de pulso: X son los 4 bits altos y la",
    "                            derecha, los 8 bits bajos.                         ",
    "                      FF    Salto. A la derecha, adónde salta (00 = detener)   ",
    "                                                                               ",
    "Filtro, izquierda:    00    Fija el corte, indicado a la derecha               ",
    "                      01-7F Paso de modulación del filtro: a la izquierda, el  ",
    "                            tiempo; a la derecha, la velocidad (8 bits con signo).",
    "                      80-F0 Parámetros del filtro: la cifra alta de la izquierda",
    "                            es el tipo (90 = pasabajos, A0 = pasabanda, etc.) y",
    "                            la derecha es resonancia/máscara de canales, como en",
    "                            el comando BXY.                                    ",
    "                      FF    Salto. A la derecha, adónde salta (00 = detener)   ",
    "                                                                               ",
    "Velocidad, vibrato:   XX YY La izquierda dice cuánto tarda en cambiar de       ",
    "                            dirección (velocidad); la derecha, cuánto se suma a",
    "                            la altura en cada tick (profundidad).              ",
    "                                                                               ",
    "Velocidad, porta.:    XX YY Un valor de 16 bits que se suma a la altura en cada",
    "                            tick. La izquierda es el byte alto y la derecha, el bajo.",
    "                                                                               ",
    "Velocidad, funktempo: XX YY Dos tempos de 8 bits que se alternan en cada fila, ",
    "                            empezando por el de la izquierda.                  ",
    "                                                                               ",
    "En el vibrato y el portamento, si XX tiene el bit alto ($80), la profundidad o ",
    "la velocidad no dependen de la nota, e YY es el divisor (más alto = resultado  ",
    "más chico y más tiempo de proceso).                                            ",
    NULL
  };

  // Cabrita: Spanish help when the interface is in Spanish
  int sp = skin_spanish();
  char **k_mac = sp ? mackeys_es : mackeys, **k_gen = sp ? genkeys_es : genkeys;
  char **k_patt = sp ? patternkeys_es : patternkeys, **k_song = sp ? songkeys_es : songkeys;
  char **k_inst = sp ? instkeys_es : instkeys, **k_cmds = sp ? pattcmds_es : pattcmds;
  char **k_parm = sp ? instparm_es : instparm, **k_tabl = sp ? tables_es : tables;
#define HL(en, es) (sp ? (es) : (en))

  int hview = -1;
  skin_sethelp(1);   // Cabrita: the toolbar help button now closes the help
  if (getenv("CABRITA_AYUDA_DESDE")) hview = atoi(getenv("CABRITA_AYUDA_DESDE"));   // for testing: start scrolled

  int lastrow=0;

  for (;;)
  {
    int left = hview + 2;
    int right = hview + 2;
    int mac = hview + 2;

    clearscreen();
    {
      // Cabrita: each section in its own box; keys in the accent color
      int lrow = hview + 3, rrow = hview + 3;
      char *namehelp[] = { HL("Use cursor UP/DOWN to change rows", "Flechas ARRIBA/ABAJO: cambiar de fila"), NULL };
      if (!context)
      {
        lrow = helpbox(0, 41, lrow, HL("GENERAL KEYS", "TECLAS GENERALES"), k_gen, 1);
        lrow = helpbox(0, 41, lrow, HL("SONG EDIT MODE", "ORDEN DE PATRONES"), k_song, 1);
        lrow = helpbox(0, 41, lrow, HL("SONGNAME EDIT MODE", "DATOS DEL PROYECTO"), namehelp, 0);
        rrow = helpbox(41, 59, rrow, HL("PATTERN EDIT MODE", "EDITOR DE PATRONES"), k_patt, 1);
        rrow = helpbox(41, 59, rrow, HL("INSTRUMENT/TABLE EDIT MODE", "INSTRUMENTO Y TABLAS"), k_inst, 1);
        rrow = helpbox(41, 59, rrow, HL("MAC KEYS", "TECLAS DE MAC"), k_mac, 1);
        left = (lrow > rrow) ? lrow : rrow;
        left = helpbox(0, 100, left, HL("PATTERN COMMANDS", "COMANDOS DE PATRÓN"), k_cmds, 2);
        left = helpbox(0, 100, left, HL("INSTRUMENT PARAMETERS", "PARÁMETROS DEL INSTRUMENTO"), k_parm, 3);
        left = helpbox(0, 100, left, HL("TABLES", "TABLAS"), k_tabl, 3);
      }
      else
      {
        left = lrow;
        switch (editorInfo.editmode)
        {
          case EDIT_PATTERN:
          left = helpbox(0, 100, left, HL("PATTERN EDIT MODE", "EDITOR DE PATRONES"), k_patt, 1);
          left = helpbox(0, 100, left, HL("PATTERN COMMANDS", "COMANDOS DE PATRÓN"), k_cmds, 2);
          break;
          case EDIT_ORDERLIST:
          left = helpbox(0, 100, left, HL("SONG EDIT MODE", "ORDEN DE PATRONES"), k_song, 1);
          break;
          case EDIT_INSTRUMENT:
          left = helpbox(0, 100, left, HL("INSTRUMENT/TABLE EDIT MODE", "INSTRUMENTO Y TABLAS"), k_inst, 1);
          left = helpbox(0, 100, left, HL("INSTRUMENT PARAMETERS", "PARÁMETROS DEL INSTRUMENTO"), k_parm, 3);
          break;
          case EDIT_NAMES:
          left = helpbox(0, 100, left, HL("SONGNAME EDIT MODE", "DATOS DEL PROYECTO"), namehelp, 0);
          break;
          case EDIT_TABLES:
          left = helpbox(0, 100, left, HL("INSTRUMENT/TABLE EDIT MODE", "INSTRUMENTO Y TABLAS"), k_inst, 1);
          left = helpbox(0, 100, left, HL("TABLES", "TABLAS"), k_tabl, 3);
          break;
          default:
          break;
        }
      }
    }

    if(!lastrow) lastrow=left;

    printblank(0, 0, MAX_COLUMNS);
    if (skin_active) sprintf(textbuffer, "%s", HL("Help", "Ayuda"));   // Cabrita: the app name is in the menu bar
    else sprintf(textbuffer, HL("%s Online Help", "%s - Ayuda"), programname);
    printtext(0, 0, HELP_HEADER, textbuffer);
    if(standalone) {
      printtext(55, 0, HELP_HEADER, HL("Arrows/PgUp/PgDn/Home/End scroll, ESC exits", "Flechas/RePág/AvPág/Inicio/Fin: mover · ESC: salir"));
    } else {
      printtext(34, 0, HELP_HEADER, HL("Arrows/PgUp/PgDn/Home/End scroll, F12 toggles context, others exit", "Flechas/RePág/AvPág: mover · F12: contexto · otra: salir"));
    }
    printbg(0, 0, 1, MAX_COLUMNS);

    fliptoscreen();
    {
      // for testing: CABRITA_AYUDA_PASOS=n presses the down arrow n times, one frame each
      static int pasos = -1;
      if (pasos < 0) pasos = getenv("CABRITA_AYUDA_PASOS") ? atoi(getenv("CABRITA_AYUDA_PASOS")) : 0;
      if (pasos > 0) { pasos--; key = 0; rawkey = KEY_DOWN; mouseb = 0; }
      else waitkeymousenoupdate();
    }


    if (win_quitted)
    {
      exitprogram = 1;
      break;
    }

    switch(rawkey)
    {
      case KEY_LEFT:
      case KEY_UP:
        hview++;
        break;

      case KEY_RIGHT:
      case KEY_DOWN:
        hview--;
        break;

      case KEY_PGUP:
        hview+=PGUPDNREPEAT;
        break;

      case KEY_PGDN:
        hview-=PGUPDNREPEAT;
        break;

      case KEY_HOME:
      hview = -1;
      break;

      case KEY_END:
      hview = -(lastrow-MAX_ROWS+1+skin_extrarows());
      break;

      case KEY_F12:
        context = !context;
        hview = -1;
        lastrow = 0;
        continue;
        break;

    case KEY_ESC:
      goto EXITHELP;
      break;

      default:
      // Cabrita: modifier keys and Command shortcuts (a screenshot with Cmd+Shift+4, the
      // menus) do not close the help; any other key does
      if ((rawkey == SDLK_LMETA) || (rawkey == SDLK_RMETA) || (rawkey == SDLK_LSUPER) || (rawkey == SDLK_RSUPER) ||
          (rawkey == SDLK_LALT) || (rawkey == SDLK_RALT) || (rawkey == SDLK_CAPSLOCK) || (metapressed)) break;
      if (rawkey && !standalone) goto EXITHELP;

      break;
    }

    if ((mouseb) && (mousey == 1)) hview++;
    if ((mouseb) && (mousey == MAX_ROWS-1)) hview--;

    if (hview > -1) hview = -1;
    if (hview < -(lastrow-MAX_ROWS+1+skin_extrarows())) hview = -(lastrow-MAX_ROWS+1+skin_extrarows());
    if ((mouseb) && (!prevmouseb) && (!mousey)) break;
  }
  EXITHELP: ;
  skin_sethelp(0);
  if(!standalone) {
    printmainscreen();
    key = 0;
    rawkey = 0;
  }
}

