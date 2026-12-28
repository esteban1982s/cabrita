// Cabrita: archivo modificado por Esteban Sebastiani (diciembre de 2026) a partir de
// GoatTracker 2.76 "Silver Fork". Lista de cambios en CAMBIOS.md. Licencia GPL v2 o posterior.
//
//
// GOATTRACKER sound routines
//

#define GSOUND_C


#include "goattrk2.h"
#include "gcabrita.h"

// General / reSID output
int playspeed;
int initted = 0;
int firsttimeinit = 1;
unsigned framerate = PALFRAMERATE;
Sint16 *buffer = NULL;
Sint16 *buffer2 = NULL;   // Cabrita: segundo SID (proyectos de 6 voces)
FILE *writehandle = NULL;

void sound_playrout(void);
void sound_mixer(Sint32 *dest, unsigned samples);

// Cabrita: GoatTracker could also play through a real SID on a HardSID or CatWeasel card
// (Windows and Linux drivers); none exists for macOS and that code was removed.
int sound_init(unsigned b, unsigned mr, unsigned writer, unsigned model, unsigned ntsc, unsigned multiplier, unsigned interpolate, unsigned customclockrate)
{
  sound_uninit();

  if (multiplier)
  {
    if (ntsc)
    {
      framerate = NTSCFRAMERATE * multiplier;
      snd_bpmtempo = 150 * multiplier;
    }
    else
    {
      framerate = PALFRAMERATE * multiplier;
      snd_bpmtempo = 125 * multiplier;
    }
  }
  else
  {
    if (ntsc)
    {
      framerate = NTSCFRAMERATE / 2;
      snd_bpmtempo = 150 / 2;
    }
    else
    {
      framerate = PALFRAMERATE / 2;
      snd_bpmtempo = 125 / 2;
    }
  }

  if (!buffer) buffer = (Sint16*)malloc(MIXBUFFERSIZE * sizeof(Sint16));
  if (!buffer) return 0;
  if (!buffer2) buffer2 = (Sint16*)malloc(MIXBUFFERSIZE * sizeof(Sint16));
  if (!buffer2) return 0;

  if (writer)
    writehandle = fopen("sidaudio.raw", "wb");

  playspeed = mr;
  if (playspeed < MINMIXRATE) playspeed = MINMIXRATE;
  if (playspeed > MAXMIXRATE) playspeed = MAXMIXRATE;
  if (b < MINBUF) b = MINBUF;
  if (b > MAXBUF) b = MAXBUF;

  if (firsttimeinit)
  {
    // Cabrita: the device is stereo (6 voices: SID 1 left, SID 2 right; 3 voices: the same
    // signal on both sides, as before); mono if the system does not give stereo
    if (!snd_init(mr, SIXTEENBIT|STEREO, b, 1, 0))
      if (!snd_init(mr, SIXTEENBIT|MONO, b, 1, 0)) return 0;
    firsttimeinit = 0;
  }
  playspeed = snd_mixrate;
  sid_init(playspeed, model, ntsc, interpolate & 1, customclockrate, interpolate >> 1);
  snd_tickrate = cabrita_tickrate(ntsc, multiplier, customclockrate);

  snd_player = &sound_playrout;
  snd_setcustommixer(sound_mixer);

  initted = 1;
  return 1;
}

void sound_uninit(void)
{
  if (!initted) return;
  initted = 0;

  // Apparently a delay is needed to make sure the sound timer thread is
  // not mixing stuff anymore, and we can safely delete related structures
  SDL_Delay(50);

  snd_setcustommixer(NULL);
  snd_player = NULL;

  if (writehandle)
  {
    fclose(writehandle);
    writehandle = NULL;
  }
  
  if (buffer)
  {
    free(buffer);
    buffer = NULL;
    if (buffer2) free(buffer2);
    buffer2 = NULL;
  }

}

void sound_suspend(void)
{
}

// ---- Cabrita: screen in step with the audio
#include <time.h>
#define VIEWRING 1024
static PLAYVIEW viewring[VIEWRING];
static volatile long viewhead = 0;          // frames recorded (audio thread)
static volatile int viewgen = 0;            // bumped when playback starts
static volatile long long mixedsamples = 0; // samples generated so far (audio thread)
static volatile long long anchorsample = 0; // first sample of the latest audio callback
static volatile double anchortime = 0.0, lastmixtime = 0.0;
static double viewlatency = -1.0;           // seconds from generating a sample to hearing it

static double nowseconds(void)
{
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec + ts.tv_nsec * 1e-9;
}

// called after each player frame, in the audio thread
static void recordview(void)
{
  extern CHN chn[];
  extern int timemin, timesec, timeframe;
  PLAYVIEW *v = &viewring[viewhead % VIEWRING];
  int c;
  v->sample = mixedsamples;
  v->gen = viewgen;
  for (c = 0; c < numchannels; c++)
  {
    v->pattptr[c] = chn[c].pattptr;
    v->pattnum[c] = chn[c].pattnum;
    v->songptr[c] = chn[c].songptr;
    v->advance[c] = chn[c].advance;
    v->env[c] = (unsigned char)sid_envlevel(c);
    v->note[c] = chn[c].note;
    v->instr[c] = chn[c].instr;
  }
  v->tmin = timemin; v->tsec = timesec; v->tframe = timeframe;
  __atomic_add_fetch(&viewhead, 1, __ATOMIC_RELEASE);
}

// called for each block the mixer fills, in the audio thread
static void countmixed(unsigned samples)
{
  double t = nowseconds();
  // a new audio callback starts when the mixer was idle for a while: its first sample
  // goes to the output now, after what the device still has queued
  if (t - lastmixtime > 0.002) { anchorsample = mixedsamples; anchortime = t; }
  lastmixtime = t;
  mixedsamples += samples;
}

int sound_getview(PLAYVIEW *out)
{
  long head, i, n;
  long long heard;
  int gen = viewgen;
  if ((!initted) || (!isplaying()) || (!snd_mixrate)) return 0;
  if (viewlatency < 0.0)
  {
    // what the output device keeps queued after our buffer is handed over (about two
    // device periods on macOS); CABRITA_LATENCIA_MS adjusts it
    const char *e = getenv("CABRITA_LATENCIA_MS");
    viewlatency = (e && *e) ? atof(e) / 1000.0 : 0.020;
  }
  heard = anchorsample + (long long)((nowseconds() - anchortime - viewlatency) * snd_mixrate);
  if (heard > mixedsamples) heard = mixedsamples;
  head = __atomic_load_n(&viewhead, __ATOMIC_ACQUIRE);
  n = (head < VIEWRING) ? head : VIEWRING;
  {
    PLAYVIEW *best = NULL, *oldest = NULL;
    for (i = 1; i <= n; i++)
    {
      PLAYVIEW *v = &viewring[(head - i) % VIEWRING];
      if (v->gen != gen) break;
      oldest = v;
      if (v->sample <= heard) { best = v; break; }
    }
    if (!best) best = oldest;            // playback just started: its first frame
    if (!best) return 0;
    *out = *best;
  }
  return 1;
}

void sound_flush(void)
{
  viewgen++;   // Cabrita: a new playback, forget the frames of the previous one
}



void sound_playrout(void)
{
  playroutine();
  recordview();
}

void sound_mixer(Sint32 *dest, unsigned samples)
{
  int c;
  int stereo = (snd_mixmode & STEREO) != 0;

  if (!initted) return;
  if (samples > MIXBUFFERSIZE) return;
  if (!buffer) return;

  countmixed(samples);
  sid_stopped = !isplaying();   // Cabrita: a chip at rest may leave out what only matters while playing
  if (numchannels > 3)
  {
    // Cabrita: 6 voices. SID 1 to the left and SID 2 to the right (as in GoatTracker Stereo,
    // the exported .sid and cabrita-sid's WAV); both summed if the device is mono.
    // The raw writer keeps one channel: the sum.
    sid_fillbuffer2(buffer, buffer2, samples, editorInfo.adparam);
    if (stereo)
      for (c = 0; c < samples; c++)
      {
        dest[2*c] = buffer[c];
        dest[2*c+1] = buffer2[c];
      }
    else
      for (c = 0; c < samples; c++)
        dest[c] = buffer[c] + buffer2[c];
    if (writehandle)
      for (c = 0; c < samples; c++)
      {
        Sint32 v = buffer[c] + buffer2[c];
        Sint16 m = (Sint16)(v > 32767 ? 32767 : (v < -32768 ? -32768 : v));
        fwrite(&m, sizeof m, 1, writehandle);
      }
    return;
  }
  sid_fillbuffer(buffer, samples,editorInfo.adparam);
  if (writehandle)
    fwrite(buffer, samples * sizeof(Uint16), 1, writehandle);

  if (stereo)
    for (c = 0; c < samples; c++)
      dest[2*c] = dest[2*c+1] = buffer[c];
  else
    for (c = 0; c < samples; c++)
      dest[c] = buffer[c];
}

