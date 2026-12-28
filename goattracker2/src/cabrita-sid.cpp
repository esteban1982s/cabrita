// Cabrita © 2026 Esteban Sebastiani. Basado en GoatTracker 2.76 (Lasse Öörni y colaboradores).
// Licencia GPL v2 o posterior: ver el archivo copying.
//
// cabrita-sid: measures an exported .sid (what the verifier shows) and renders it
// to WAV with reSIDfp, running the real 6502 player: it sounds exactly like the .sid.
//
//   cabrita-sid --verificar tema.sid
//   cabrita-sid --wav tema.sid tema.wav [segundos] [--motor residfp|resid|residfp-viejo] [--frecuencia Hz]
//
// --motor (or CABRITA_MOTOR): residfp is the current reSIDfp engine (libresidfp 1.3.1, from
// the libsidplayfp project, FP2 in the editor), with newer models of the filters, the
// envelopes and the combined waveforms; it is the default since 2026-12-28 (Esteban chose it
// by ear) and comes out some 3 dB lower. resid is the reSID 0.16 engine GoatTracker came
// with, the default until then; residfp-viejo is GoatTracker's reSID-fp (FP in the editor).
// --frecuencia: sample rate of the WAV (44100 by default).
//
// Licence: GPL v2 or later (like GoatTracker).

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "resid/sid.h"
#include "resid-fp/sidfp.h"
#include "libresidfp/residfp/residfp.h"
extern "C" {
#include "gverif.h"
}

static std::vector<unsigned char> readfile(const char *path)
{
  std::vector<unsigned char> v;
  FILE *f = fopen(path, "rb");
  if (!f) return v;
  unsigned char b[65536]; size_t n;
  while ((n = fread(b, 1, sizeof b, f)) > 0) v.insert(v.end(), b, b + n);
  fclose(f);
  return v;
}

struct Render
{
  SID sid;
  SID sid2;                       // Cabrita: segundo SID (proyectos de 6 voces)
  reSIDfp::residfp *fp, *fp2;     // Cabrita: motor reSIDfp actual (el de siempre que no se pida otro); NULL = reSID
  SIDFP *old, *old2;              // Cabrita: reSID-fp de GoatTracker (--motor residfp-viejo)
  int dual;
  long now;                       // cycles already rendered
  std::vector<short> out, out2;
  long frames_end;                // stop writing after this cycle
  void upto(long cycle)
  {
    short buf[8192], buf2[8192];
    while (now < cycle)
    {
      cycle_count dt = (cycle_count)(cycle - now);
      if (dt > 100000) dt = 100000;
      cycle_count left = dt, left2 = dt;
      if (old)
      {
        while (left > 0)
        {
          int n = old->clock(left, buf, 8192);
          out.insert(out.end(), buf, buf + n);
        }
        while (dual && left2 > 0)
        {
          int n = old2->clock(left2, buf2, 8192);
          out2.insert(out2.end(), buf2, buf2 + n);
        }
        now += dt;
        continue;
      }
      if (fp)
      {
        // reSIDfp: all the cycles at once; at most 100000 cycles = under 5000 samples
        int n = fp->clock((unsigned int)dt, buf);
        out.insert(out.end(), buf, buf + n);
        if (dual)
        {
          n = fp2->clock((unsigned int)dt, buf2);
          out2.insert(out2.end(), buf2, buf2 + n);
        }
        now += dt;
        continue;
      }
      while (left > 0)
      {
        int n = sid.clock(left, buf, 8192);
        out.insert(out.end(), buf, buf + n);
      }
      while (dual && left2 > 0)
      {
        int n = sid2.clock(left2, buf2, 8192);
        out2.insert(out2.end(), buf2, buf2 + n);
      }
      now += dt;
    }
  }
};

static void onwrite(void *u, long cycle, int reg, int value)
{
  Render *r = (Render *)u;
  r->upto(cycle);
  if (r->fp)
  {
    if (reg >= 0x20) { if (r->dual) r->fp2->write(reg - 0x20, (unsigned char)value); }
    else r->fp->write(reg, (unsigned char)value);
    return;
  }
  if (r->old)
  {
    if (reg >= 0x20) { if (r->dual) r->old2->write(reg - 0x20, value); }
    else r->old->write(reg, value);
    return;
  }
  if (reg >= 0x20) { if (r->dual) r->sid2.write(reg - 0x20, value); }
  else r->sid.write(reg, value);
}

// nc = 1 (mono) o 2 (Cabrita: estéreo, muestras intercaladas izquierda/derecha)
static void writewav(const char *path, const std::vector<short> &s, int rate, int nc = 1)
{
  FILE *f = fopen(path, "wb");
  if (!f) { fprintf(stderr, "no se pudo escribir %s\n", path); exit(1); }
  unsigned int datalen = s.size() * 2, riff = 36 + datalen, br = rate * 2 * nc, sr = rate;
  unsigned char h[44] = { 0 };
  memcpy(h, "RIFF", 4); memcpy(h + 4, &riff, 4); memcpy(h + 8, "WAVEfmt ", 8);
  h[16] = 16; h[20] = 1; h[22] = nc; memcpy(h + 24, &sr, 4); memcpy(h + 28, &br, 4);
  h[32] = 2 * nc; h[34] = 16; memcpy(h + 36, "data", 4); memcpy(h + 40, &datalen, 4);
  fwrite(h, 44, 1, f);
  fwrite(s.data(), 2, s.size(), f);
  fclose(f);
}

int main(int argc, char **argv)
{
  if (argc < 3) { fprintf(stderr, "uso: cabrita-sid --verificar tema.sid | --wav tema.sid tema.wav [segundos] [--motor residfp|resid|residfp-viejo] [--frecuencia Hz]\n"); return 2; }
  // Cabrita: opciones con nombre, en cualquier lugar después del modo; se sacan de argv
  const char *motor = getenv("CABRITA_MOTOR");
  int frecuencia = 44100;
  {
    int k = 2;
    for (int i = 2; i < argc; i++)
    {
      if (!strcmp(argv[i], "--motor") && i + 1 < argc) { motor = argv[++i]; continue; }
      if (!strcmp(argv[i], "--frecuencia") && i + 1 < argc) { frecuencia = atoi(argv[++i]); continue; }
      argv[k++] = argv[i];
    }
    argc = k;
  }
  if (frecuencia < 8000 || frecuencia > 192000) frecuencia = 44100;
  // Cabrita: sin --motor (o vacío) es reSIDfp; resid y residfp-viejo hay que pedirlos
  if (motor && !*motor) motor = NULL;
  int useresid = motor && !strcmp(motor, "resid");
  int useold = motor && !strcmp(motor, "residfp-viejo");
  int usefp = !useresid && !useold;
  if (motor && usefp && strcmp(motor, "residfp"))
  { fprintf(stderr, "motor desconocido: %s (residfp, resid o residfp-viejo)\n", motor); return 2; }
  std::vector<unsigned char> d = readfile(argv[2]);
  if (d.empty()) { fprintf(stderr, "no se pudo leer %s\n", argv[2]); return 1; }
  VERIFRESULT r;
  verif_sid(d.data(), (int)d.size(), 1200.0, &r, NULL, NULL);
  if (r.error) { printf("error=%d\n", r.error); return 1; }
  double fps = (double)r.clock / r.cpf;
  if (!strcmp(argv[1], "--verificar"))
  {
    int lines = r.ntsc ? 65 : 63;
    printf("ntsc=%d\nchip=%s\nlongitud=%.2f\ncuadros=%ld\nbucle=%.2f\nfinal_silencioso=%d\n",
           r.ntsc, r.model8580 ? "8580" : "6581", r.frames / fps, r.frames,
           r.loopstart >= 0 ? r.loopstart / fps : -1.0, r.silentend);
    printf("ciclos_cuadro=%ld\nciclos_media=%.0f\nciclos_p99=%ld\nciclos_max=%ld\nlineas_max=%.1f\nporcentaje_max=%.1f\n",
           r.cpf, r.avgcycles, r.p99cycles, r.maxcycles, (double)r.maxcycles / lines, 100.0 * r.maxcycles / r.cpf);
    printf("bytes=%d\ndireccion=%04X-%04X\n", r.datalen, r.loadaddr, r.loadaddr + r.datalen - 1);
    if (r.sid2addr) printf("sid2=%04X\n", r.sid2addr);
    for (int ch = 0; ch < r.voices; ch++)
    {
      printf("voz%d_ataques=%ld\nvoz%d_demorados=%ld\nvoz%d_demora_max=%ld\nvoz%d_primeros=", ch + 1, r.attacks[ch], ch + 1, r.late[ch], ch + 1, r.maxdelay[ch], ch + 1);
      for (int i = 0; i < r.nfirstlate[ch]; i++) printf("%s%.2f", i ? "," : "", r.firstlate[ch][i]);
      printf("\n");
    }
    // Cabrita: dónde caen los ataques demorados: voz (1-6), «d» y cuadro, separados por comas
    printf("eventos=");
    for (int i = 0; i < r.nev; i++) printf("%s%d%c%ld", i ? "," : "", r.evvoice[i] + 1, r.evkind[i], r.evframe[i]);
    printf("\n");
    return 0;
  }
  if (!strcmp(argv[1], "--wav") && argc >= 4)
  {
    const int rate = frecuencia;
    double seconds = argc >= 5 ? atof(argv[4]) : 0;
    double tail = 0, fade = 0;
    if (seconds <= 0)
    {
      // the whole song: up to where it ends (+2 s of release), or one pass and a 4 s fade
      if (r.silentend) { seconds = r.loopstart / fps; tail = 2.0; }
      else { seconds = r.frames / fps; tail = 4.0; fade = 4.0; }
    }
    // silence at the end: under 8. reSIDfp never goes that low: it adds a faint noise floor
    // and models the leak of the waveforms with the envelope at zero (about -50 dB), so
    // there the end is what stays under 200 (-44 dB)
    const int quiet = usefp ? 200 : 8;
    // what is kept after the last sample over that: 0.3 s. With reSIDfp it is not silence yet
    // (the floor, and often a release still going down, about -57 dB), so 1.5 s are kept and
    // faded out: the WAV ends in silence without a step
    const double keepsec = usefp ? 1.5 : 0.3;
    Render *rd = new Render();
    rd->now = 0;
    rd->fp = rd->fp2 = NULL;
    rd->old = rd->old2 = NULL;
    rd->dual = r.sid2addr != 0;
    if (useold)
    {
      // Cabrita: reSID-fp as the editor sets it up (gsid.cpp), with GoatTracker's default
      // distortion and filter values
      for (int k = 0; k < (rd->dual ? 2 : 1); k++)
      {
        SIDFP *e = new SIDFP;
        e->set_sampling_parameters((double)r.clock, SAMPLE_RESAMPLE_INTERPOLATE, rate);
        e->reset();
        e->set_chip_model(r.model8580 ? MOS8580 : MOS6581);
        e->get_filter().set_distortion_properties(0.50f, 3.3e6f, 1.0e-4f);
        e->get_filter().set_type3_properties(1147036.4394268463f, 274228796.97550374f, 1.0066634233403395f, 16125.154840564108f);
        e->get_filter().set_type4_properties(5.5f, 20.f);
        e->set_voice_nonlinearity(0.9613160610660189f);
        if (k) rd->old2 = e; else rd->old = e;
      }
    }
    else if (usefp)
    {
      // Cabrita: reSIDfp with its own defaults (the ones sidplayfp plays with)
      for (int k = 0; k < (rd->dual ? 2 : 1); k++)
      {
        reSIDfp::residfp *e = new reSIDfp::residfp();
        e->setChipModel(r.model8580 ? reSIDfp::CSG8580 : reSIDfp::MOS6581);
        if (!e->setSamplingParameters((double)r.clock, reSIDfp::RESAMPLE, (double)rate))
        { fprintf(stderr, "reSIDfp no acepta %d Hz\n", rate); return 1; }
        e->reset();
        if (k) rd->fp2 = e; else rd->fp = e;
      }
    }
    else
    {
      rd->sid.set_chip_model(r.model8580 ? MOS8580 : MOS6581);
      rd->sid.set_sampling_parameters((double)r.clock, SAMPLE_RESAMPLE_INTERPOLATE, rate);
      rd->sid.reset();
      if (rd->dual)
      {
        rd->sid2.set_chip_model(r.model8580 ? MOS8580 : MOS6581);
        rd->sid2.set_sampling_parameters((double)r.clock, SAMPLE_RESAMPLE_INTERPOLATE, rate);
        rd->sid2.reset();
      }
    }
    VERIFRESULT r2;
    verif_findloop = 0;
    verif_sid(d.data(), (int)d.size(), seconds + tail, &r2, onwrite, rd);
    rd->upto(r2.initcycles + r2.frames * r2.cpf);
    if (rd->dual)
    {
      // Cabrita: estéreo. SID 1 a la izquierda, SID 2 a la derecha (como el GoatTracker Stereo)
      std::vector<short> &a = rd->out, &b = rd->out2;
      size_t n = a.size() < b.size() ? a.size() : b.size();
      std::vector<short> st(n * 2);
      for (size_t i = 0; i < n; i++) { st[2 * i] = a[i]; st[2 * i + 1] = b[i]; }
      long fr = (long)n;
      if (fade > 0)
      {
        long m = (long)(fade * rate), start = fr - m;
        for (long i = start < 0 ? 0 : start; i < fr; i++)
        {
          double g = (double)(fr - i) / m;
          st[2 * i] = (short)(st[2 * i] * g); st[2 * i + 1] = (short)(st[2 * i + 1] * g);
        }
      }
      else
      {
        long last = fr - 1;
        while (last > 0 && abs(st[2 * last]) < quiet && abs(st[2 * last + 1]) < quiet) last--;
        long keep = last + (long)(keepsec * rate);
        if (keep < fr) st.resize(keep * 2); else keep = fr;
        if (usefp)
          for (long i = last + 1; i < keep; i++)
          {
            double g = (double)(keep - i) / (keep - last);
            st[2 * i] = (short)(st[2 * i] * g); st[2 * i + 1] = (short)(st[2 * i + 1] * g);
          }
      }
      writewav(argv[3], st, rate, 2);
      printf("segundos=%.2f\n", st.size() / 2 / (double)rate);
      return 0;
    }
    std::vector<short> &s = rd->out;
    if (fade > 0)
    {
      long n = (long)(fade * rate), start = (long)s.size() - n;
      for (long i = start < 0 ? 0 : start; i < (long)s.size(); i++) s[i] = (short)(s[i] * (double)(s.size() - i) / n);
    }
    else
    {
      // trim the silence at the end (keep 0.3 s; with reSIDfp, 1.5 s faded out)
      long last = (long)s.size() - 1;
      while (last > 0 && abs(s[last]) < quiet) last--;
      long keep = last + (long)(keepsec * rate);
      if (keep < (long)s.size()) s.resize(keep); else keep = (long)s.size();
      if (usefp)
        for (long i = last + 1; i < keep; i++) s[i] = (short)(s[i] * (double)(keep - i) / (keep - last));
    }
    writewav(argv[3], s, rate);
    printf("segundos=%.2f\n", s.size() / (double)rate);
    return 0;
  }
  return 2;
}
