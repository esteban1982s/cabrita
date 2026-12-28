// Cabrita: archivo modificado por Esteban Sebastiani (diciembre de 2026) a partir de
// GoatTracker 2.76 "Silver Fork". Lista de cambios en CAMBIOS.md. Licencia GPL v2 o posterior.
//
#ifndef GSID_H
#define GSID_H

#define NUMSIDREGS 0x19
#define SIDWRITEDELAY 14 // lda $xxxx,x 4 cycles, sta $d400,x 5 cycles, dex 2 cycles, bpl 3 cycles
#define SIDWRITEDELAY2 9 // Cabrita, 6 voces (GoatTracker Stereo): lda $xxxx,x 4 cycles, sta $d400,x 5 cycles
#define SIDWAVEDELAY2 4  // Cabrita, 6 voces: and $xxxx,x 4 cycles extra

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
  float distortionrate;
  float distortionpoint;
  float distortioncfthreshold;
  float type3baseresistance;
  float type3offset;
  float type3steepness;
  float type3minimumfetresistance;
  float type4k;
  float type4b;
  float voicenonlinearity;
} FILTERPARAMS;

void sid_init(int speed, unsigned m, unsigned ntsc, unsigned interpolate, unsigned customclockrate, unsigned usefp);
int sid_fillbuffer(short *ptr, int samples,  unsigned int adparam);
int sid_fillbuffer2(short *lptr, short *rptr, int samples, unsigned int adparam);   // Cabrita: 6 voces, 2 SID
unsigned char sid_getorder(unsigned char index, unsigned int adparam);
int sid_envlevel(int v);   // Cabrita: 0-255, for the meters
// Cabrita: use the alternative SID write order (gate before AD/SR, altplayer.s) also with
// the normal hard restart. Avoids the "ADSR bug" with attack-0 instruments. On by default;
// CABRITA_ORDEN_CLASICO=1 restores the original GoatTracker behaviour.
int sid_usealtorder(unsigned int adparam);

#ifndef GSID_C
extern unsigned char sidreg[NUMSIDREGS];
extern unsigned char sidreg2[NUMSIDREGS];
extern int sid_stopped;    // Cabrita: the song is not playing (the mixer sets it before each block)
extern FILTERPARAMS filterparams;
#endif

#ifdef __cplusplus
}
#endif

#endif
