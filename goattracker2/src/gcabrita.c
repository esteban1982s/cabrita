// Cabrita © 2026 Esteban Sebastiani. Basado en GoatTracker 2.76 (Lasse Öörni y colaboradores).
// Licencia GPL v2 o posterior: ver el archivo copying.
//
// Cabrita: per-song settings (see gcabrita.h)

#include <string.h>
#include "goattrk2.h"
#include "gcabrita.h"

SONGSETTINGS songsettings;
float song_a4 = 440.0f;
float song_bpm = 0.0f;
int song_rowsperbeat = 4;
void (*songsettings_hook)(void) = NULL;

#define PALCLOCK 985248.0
#define NTSCCLOCK 1022727.0

static unsigned rd8(FILE *h) { int c = fgetc(h); return (c == EOF) ? 0 : (unsigned)c; }

void songsettings_read(FILE *handle)
{
  unsigned char id[4];
  memset(&songsettings, 0, sizeof songsettings);
  if (!handle) return;
  if (fread(id, 4, 1, handle) != 1 || memcmp(id, "CBRT", 4)) return;
  unsigned version = rd8(handle);
  if (version < 1) return;
  songsettings.ntsc = rd8(handle) ? 1 : 0;
  songsettings.sidmodel = rd8(handle) ? 1 : 0;
  songsettings.multiplier = rd8(handle);
  songsettings.adparam = rd8(handle);
  songsettings.adparam |= rd8(handle) << 8;
  {
    unsigned long mhz = rd8(handle);
    mhz |= (unsigned long)rd8(handle) << 8;
    mhz |= (unsigned long)rd8(handle) << 16;
    mhz |= (unsigned long)rd8(handle) << 24;
    songsettings.a4 = mhz / 1000.0f;
  }
  songsettings.finevibrato = rd8(handle) ? 1 : 0;
  songsettings.optimizepulse = rd8(handle) ? 1 : 0;
  songsettings.optimizerealtime = rd8(handle) ? 1 : 0;
  songsettings.rowsperbeat = 4;
  if (version >= 2)
  {
    unsigned cb = rd8(handle);
    cb |= rd8(handle) << 8;
    songsettings.bpm = cb / 100.0f;
    songsettings.rowsperbeat = rd8(handle);
    if (songsettings.rowsperbeat < 1 || songsettings.rowsperbeat > 32) songsettings.rowsperbeat = 4;
  }
  if (songsettings.multiplier > 16) songsettings.multiplier = 1;
  songsettings.present = 1;
}

void songsettings_write(FILE *handle)
{
  unsigned long mhz = (unsigned long)(song_a4 * 1000.0f + 0.5f);
  unsigned cb = (unsigned)(song_bpm * 100.0f + 0.5f);
  unsigned char b[20];
  memcpy(b, "CBRT", 4);
  b[4] = 2;
  b[5] = editorInfo.ntsc ? 1 : 0;
  b[6] = editorInfo.sidmodel ? 1 : 0;
  b[7] = editorInfo.multiplier;
  b[8] = editorInfo.adparam & 0xff;
  b[9] = (editorInfo.adparam >> 8) & 0xff;
  b[10] = mhz & 0xff; b[11] = (mhz >> 8) & 0xff; b[12] = (mhz >> 16) & 0xff; b[13] = (mhz >> 24) & 0xff;
  b[14] = editorInfo.finevibrato ? 1 : 0;
  b[15] = editorInfo.optimizepulse ? 1 : 0;
  b[16] = editorInfo.optimizerealtime ? 1 : 0;
  if (cb > 65535) cb = 0;
  b[17] = cb & 0xff; b[18] = (cb >> 8) & 0xff;                    // version 2: exact tempo
  b[19] = (unsigned char)song_rowsperbeat;
  fwrite(b, sizeof b, 1, handle);
}

// Frequency table for song_a4 (real Hz) on the current clock. calculatefreqtable()
// assumes the PAL clock, so the pitch is converted to its PAL equivalent.
void cabrita_retune(void)
{
  extern unsigned customclockrate;
  double clock = customclockrate ? (double)customclockrate : (editorInfo.ntsc ? NTSCCLOCK : PALCLOCK);
  if (song_a4 <= 0.0f) song_a4 = 440.0f;
  basepitch = (float)(song_a4 * PALCLOCK / clock);
  calculatefreqtable();
}

void songsettings_apply(void)
{
  if (!songsettings.present) return;
  editorInfo.ntsc = songsettings.ntsc;
  editorInfo.sidmodel = songsettings.sidmodel;
  editorInfo.multiplier = songsettings.multiplier;
  editorInfo.adparam = songsettings.adparam;
  editorInfo.finevibrato = songsettings.finevibrato;
  editorInfo.optimizepulse = songsettings.optimizepulse;
  editorInfo.optimizerealtime = songsettings.optimizerealtime;
  song_a4 = (songsettings.a4 > 0.0f) ? songsettings.a4 : 440.0f;
  song_bpm = songsettings.bpm;
  song_rowsperbeat = songsettings.rowsperbeat ? songsettings.rowsperbeat : 4;
  cabrita_retune();
  if (songsettings_hook) songsettings_hook();
}

void cabrita_getsettings(SONGSETTINGS *s)
{
  memset(s, 0, sizeof *s);
  s->present = 1;
  s->ntsc = editorInfo.ntsc;
  s->sidmodel = editorInfo.sidmodel;
  s->multiplier = editorInfo.multiplier;
  s->adparam = editorInfo.adparam;
  s->a4 = song_a4;
  s->finevibrato = editorInfo.finevibrato;
  s->optimizepulse = editorInfo.optimizepulse;
  s->optimizerealtime = editorInfo.optimizerealtime;
  s->bpm = song_bpm;
  s->rowsperbeat = song_rowsperbeat;
}

void cabrita_setsettings(const SONGSETTINGS *s)
{
  editorInfo.ntsc = s->ntsc ? 1 : 0;
  editorInfo.sidmodel = s->sidmodel ? 1 : 0;
  editorInfo.multiplier = (s->multiplier > 16) ? 16 : s->multiplier;
  editorInfo.adparam = s->adparam & 0xffff;
  song_a4 = (s->a4 >= 300.0f && s->a4 <= 600.0f) ? s->a4 : 440.0f;
  song_bpm = (s->bpm >= 20.0f && s->bpm <= 600.0f) ? s->bpm : 0.0f;
  song_rowsperbeat = (s->rowsperbeat >= 1 && s->rowsperbeat <= 32) ? s->rowsperbeat : 4;
  cabrita_retune();
  if (songsettings_hook) songsettings_hook();
}

// How the exported .sid is called (PSID speed flags as GoatTracker writes them):
//   PAL 1x: video frame (VBI, 312 lines x 63 cycles = 50.125 Hz);
//   NTSC 1x: "CIA" with no timer set, so players use the KERNAL default $4295 (60 Hz);
//   other speeds: CIA timer 0x42c6 / 0x4cc7 divided by the speed (period = value + 1);
//   exact tempo (Cabrita): CIA timer for the chosen BPM.
// The editor plays at this same rate, so it sounds exactly like the .sid.
double cabrita_naturalrate(int ntsc, int multiplier, unsigned customclock)
{
  double clock = customclock ? customclock : (ntsc ? 1022727.0 : 985248.0);
  double period;
  if (multiplier == 1) period = ntsc ? 0x4295 + 1 : 19656.0;
  else if (multiplier > 1) period = (ntsc ? 0x42c6 : 0x4cc7) / multiplier + 1;
  else period = (ntsc ? 0x42c6 : 0x4cc7) * 2 + 1;
  return clock / period;
}

double cabrita_tickrate(int ntsc, int multiplier, unsigned customclock)
{
  long p = cabrita_bpmperiod();
  if (p) return (customclock ? customclock : (ntsc ? 1022727.0 : 985248.0)) / p;
  return cabrita_naturalrate(ntsc, multiplier, customclock);
}

// Frames per row where the song starts: tempo commands (Fxx) or funktempo (Exx, two
// alternating values from the speed table) on the first row of each voice; otherwise
// the default. The natural tempos of the C64 come from these whole frame counts.
void cabrita_currenttempo(int *a, int *b)
{
  int t = editorInfo.multiplier ? 6 * editorInfo.multiplier : 6;
  *a = *b = t;
  for (int c = 0; c < numchannels; c++)
  {
    int o = 0, e = -1;
    while (o < songlen[0][c])
    {
      int x = songorder[0][c][o++];
      if (x == LOOPSONG) break;
      if (x < REPEAT) { e = x; break; }
    }
    if (e < 0 || e >= MAX_PATT) continue;
    unsigned char *p = &pattern[e][0];
    if (p[0] == ENDPATT) continue;
    int cmd = p[2], d = p[3];
    if (cmd == CMD_SETTEMPO && (d & 0x7f) >= 3) *a = *b = d & 0x7f;
    if (cmd == CMD_FUNKTEMPO && d >= 1 && d <= MAX_TABLELEN)
    {
      int l = ltable[STBL][d - 1], r = rtable[STBL][d - 1];
      if (l >= 2 && r >= 2 && l < 0x80 && r < 0x80) { *a = l; *b = r; }
    }
  }
}

double cabrita_ticksperrow(void)
{
  int a, b;
  cabrita_currenttempo(&a, &b);
  return (a + b) / 2.0;
}

double cabrita_framerate(void)
{
  extern unsigned customclockrate;
  return cabrita_naturalrate(editorInfo.ntsc, editorInfo.multiplier, customclockrate);
}

long cabrita_bpmperiod(void)
{
  extern unsigned customclockrate;
  if (song_bpm <= 0.0f) return 0;
  double clock = customclockrate ? (double)customclockrate : (editorInfo.ntsc ? NTSCCLOCK : PALCLOCK);
  double tpr = cabrita_ticksperrow();
  double p = clock * 60.0 / (song_bpm * song_rowsperbeat * tpr);
  if (p < 2000.0 || p > 65536.0) return 0;
  return (long)(p + 0.5);
}

int cabrita_usecia(void)
{
  return (editorInfo.multiplier > 1) || (!editorInfo.multiplier) || (cabrita_bpmperiod() > 0);
}

static void wavetable_range(int ins, int *lo, int *hi, int *absolute)
{
  *lo = *hi = 0; *absolute = 0;
  if (ins < 1 || ins >= MAX_INSTR) return;
  int pos = instr[ins].ptr[WTBL];
  if (!pos) return;
  pos--;
  unsigned char seen[MAX_TABLELEN];
  memset(seen, 0, sizeof seen);
  for (int steps = 0; steps < MAX_TABLELEN && pos >= 0 && pos < MAX_TABLELEN && !seen[pos]; steps++)
  {
    seen[pos] = 1;
    int l = ltable[WTBL][pos], r = rtable[WTBL][pos];
    if (l == 0xff) { if (!r) break; pos = r - 1; continue; }        // jump or end
    if (l >= 0xf0) { pos++; continue; }                             // command row
    if (r <= 0x5f) { if (r > *hi) *hi = r; }                        // relative up
    else if (r <= 0x7f) { int d = r - 0x80; if (d < *lo) *lo = d; } // relative down
    else if (r >= 0x81) *absolute = 1;                              // absolute note
    pos++;
  }
}

int cabrita_checknotes(char *where, int wherelen, int spanish)
{
  static const char *nn[] = { "C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-" };
  int lo[MAX_INSTR], hi[MAX_INSTR], ab[MAX_INSTR], bad = 0;
  for (int i = 0; i < MAX_INSTR; i++) wavetable_range(i, &lo[i], &hi[i], &ab[i]);
  if (where && wherelen) where[0] = 0;
  for (int s = 0; s < MAX_SONGS; s++)
    for (int c = 0; c < numchannels; c++)
    {
      if (songlen[s][c] <= 0) continue;
      int trans = 0, ins = 0;
      for (int o = 0; o < songlen[s][c]; o++)
      {
        int e = songorder[s][c][o];
        if (e == LOOPSONG) break;
        if (e >= TRANSUP) { trans = e - TRANSUP; continue; }
        if (e >= TRANSDOWN) { trans = e - TRANSUP; continue; }      // 0xe0..0xef = -16..-1
        if (e >= REPEAT) continue;
        if (e >= MAX_PATT) continue;
        for (int row = 0; row < MAX_PATTROWS; row++)
        {
          unsigned char *p = &pattern[e][row * 4];
          if (p[0] == ENDPATT) break;
          if (p[1]) ins = p[1];
          if (p[0] < FIRSTNOTE || p[0] > LASTNOTE) continue;
          int n = p[0] - FIRSTNOTE + trans;
          int nlo = n + (ins ? lo[ins] : 0), nhi = n + (ins ? hi[ins] : 0);
          if (nlo < 0 || nhi > 95)
          {
            if (!bad && where && wherelen)
            {
              int q = nlo < 0 ? nlo : nhi;
              snprintf(where, wherelen, spanish ? "patrón %02X, fila %02X, voz %d: %s%s%d"
                                                : "pattern %02X, row %02X, voice %d: %s%s%d",
                       e, row, c + 1, q < 0 ? "-" : "", nn[(q % 12 + 12) % 12], q < 0 ? 0 : q / 12);
            }
            bad++;
          }
        }
      }
    }
  return bad;
}

// ------------------------------------------------------------------ filter wrap
//
// The filter table adds the speed to the cutoff every frame for as many frames as the row
// says, in 8 bits: past 0 or 255 the cutoff jumps to the other end (the sound suddenly opens
// or closes). From every place the table is entered (instruments, command A in the patterns)
// the table is followed with the cutoff it has at that point; a modulation row that takes it
// out of 0-255 is marked. Rows reached before any cutoff is set are not judged.

unsigned char cabrita_filtwrap[MAX_TABLELEN];

static int filtsim(int start, unsigned *seen, unsigned gen)
{
  int ptr = start, known = 0, cut = 0, bad = 0;
  for (int steps = 0; ptr > 0 && ptr <= MAX_TABLELEN && steps < 4096; steps++)
  {
    int key = (ptr - 1) * 257 + (known ? cut : 256);
    if (seen[key] == gen) break;               // a loop with the same state: nothing new
    seen[key] = gen;
    int l = ltable[FTBL][ptr - 1], r = rtable[FTBL][ptr - 1];
    if (l == 0xff) { ptr = r; continue; }      // jump (0 = stop)
    if (l >= 0x80)
    {
      ptr++;                                   // filter type; may be followed by a cutoff set
      if (ptr <= MAX_TABLELEN && !ltable[FTBL][ptr - 1]) { cut = rtable[FTBL][ptr - 1]; known = 1; ptr++; }
      continue;
    }
    if (!l) { cut = r; known = 1; ptr++; continue; }
    if (known)
    {
      int end = cut + l * (signed char)r;
      if (end < 0 || end > 255)
      {
        if (!cabrita_filtwrap[ptr - 1]) bad++;
        cabrita_filtwrap[ptr - 1] = 1;
      }
      cut = end & 0xff;
    }
    ptr++;
  }
  return bad;
}

int cabrita_checkfilter(char *where, int wherelen, int spanish)
{
  // cheap enough to run on every redraw of the tables: no clearing, a new generation per entry
  static unsigned seen[257 * MAX_TABLELEN], gen = 0;
  int bad = 0;
  memset(cabrita_filtwrap, 0, sizeof cabrita_filtwrap);
  if (where && wherelen) where[0] = 0;
  for (int i = 1; i < MAX_INSTR; i++)
  {
    if (!instr[i].ptr[FTBL]) continue;
    if (!++gen) { memset(seen, 0, sizeof seen); gen = 1; }
    int n = filtsim(instr[i].ptr[FTBL], seen, gen);
    if (n && !bad && where && wherelen)
    {
      int row = 0;
      for (int k = 0; k < MAX_TABLELEN; k++) if (cabrita_filtwrap[k]) { row = k + 1; break; }
      snprintf(where, wherelen, spanish ? "fila %02X, del instrumento %02X «%s»"
                                        : "row %02X, from instrument %02X \"%s\"",
               row, i, instr[i].name);
    }
    bad += n;
  }
  for (int e = 0; e < MAX_PATT; e++)
    for (int row = 0; row < MAX_PATTROWS; row++)
    {
      unsigned char *p = &pattern[e][row * 4];
      if (p[0] == ENDPATT) break;
      if (p[2] != CMD_SETFILTERPTR || !p[3]) continue;
      if (!++gen) { memset(seen, 0, sizeof seen); gen = 1; }
      int n = filtsim(p[3], seen, gen);
      if (n && !bad && where && wherelen)
      {
        int first = 0;
        for (int k = 0; k < MAX_TABLELEN; k++) if (cabrita_filtwrap[k]) { first = k + 1; break; }
        snprintf(where, wherelen, spanish ? "fila %02X, del comando A del patrón %02X (fila %02X)"
                                          : "row %02X, from command A in pattern %02X (row %02X)",
                 first, e, row);
      }
      bad += n;
    }
  return bad;
}

// ------------------------------------------------------------------ marks in the pattern grid
//
// Rows where the exported .sid starts a note late (ADSR bug), found by Verify Project. A mark
// keeps the note and instrument it had: once the row is edited it is no longer shown.

static unsigned char markon[MAX_PATT][MAX_PATTROWS];
static unsigned char markrow[MAX_PATT][MAX_PATTROWS][2];

void cabrita_clearmarks(void)
{
  memset(markon, 0, sizeof markon);
}

void cabrita_setmark(int patt, int row)
{
  if (patt < 0 || patt >= MAX_PATT || row < 0 || row >= MAX_PATTROWS) return;
  markon[patt][row] = 1;
  markrow[patt][row][0] = pattern[patt][row * 4];
  markrow[patt][row][1] = pattern[patt][row * 4 + 1];
}

int cabrita_ismarked(int patt, int row)
{
  if (patt < 0 || patt >= MAX_PATT || row < 0 || row >= MAX_PATTROWS || !markon[patt][row]) return 0;
  return markrow[patt][row][0] == pattern[patt][row * 4] && markrow[patt][row][1] == pattern[patt][row * 4 + 1];
}

double cabrita_naturalbpm(void)
{
  extern unsigned customclockrate;
  int rpb = song_rowsperbeat ? song_rowsperbeat : 4;
  return cabrita_naturalrate(editorInfo.ntsc, editorInfo.multiplier, customclockrate) * 60.0 / (cabrita_ticksperrow() * rpb);
}

int cabrita_editingnames(void)
{
  return editorInfo.editmode == EDIT_NAMES;
}
