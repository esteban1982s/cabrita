#ifndef GSOUND_H
#define GSOUND_H

#ifdef GSOUND_C

#ifdef __WIN32__
#include <winioctl.h>
#else
#include <sys/stat.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include "cwsid.h"
#endif

#endif

#define MINMIXRATE 11025
#define MAXMIXRATE 48000
#define MINBUF 20
#define MAXBUF 2000
#define DEFAULTBUF 100
#define DEFAULTMIXRATE 44100

#define PALFRAMERATE 50
#define PALCLOCKRATE 985248
#define NTSCFRAMERATE 60
#define NTSCCLOCKRATE 1022727

#define MIXBUFFERSIZE 65536

int sound_init(unsigned b, unsigned mr, unsigned writer, unsigned hardsid, unsigned m, unsigned ntsc, unsigned multiplier, unsigned catweasel, unsigned interpolate, unsigned customclockrate);
void sound_uninit(void);
void sound_suspend(void);
void sound_flush(void);

// Cabrita: what the screen shows while playing is what is being heard, not what the
// player has just computed (that is one audio buffer ahead).
#ifndef MAX_CHN
#define MAX_CHN 3
#endif
typedef struct
{
  long long sample;                  // first audio sample of this player frame
  int gen;                           // playback started by initsong (see sound_flush)
  unsigned pattptr[MAX_CHN];
  unsigned char pattnum[MAX_CHN], songptr[MAX_CHN], advance[MAX_CHN];
  unsigned char env[MAX_CHN], note[MAX_CHN], instr[MAX_CHN];   // for the channel meters
  int tmin, tsec, tframe;
} PLAYVIEW;
int sound_getview(PLAYVIEW *v);      // 1 if v holds the frame being heard now

#endif
