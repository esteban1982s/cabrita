// Cabrita © 2026 Esteban Sebastiani. Basado en GoatTracker 2.76 (Lasse Öörni y colaboradores).
// Licencia GPL v2 o posterior: ver el archivo copying.
//
// cabrita-sid: measures an exported .sid (what the verifier shows) and renders it
// to WAV with reSID, running the real 6502 player: it sounds exactly like the .sid.
//
//   cabrita-sid --verificar tema.sid
//   cabrita-sid --wav tema.sid tema.wav [segundos]
//
// Licence: GPL v2 or later (like GoatTracker).

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "resid/sid.h"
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
  long now;                       // cycles already rendered
  std::vector<short> out;
  long frames_end;                // stop writing after this cycle
  void upto(long cycle)
  {
    short buf[8192];
    while (now < cycle)
    {
      cycle_count dt = (cycle_count)(cycle - now);
      if (dt > 100000) dt = 100000;
      cycle_count left = dt;
      while (left > 0)
      {
        int n = sid.clock(left, buf, 8192);
        out.insert(out.end(), buf, buf + n);
      }
      now += dt;
    }
  }
};

static void onwrite(void *u, long cycle, int reg, int value)
{
  Render *r = (Render *)u;
  r->upto(cycle);
  r->sid.write(reg, value);
}

static void writewav(const char *path, const std::vector<short> &s, int rate)
{
  FILE *f = fopen(path, "wb");
  if (!f) { fprintf(stderr, "no se pudo escribir %s\n", path); exit(1); }
  unsigned int datalen = s.size() * 2, riff = 36 + datalen, br = rate * 2, sr = rate;
  unsigned char h[44] = { 0 };
  memcpy(h, "RIFF", 4); memcpy(h + 4, &riff, 4); memcpy(h + 8, "WAVEfmt ", 8);
  h[16] = 16; h[20] = 1; h[22] = 1; memcpy(h + 24, &sr, 4); memcpy(h + 28, &br, 4);
  h[32] = 2; h[34] = 16; memcpy(h + 36, "data", 4); memcpy(h + 40, &datalen, 4);
  fwrite(h, 44, 1, f);
  fwrite(s.data(), 2, s.size(), f);
  fclose(f);
}

int main(int argc, char **argv)
{
  if (argc < 3) { fprintf(stderr, "uso: cabrita-sid --verificar tema.sid | --wav tema.sid tema.wav [segundos]\n"); return 2; }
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
    for (int ch = 0; ch < 3; ch++)
    {
      printf("voz%d_ataques=%ld\nvoz%d_demorados=%ld\nvoz%d_demora_max=%ld\nvoz%d_primeros=", ch + 1, r.attacks[ch], ch + 1, r.late[ch], ch + 1, r.maxdelay[ch], ch + 1);
      for (int i = 0; i < r.nfirstlate[ch]; i++) printf("%s%.2f", i ? "," : "", r.firstlate[ch][i]);
      printf("\n");
    }
    return 0;
  }
  if (!strcmp(argv[1], "--wav") && argc >= 4)
  {
    const int rate = 44100;
    double seconds = argc >= 5 ? atof(argv[4]) : 0;
    double tail = 0, fade = 0;
    if (seconds <= 0)
    {
      // the whole song: up to where it ends (+2 s of release), or one pass and a 4 s fade
      if (r.silentend) { seconds = r.loopstart / fps; tail = 2.0; }
      else { seconds = r.frames / fps; tail = 4.0; fade = 4.0; }
    }
    Render *rd = new Render();
    rd->now = 0;
    rd->sid.set_chip_model(r.model8580 ? MOS8580 : MOS6581);
    rd->sid.set_sampling_parameters((double)r.clock, SAMPLE_RESAMPLE_INTERPOLATE, rate);
    rd->sid.reset();
    VERIFRESULT r2;
    verif_findloop = 0;
    verif_sid(d.data(), (int)d.size(), seconds + tail, &r2, onwrite, rd);
    rd->upto(r2.initcycles + r2.frames * r2.cpf);
    std::vector<short> &s = rd->out;
    if (fade > 0)
    {
      long n = (long)(fade * rate), start = (long)s.size() - n;
      for (long i = start < 0 ? 0 : start; i < (long)s.size(); i++) s[i] = (short)(s[i] * (double)(s.size() - i) / n);
    }
    else
    {
      // trim the silence at the end (keep 0.3 s)
      long last = (long)s.size() - 1;
      while (last > 0 && abs(s[last]) < 8) last--;
      long keep = last + (long)(0.3 * rate);
      if (keep < (long)s.size()) s.resize(keep);
    }
    writewav(argv[3], s, rate);
    printf("segundos=%.2f\n", s.size() / (double)rate);
    return 0;
  }
  return 2;
}
