// Cabrita: archivo modificado por Esteban Sebastiani (diciembre de 2026) a partir de
// GoatTracker 2.76 "Silver Fork". Lista de cambios en CAMBIOS.md. Licencia GPL v2 o posterior.
//
/*
 * GOATTRACKER reSID interface
 */

#define GSID_C

#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "resid/sid.h"
#include "resid-fp/sidfp.h"
#include "residfp/residfp.h"   // Cabrita: libresidfp 1.3.1 (libresidfp/), the current reSIDfp

#include "gsid.h"
#include "gsound.h"

int clockrate;
int samplerate;
unsigned char sidreg[NUMSIDREGS];
unsigned char sidreg2[NUMSIDREGS];   // Cabrita: segundo SID (voces 4-6), del GoatTracker Stereo
unsigned char sidorder[] =
  {0x18,0x17,0x16,0x15,
   0x14,0x13,0x12,0x11,0x10,0x0f,0x0e,
   0x0d,0x0c,0x0b,0x0a,0x09,0x08,0x07,
   0x06,0x05,0x04,0x03,0x02,0x01,0x00};

unsigned char altsidorder[] =
  {0x00,0x01,0x02,0x03,0x04,0x05,0x06,
   0x07,0x08,0x09,0x0a,0x0b,0x0c,0x0d,
   0x0e,0x0f,0x10,0x11,0x12,0x13,0x14,
   0x15,0x16,0x17,0x18};

SID *sid = 0;
SID *sid2 = 0;
SIDFP *sidfp2 = 0;
SIDFP *sidfp = 0;
// Cabrita: third engine, the current reSIDfp (usefp == 2 in sid_init)
static reSIDfp::residfp *sidn = 0;
static reSIDfp::residfp *sidn2 = 0;

FILTERPARAMS filterparams =
  {0.50f, 3.3e6f, 1.0e-4f,
   1147036.4394268463f, 274228796.97550374f, 1.0066634233403395f, 16125.154840564108f,
   5.5f, 20.f,
   0.9613160610660189f};

extern unsigned residdelay;
//extern unsigned adparam;


// ------------------------------------------------------------------ Cabrita: nothing to emulate
//
// With the song stopped the chips were still emulated all the time, cycle by cycle and through
// the resampling filter, to produce silence. A chip is at rest when its registers did not change
// since the last block, the three gates are off, the three envelopes are at zero and the last
// block it produced was already silent (the filters have settled). From then on its blocks are
// that same flat level and the chip is not clocked; the first register change wakes it up, before that write
// is emulated. Its oscillators simply do not advance meanwhile (their phase when a note starts
// was arbitrary anyway). The exported .sid and the WAV do not go through here.

#define IDLEBLOCKS 30     // blocks at rest before stopping (about half a second)

typedef struct
{
  unsigned char last[NUMSIDREGS];
  int quiet;              // consecutive blocks at rest
  int lastsilent;         // the last emulated block was flat (the filters have settled)
  short level;            // ...at this value (0, or the small offset the integer reSID keeps)
  unsigned wnoise;        // the new reSIDfp adds a faint noise floor: the same one while at rest
  int hpnoise;
} SIDIDLE;

#define NEWNOISE 64       // peak to peak of that noise floor (level 5: -16..15, high-passed)

static int idle6581 = 0;  // chip model, set in sid_init
int sid_stopped = 0;      // set by the mixer: the song is not playing (stopped, or test notes)

// The registers that can make a chip at rest sound. With the song stopped the instruments'
// pulse and filter tables keep running and change registers on every frame, in silence:
// with the gates off and the envelopes at zero, the old engines output nothing whatever the
// frequency, pulse width, waveform or ADSR are (and the block before was flat while they
// changed). What matters is a gate, the volume and, on the 6581, the filter (its voices
// carry an offset through it). The current reSIDfp models the leak of the waveforms at
// envelope zero (a voice is never completely silent, as on the real chip): while the song
// plays every register counts and that leak is emulated; with the song stopped it is left
// out, so the editor at rest is silent and costs nothing.
static void sigregs(const unsigned char *reg, unsigned char *out)
{
  if (sidn && !sid_stopped) { memcpy(out, reg, NUMSIDREGS); return; }
  memset(out, 0, NUMSIDREGS);
  out[0] = reg[4] & 1; out[1] = reg[11] & 1; out[2] = reg[18] & 1;
  out[3] = reg[0x18];
  if (idle6581) { out[4] = reg[0x15]; out[5] = reg[0x16]; out[6] = reg[0x17]; }
}

static SIDIDLE idle1, idle2;

static int chipenv(int chip, int v)
{
  if (sidn) return chip ? (sidn2 ? sidn2->cabritaEnvelope(v) : 0) : sidn->cabritaEnvelope(v);
  if (chip)
  {
    if (sidfp2) return sidfp2->envlevel(v);
    if (sid2) return sid2->read_state().envelope_counter[v];
    return 0;
  }
  if (sidfp) return sidfp->envlevel(v);
  if (sid) return sid->read_state().envelope_counter[v];
  return 0;
}

// 1: the chip is at rest and this block is silence without emulating it
static int chipidle(SIDIDLE *i, int chip, const unsigned char *reg)
{
  unsigned char sig[NUMSIDREGS];
  sigregs(reg, sig);
  if (memcmp(i->last, sig, NUMSIDREGS) || ((reg[4] | reg[11] | reg[18]) & 1))
  {
    memcpy(i->last, sig, NUMSIDREGS);
    i->quiet = 0;
    return 0;
  }
  if (i->quiet >= IDLEBLOCKS) return 1;
  // (the reSIDfp leak never lets a block be flat: with the song stopped it is not asked for)
  if ((i->lastsilent || (sidn && sid_stopped)) && !chipenv(chip, 0) && !chipenv(chip, 1) && !chipenv(chip, 2)) i->quiet++;
  else i->quiet = 0;
  return 0;
}

static void chipdone(SIDIDLE *i, const short *buf, int n)
{
  int c, lo, hi, tol = sidn ? NEWNOISE : 1, level;
  long sum;
  i->lastsilent = 0;
  if (n <= 0) return;
  lo = hi = buf[0];
  sum = buf[0];
  for (c = 1; c < n; c++)
  {
    if (buf[c] < lo) lo = buf[c];
    if (buf[c] > hi) hi = buf[c];
    if (!sidn && (hi - lo > tol)) return;
    sum += buf[c];
  }
  // flat, and at the level of the block before: not an offset still on its way down
  // (with the noise floor, the level is the average of the block)
  if (!sidn) level = buf[n - 1];
  else if (n < 64) return;   // too short to average the noise out
  else level = (int)((sum >= 0 ? sum + n / 2 : sum - n / 2) / n);
  c = level - i->level;
  i->level = (short)level;
  if (hi - lo > tol) return;
  if ((c < -1) || (c > 1)) return;
  i->lastsilent = 1;
}

static void chiprest(SIDIDLE *i, short *buf, int n)
{
  int c;
  if (sidn)
  {
    // the noise floor libresidfp adds to its output (Noise.h, level 5), around the rest level
    for (c = 0; c < n; c++)
    {
      int v;
      i->wnoise = i->wnoise * 1664525u + 1013904223u;
      v = (int)((i->wnoise >> 20) & 31) - 16;
      i->hpnoise = i->hpnoise + ((v - i->hpnoise) / 8);
      buf[c] = (short)(i->level + v - i->hpnoise);
    }
    return;
  }
  if (!i->level) memset(buf, 0, n * sizeof(short));
  else for (c = 0; c < n; c++) buf[c] = i->level;
}

void sid_init(int speed, unsigned m, unsigned ntsc, unsigned interpolate, unsigned customclockrate, unsigned usefp)
{
  int c;

  if (ntsc) clockrate = NTSCCLOCKRATE;
    else clockrate = PALCLOCKRATE;

  if (customclockrate)
    clockrate = customclockrate;

  samplerate = speed;
  idle6581 = (m != 1);

  // Cabrita: usefp 2 = the current reSIDfp (libresidfp); the two old engines are not created
  if (usefp != 2)
  {
    delete sidn; sidn = NULL;
    delete sidn2; sidn2 = NULL;
  }
  if (usefp == 2)
  {
    int k;
    delete sid; sid = NULL;
    delete sid2; sid2 = NULL;
    delete sidfp; sidfp = NULL;
    delete sidfp2; sidfp2 = NULL;
    for (k = 0; k < 2; k++)
    {
      reSIDfp::residfp *e = k ? sidn2 : sidn;
      if (!e) e = new reSIDfp::residfp();
      e->setChipModel((m == 1) ? reSIDfp::CSG8580 : reSIDfp::MOS6581);
      // resampling: the sinc resampler, or plain decimation if interpolation is off
      if (!e->setSamplingParameters(clockrate, interpolate ? reSIDfp::RESAMPLE : reSIDfp::DECIMATE, speed))
        e->setSamplingParameters(clockrate, reSIDfp::DECIMATE, speed);
      e->reset();
      if (k) sidn2 = e; else sidn = e;
    }
    for (c = 0; c < NUMSIDREGS; c++)
    {
      sidreg[c] = 0x00;
      sidreg2[c] = 0x00;
    }
    memset(&idle1, 0, sizeof idle1);
    memset(&idle2, 0, sizeof idle2);
    idle1.wnoise = 34653463u; idle2.wnoise = 2463534242u;
    return;
  }

  if (!usefp)
  {
    if (sidfp)
    {
      delete sidfp;
      sidfp = NULL;
    }
    if (sidfp2)
    {
      delete sidfp2;
      sidfp2 = NULL;
    }

    if (!sid) sid = new SID;
    if (!sid2) sid2 = new SID;
  }
  else
  {
    if (sid)
    {
      delete sid;
      sid = NULL;
    }
    if (sid2)
    {
      delete sid2;
      sid2 = NULL;
    }

    if (!sidfp) sidfp = new SIDFP;
    if (!sidfp2) sidfp2 = new SIDFP;
  }

  switch(interpolate)
  {
    case 0:
    if (sid) sid->set_sampling_parameters(clockrate, SAMPLE_FAST, speed);
    if (sidfp) sidfp->set_sampling_parameters(clockrate, SAMPLE_INTERPOLATE, speed);
    if (sid2) sid2->set_sampling_parameters(clockrate, SAMPLE_FAST, speed);
    if (sidfp2) sidfp2->set_sampling_parameters(clockrate, SAMPLE_INTERPOLATE, speed);
    break;

    default:
    if (sid) sid->set_sampling_parameters(clockrate, SAMPLE_INTERPOLATE, speed);
    if (sidfp) sidfp->set_sampling_parameters(clockrate, SAMPLE_RESAMPLE_INTERPOLATE, speed);
    if (sid2) sid2->set_sampling_parameters(clockrate, SAMPLE_INTERPOLATE, speed);
    if (sidfp2) sidfp2->set_sampling_parameters(clockrate, SAMPLE_RESAMPLE_INTERPOLATE, speed);
    break;
  }

  if (sid) sid->reset();
  if (sidfp) sidfp->reset();
  if (sid2) sid2->reset();
  if (sidfp2) sidfp2->reset();
  memset(&idle1, 0, sizeof idle1);
  memset(&idle2, 0, sizeof idle2);
  for (c = 0; c < NUMSIDREGS; c++)
  {
    sidreg[c] = 0x00;
    sidreg2[c] = 0x00;
  }
  if (m == 1)
  {
    if (sid) sid->set_chip_model(MOS8580);
    if (sidfp) sidfp->set_chip_model(MOS8580);
    if (sid2) sid2->set_chip_model(MOS8580);
    if (sidfp2) sidfp2->set_chip_model(MOS8580);
  }
  else
  {
    if (sid) sid->set_chip_model(MOS6581);
    if (sidfp) sidfp->set_chip_model(MOS6581);
    if (sid2) sid2->set_chip_model(MOS6581);
    if (sidfp2) sidfp2->set_chip_model(MOS6581);
  }

  if (sidfp)
  {
    sidfp->get_filter().set_distortion_properties(
      filterparams.distortionrate,
      filterparams.distortionpoint,
      filterparams.distortioncfthreshold);
    sidfp->get_filter().set_type3_properties(
      filterparams.type3baseresistance,
      filterparams.type3offset,
      filterparams.type3steepness,
      filterparams.type3minimumfetresistance);
    sidfp->get_filter().set_type4_properties(
      filterparams.type4k,
      filterparams.type4b);
    sidfp->set_voice_nonlinearity(
      filterparams.voicenonlinearity);
  }
  if (sidfp2)
  {
    sidfp2->get_filter().set_distortion_properties(
      filterparams.distortionrate,
      filterparams.distortionpoint,
      filterparams.distortioncfthreshold);
    sidfp2->get_filter().set_type3_properties(
      filterparams.type3baseresistance,
      filterparams.type3offset,
      filterparams.type3steepness,
      filterparams.type3minimumfetresistance);
    sidfp2->get_filter().set_type4_properties(
      filterparams.type4k,
      filterparams.type4b);
    sidfp2->set_voice_nonlinearity(
      filterparams.voicenonlinearity);
  }
}

int sid_usealtorder(unsigned int adparam)
{
  static int alt = -1;
  if (alt < 0)
  {
    const char *e = getenv("CABRITA_ORDEN_CLASICO");
    alt = (e && *e && *e != '0') ? 0 : 1;
  }
  return (adparam >= 0xf000) || alt;
}

unsigned char sid_getorder(unsigned char index, unsigned int adparam)
{
  if (sid_usealtorder(adparam))
    return altsidorder[index];
  else
    return sidorder[index];
}

static int fillbuffer1(short *ptr, int samples, unsigned int adparam);
static int fillbuffer2(short *lptr, short *rptr, int samples, unsigned int adparam);

int sid_fillbuffer(short *ptr, int samples, unsigned int adparam)
{
  int n;
  if (chipidle(&idle1, 0, sidreg))
  {
    chiprest(&idle1, ptr, samples);
    return samples;
  }
  n = fillbuffer1(ptr, samples, adparam);
  chipdone(&idle1, ptr, n);
  return n;
}

// Two chips: they are clocked in step, so they rest only when both are at rest
int sid_fillbuffer2(short *lptr, short *rptr, int samples, unsigned int adparam)
{
  int n, a, b;
  a = chipidle(&idle1, 0, sidreg);
  b = chipidle(&idle2, 1, sidreg2);
  if (a && b)
  {
    chiprest(&idle1, lptr, samples);
    chiprest(&idle2, rptr, samples);
    return samples;
  }
  n = fillbuffer2(lptr, rptr, samples, adparam);
  chipdone(&idle1, lptr, n);
  chipdone(&idle2, rptr, n);
  return n;
}

// Cabrita: the current reSIDfp. The registers are written with the same order and delays as
// with the old engines; then the rest of the block is produced to the exact number of samples.
// l only: one chip; l and r: two chips, one to each buffer.
static int fillnew(short *l, short *r, int samples, unsigned int adparam)
{
  int dual = (r != NULL) && (sidn2 != NULL);
  int n1 = 0, n2 = 0, c, delays;
  int badline = rand() % NUMSIDREGS;

  if (samples <= 0) return 0;
  // room for the samples the write delays produce (one every 20 cycles or so); a shorter
  // block (the tail of an audio buffer) gets the writes at once
  delays = samples >= 128;
  #define NEWSTEP(d) do { if (delays && (n1 + 8 <= samples) && (n2 + 8 <= samples)) { \
    n1 += sidn->clock((unsigned int)(d), l + n1); if (dual) n2 += sidn2->clock((unsigned int)(d), r + n2); } } while (0)
  for (c = 0; c < NUMSIDREGS; c++)
  {
    unsigned char o = sid_getorder(c, adparam);
    if (dual && ((o == 4) || (o == 11) || (o == 18))) NEWSTEP(SIDWAVEDELAY2);
    if ((badline == c) && (residdelay)) NEWSTEP(residdelay);
    sidn->write(o, sidreg[o]);
    if (dual) sidn2->write(o, sidreg2[o]);
    NEWSTEP(dual ? SIDWRITEDELAY2 : SIDWRITEDELAY);
  }
  #undef NEWSTEP
  if (n1 < samples) sidn->clock(l + n1, samples - n1);
  if (dual && (n2 < samples)) sidn2->clock(r + n2, samples - n2);
  else if (r && !dual) memset(r, 0, samples * sizeof(short));
  return samples;
}

static int fillbuffer1(short *ptr, int samples, unsigned int adparam)
{
  int tdelta;
  int tdelta2;
  int result = 0;
  int total = 0;
  int c;

  int badline;

  if (sidn) return fillnew(ptr, NULL, samples, adparam);
  badline = rand() % NUMSIDREGS;

  tdelta = clockrate * samples / samplerate;
  if (tdelta <= 0) return total;

  for (c = 0; c < NUMSIDREGS; c++)
  {
    unsigned char o = sid_getorder(c,adparam);

    // Possible random badline delay once per writing
    if ((badline == c) && (residdelay))
    {
      tdelta2 = residdelay;
      if (sid) result = sid->clock(tdelta2, ptr, samples);
      if (sidfp) result = sidfp->clock(tdelta2, ptr, samples);
      total += result;
      ptr += result;
      samples -= result;
      tdelta -= residdelay;
    }

    if (sid) sid->write(o, sidreg[o]);
    if (sidfp) sidfp->write(o, sidreg[o]);

    tdelta2 = SIDWRITEDELAY;
    if (sid) result = sid->clock(tdelta2, ptr, samples);
    if (sidfp) result = sidfp->clock(tdelta2, ptr, samples);
    total += result;
    ptr += result;
    samples -= result;
    tdelta -= SIDWRITEDELAY;

    if (tdelta <= 0) return total;
  }

  if (sid) result = sid->clock(tdelta, ptr, samples);
  if (sidfp) result = sidfp->clock(tdelta, ptr, samples);
  total += result;
  ptr += result;
  samples -= result;

  // Loop extra cycles until all samples produced
  while (samples)
  {
    tdelta = clockrate * samples / samplerate;
    if (tdelta <= 0) return total;

    if (sid) result = sid->clock(tdelta, ptr, samples);
    if (sidfp) result = sidfp->clock(tdelta, ptr, samples);
    total += result;
    ptr += result;
    samples -= result;
  }

  return total;
}


// Cabrita: proyectos de 6 voces. Los dos SID, cada uno en su lado (1 izquierda, 2 derecha), con la temporización de
// escritura del GoatTracker Stereo (lda/sta 9 ciclos, más 4 al cargar la onda). La función mono no se toca.
static int fillbuffer2(short *lptr, short *rptr, int samples, unsigned int adparam)
{
  int tdelta;
  int tdelta2;
  int result = 0;
  int total = 0;
  int c;

  int badline;

  if (sidn) return fillnew(lptr, rptr, samples, adparam);
  badline = rand() % NUMSIDREGS;

  tdelta = clockrate * samples / samplerate;
  if (tdelta <= 0) return total;

  for (c = 0; c < NUMSIDREGS; c++)
  {
    unsigned char o = sid_getorder(c,adparam);

    // Extra delay for loading the waveform
    if ((o == 4) || (o == 11) || (o == 18))
    {
      tdelta2 = SIDWAVEDELAY2;
      if (sid) result = sid->clock(tdelta2, lptr, samples);
      if (sidfp) result = sidfp->clock(tdelta2, lptr, samples);
      tdelta2 = SIDWAVEDELAY2;
      if (sid2) sid2->clock(tdelta2, rptr, samples);
      if (sidfp2) sidfp2->clock(tdelta2, rptr, samples);
      total += result;
      lptr += result;
      rptr += result;
      samples -= result;
      tdelta -= SIDWAVEDELAY2;
    }

    // Possible random badline delay once per writing
    if ((badline == c) && (residdelay))
    {
      tdelta2 = residdelay;
      if (sid) result = sid->clock(tdelta2, lptr, samples);
      if (sidfp) result = sidfp->clock(tdelta2, lptr, samples);
      tdelta2 = residdelay;
      if (sid2) sid2->clock(tdelta2, rptr, samples);
      if (sidfp2) sidfp2->clock(tdelta2, rptr, samples);
      total += result;
      lptr += result;
      rptr += result;
      samples -= result;
      tdelta -= residdelay;
    }

    if (sid) sid->write(o, sidreg[o]);
    if (sidfp) sidfp->write(o, sidreg[o]);
    if (sid2) sid2->write(o, sidreg2[o]);
    if (sidfp2) sidfp2->write(o, sidreg2[o]);

    tdelta2 = SIDWRITEDELAY2;
    if (sid) result = sid->clock(tdelta2, lptr, samples);
    if (sidfp) result = sidfp->clock(tdelta2, lptr, samples);
    tdelta2 = SIDWRITEDELAY2;
    if (sid2) sid2->clock(tdelta2, rptr, samples);
    if (sidfp2) sidfp2->clock(tdelta2, rptr, samples);
    total += result;
    lptr += result;
    rptr += result;
    samples -= result;
    tdelta -= SIDWRITEDELAY2;

    if (tdelta <= 0) return total;
  }

  tdelta2 = tdelta;
  if (sid) result = sid->clock(tdelta2, lptr, samples);
  if (sidfp) result = sidfp->clock(tdelta2, lptr, samples);
  tdelta2 = tdelta;
  if (sid2) sid2->clock(tdelta2, rptr, samples);
  if (sidfp2) sidfp2->clock(tdelta2, rptr, samples);
  total += result;
  lptr += result;
  rptr += result;
  samples -= result;

  // Loop extra cycles until all samples produced
  while (samples > 0)
  {
    tdelta = clockrate * samples / samplerate;
    if (tdelta <= 0) return total;
    tdelta2 = tdelta;
    if (sid) result = sid->clock(tdelta2, lptr, samples);
    if (sidfp) result = sidfp->clock(tdelta2, lptr, samples);
    tdelta2 = tdelta;
    if (sid2) sid2->clock(tdelta2, rptr, samples);
    if (sidfp2) sidfp2->clock(tdelta2, rptr, samples);
    total += result;
    lptr += result;
    rptr += result;
    samples -= result;
  }

  return total;
}


// Cabrita: envelope level (0-255) of a voice, for the channel meters (voces 4-6: segundo SID)
int sid_envlevel(int v)
{
  if ((v < 0) || (v > 5)) return 0;
  if (sidn) return (v >= 3) ? (sidn2 ? sidn2->cabritaEnvelope(v - 3) : 0) : sidn->cabritaEnvelope(v);
  if (v >= 3)
  {
    if (sidfp2) return sidfp2->envlevel(v - 3);
    if (sid2) return sid2->read_state().envelope_counter[v - 3];
    return 0;
  }
  if (sidfp) return sidfp->envlevel(v);
  if (sid) return sid->read_state().envelope_counter[v];
  return 0;
}
