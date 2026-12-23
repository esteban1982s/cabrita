// altura: sigue la frecuencia de un parcial a lo largo del tiempo (para medir vibrato).
// Uso: altura archivo.wav t0 dur f_centro ancho_hz [ventana_s] [salto_s]
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

int main(int argc, char **argv)
{
    if (argc < 6) { fprintf(stderr, "uso: altura wav t0 dur fc ancho [ventana] [salto]\n"); return 1; }
    double t0 = atof(argv[2]), dur = atof(argv[3]), fc = atof(argv[4]), bw = atof(argv[5]);
    double win = argc > 6 ? atof(argv[6]) : 0.06, hop = argc > 7 ? atof(argv[7]) : 0.01;
    FILE *f = fopen(argv[1], "rb"); if (!f) { perror("wav"); return 1; }
    static unsigned char hdr[8192]; size_t hn = fread(hdr, 1, sizeof hdr, f);
    long off = -1; for (size_t i = 0; i + 4 < hn; i++) if (!memcmp(hdr + i, "data", 4)) { off = i + 8; break; }
    int rate = 44100, n = (int)((dur + win) * rate), w = (int)(win * rate);
    short *s = malloc(n * sizeof(short));
    fseek(f, off + (long)(t0 * rate) * 2, SEEK_SET); n = fread(s, 2, n, f); fclose(f);
    for (double t = 0; t + win <= dur + 1e-9; t += hop) {
        int i0 = (int)(t * rate); double bestf = 0, bestm = -1, m_prev = 0, m_prevprev = 0, f_prev = 0;
        double mags[2000], freqs[2000]; int k = 0;
        for (double fr = fc - bw; fr <= fc + bw && k < 2000; fr += 0.25, k++) {
            double re = 0, im = 0, om = 2 * M_PI * fr / rate;
            for (int i = 0; i < w && i0 + i < n; i++) {
                double h = 0.5 - 0.5 * cos(2 * M_PI * i / (w - 1));
                re += s[i0 + i] * h * cos(om * i); im -= s[i0 + i] * h * sin(om * i);
            }
            mags[k] = sqrt(re * re + im * im); freqs[k] = fr;
        }
        int bi = 0; for (int j = 1; j < k; j++) if (mags[j] > mags[bi]) bi = j;
        bestf = freqs[bi];
        if (bi > 0 && bi < k - 1) {                 // interpolación parabólica
            double a = mags[bi-1], b = mags[bi], c = mags[bi+1], d = 0.5 * (a - c) / (a - 2*b + c);
            bestf += d * 0.25;
        }
        printf("%.3f %.2f %.0f\n", t0 + t + win / 2, bestf, mags[bi] / w);
    }
    return 0;
}
