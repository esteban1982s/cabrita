// Cabrita © 2026 Esteban Sebastiani. Basado en GoatTracker 2.76 (Lasse Öörni y colaboradores).
// Licencia GPL v2 o posterior: ver el archivo copying.
//
#ifndef GCABRITA_H
#define GCABRITA_H

// Cabrita: per-song settings, stored in a block appended to the .sng file.
// The original GoatTracker loader reads only up to the patterns, so it ignores the block.
//
// Block (17 bytes): "CBRT", version 1, ntsc, sidmodel, multiplier, adparam (16 bit LE),
// A4 in mHz (32 bit LE, 0 = automatic 440 Hz), finevibrato, optimizepulse, optimizerealtime.

#include <stdio.h>

typedef struct
{
  int present;              // 1 if the loaded song had a settings block
  int ntsc, sidmodel, multiplier;
  unsigned adparam;
  float a4;                 // concert pitch in real Hz; 0 = automatic (440)
  int finevibrato, optimizepulse, optimizerealtime;
  float bpm;                // exact tempo (0 = off: the player runs at the video / default rate)
  int rowsperbeat;          // pattern rows per beat for the exact tempo (default 4)
} SONGSETTINGS;

extern SONGSETTINGS songsettings;
extern float song_a4;               // pitch of A4 for the current song, in real Hz
extern float song_bpm;              // exact tempo of the current song (0 = off)
extern int song_rowsperbeat;
extern void (*songsettings_hook)(void);   // called after settings change (editor: reinit sound)

void songsettings_read(FILE *handle);      // right after the GoatTracker data
void songsettings_write(FILE *handle);     // current editor settings + song_a4
void songsettings_apply(void);             // loaded block -> editorInfo, tuning
void cabrita_retune(void);                 // frequency table for song_a4 and the current clock
void cabrita_getsettings(SONGSETTINGS *s);         // current editor settings
void cabrita_setsettings(const SONGSETTINGS *s);   // apply (tuning, sound) — from the Settings window
double cabrita_tickrate(int ntsc, int multiplier, unsigned customclock);   // player calls per second,
                                                    // exactly as the exported .sid is played
double cabrita_naturalrate(int ntsc, int multiplier, unsigned customclock);  // the same without exact tempo
double cabrita_ticksperrow(void);   // frames per row at the start of the song (funktempo: average)
void cabrita_currenttempo(int *a, int *b);   // the same as the two alternating values (a == b: plain tempo)
double cabrita_framerate(void);     // player calls per second for the current clock and speed, without free tempo
long cabrita_bpmperiod(void);       // CIA timer period for the exact tempo (0 = off or out of range)
int cabrita_usecia(void);
double cabrita_naturalbpm(void);    // tempo of the song without exact tempo, in BPM
int cabrita_editingnames(void);     // the editor is typing names (keys are text)           // the .sid sets a CIA timer (speeds other than 1x, or exact tempo)

// Notes that fall outside the SID frequency table (96 notes) once the orderlist
// transpose and the instrument's wavetable are applied. Returns how many; the first
// one is described in where (e.g. "patrón 0A, fila 12, voz 2: C#8").
int cabrita_checknotes(char *where, int wherelen, int spanish);

// Filter table rows whose modulation takes the cutoff past 0 or 255 (it wraps to the other
// end). Returns how many; marks them in cabrita_filtwrap (row - 1); the first is described
// in where.
int cabrita_checkfilter(char *where, int wherelen, int spanish);
extern unsigned char cabrita_filtwrap[];

// Pattern rows marked by Verify Project (attacks the .sid starts late)
void cabrita_clearmarks(void);
void cabrita_setmark(int patt, int row);
int cabrita_ismarked(int patt, int row);

#endif
