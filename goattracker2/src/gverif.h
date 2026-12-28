// Cabrita © 2026 Esteban Sebastiani. Basado en GoatTracker 2.76 (Lasse Öörni y colaboradores).
// Licencia GPL v2 o posterior: ver el archivo copying.
//
// Cabrita: runs an exported .sid's 6502 player to measure it (CPU time per frame,
// delayed attacks from the "ADSR bug", song length) and to render it exactly.
#ifndef GVERIF_H
#define GVERIF_H

#ifdef __cplusplus
extern "C" {
#endif

typedef void (*verif_writefn)(void *user, long cycle, int reg, int value);

#define VERIF_MAXEV 512

typedef struct
{
  // header
  int version, loadaddr, initaddr, playaddr, songs, startsong, flags, datalen;
  int ntsc, model8580, sidaddr;
  int sid2addr;              // Cabrita: segundo SID (PSID v3), 0 si no hay
  int voices;                // 3 o 6
  long cpf;                 // CPU cycles between play calls
  long clock;               // CPU clock (Hz)
  // results
  long frames;              // frames run
  long loopstart, loopend;  // the player state repeats: frames [loopstart, loopend) loop forever
  int silentend;            // the loop is silent (the song ends)
  long maxcycles, p99cycles, initcycles;
  double avgcycles;
  long attacks[6], late[6], maxdelay[6];
  double firstlate[6][4];   // seconds of the first delayed attacks per voice
  int nfirstlate[6];
  int error;                // 0 ok, 1 not a PSID, 2 player ran away
  // Cabrita: dónde caen los ataques demorados: voz y cuadro (llamada al reproductor
  // desde el comienzo, contando desde 0); evkind es siempre 'd'
  int nev;
  int evvoice[VERIF_MAXEV];
  char evkind[VERIF_MAXEV];
  long evframe[VERIF_MAXEV];
} VERIFRESULT;

// Runs the .sid (PSID data in memory) for at most maxseconds, stopping at the first
// repetition of the player's state. onwrite (may be NULL) receives every SID write
// with its absolute CPU cycle. Cabrita: writes to the second SID arrive as reg + 0x20.
int verif_sid(const unsigned char *data, int len, double maxseconds, VERIFRESULT *r,
              verif_writefn onwrite, void *user);

extern int verif_findloop;   // 0: run the whole maxseconds (used when rendering)

#ifdef __cplusplus
}
#endif

#endif
