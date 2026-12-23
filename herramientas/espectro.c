// espectro: picos del espectro de un tramo de un WAV mono 16 bit.
// Uso: espectro archivo.wav t0_seg dur_seg [fmax_hz] [npicos]
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

int main(int argc, char **argv)
{
    if (argc < 4) { fprintf(stderr, "uso: espectro wav t0 dur [fmax] [npicos]\n"); return 1; }
    double t0 = atof(argv[2]), dur = atof(argv[3]);
    double fmax = argc > 4 ? atof(argv[4]) : 5000;
    int np = argc > 5 ? atoi(argv[5]) : 20;
    FILE *f = fopen(argv[1], "rb"); if (!f) { perror("wav"); return 1; }
    static unsigned char hdr[8192]; size_t hn = fread(hdr, 1, sizeof hdr, f);
    long off = -1; for (size_t i = 0; i + 4 < hn; i++) if (!memcmp(hdr + i, "data", 4)) { off = i + 8; break; }
    if (off < 0) { fprintf(stderr, "sin chunk data\n"); return 1; }
    int rate = 44100, n = (int)(dur * rate);
    short *s = malloc(n * sizeof(short));
    fseek(f, off + (long)(t0 * rate) * 2, SEEK_SET);
    n = fread(s, 2, n, f); fclose(f);
    double step = 2.0;                          // resolución de 2 Hz
    int nb = (int)(fmax / step);
    double *mag = calloc(nb, sizeof(double));
    for (int b = 1; b < nb; b++) {
        double fr = b * step, re = 0, im = 0, w = 2 * M_PI * fr / rate;
        for (int i = 0; i < n; i++) {
            double win = 0.5 - 0.5 * cos(2 * M_PI * i / (n - 1));
            re += s[i] * win * cos(w * i); im -= s[i] * win * sin(w * i);
        }
        mag[b] = sqrt(re * re + im * im) / n;
    }
    double mx = 0; for (int b = 1; b < nb; b++) if (mag[b] > mx) mx = mag[b];
    // picos locales
    for (int k = 0; k < np; k++) {
        int best = -1; double bv = 0;
        for (int b = 2; b < nb - 1; b++)
            if (mag[b] > bv && mag[b] >= mag[b-1] && mag[b] >= mag[b+1]) { bv = mag[b]; best = b; }
        if (best < 0 || bv <= 0) break;
        printf("%8.1f Hz  %6.1f dB\n", best * step, 20 * log10(bv / mx));
        for (int b = best - 6; b <= best + 6; b++) if (b > 0 && b < nb) mag[b] = 0;   // ±12 Hz
    }
    return 0;
}
