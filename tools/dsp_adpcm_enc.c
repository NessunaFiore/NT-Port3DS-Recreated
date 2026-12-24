/* Host tool: raw s16le PCM (interleaved) -> NTA1 (per-channel Nintendo DSP-ADPCM).
 * usage: dsp_adpcm_enc <in.raw> <out.nta> <channels> <rate>
 * Layout: "NTA1", u32 rate, u32 channels, u32 samples, s16 coefs[2][16],
 * then ceil(samples/14) 8-byte frames for channel 0, then for channel 1. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FRAME 14
#define PREDICTORS 8

static int clamp16(int v) { return v > 32767 ? 32767 : (v < -32768 ? -32768 : v); }

/* Order-2 linear prediction for one frame (autocovariance method). */
static int solve_frame(const int16_t *s, long n, long at, double *a1, double *a2)
{
    double r11 = 0, r12 = 0, r22 = 0, r01 = 0, r02 = 0, det;
    long i;
    for (i = at; i < at + FRAME && i < n; ++i) {
        const double x0 = s[i], x1 = i > 0 ? s[i - 1] : 0, x2 = i > 1 ? s[i - 2] : 0;
        r11 += x1 * x1; r12 += x1 * x2; r22 += x2 * x2; r01 += x0 * x1; r02 += x0 * x2;
    }
    det = r11 * r22 - r12 * r12;
    if (det < 1.0) return 0;
    *a1 = (r01 * r22 - r02 * r12) / det;
    *a2 = (r02 * r11 - r01 * r12) / det;
    if (*a1 > 1.999) *a1 = 1.999;
    if (*a1 < -1.999) *a1 = -1.999;
    if (*a2 > 0.999) *a2 = 0.999;
    if (*a2 < -0.999) *a2 = -0.999;
    return 1;
}

/* k-means of the frame predictors into 8 coefficient pairs (Q11). */
static void build_coefs(const int16_t *s, long n, int16_t coefs[16])
{
    double c[PREDICTORS][2] = {{0, 0}, {0.9, 0}, {1.8, -0.82}, {1.5, -0.6},
                               {1.9, -0.95}, {1.0, -0.3}, {0.5, 0}, {-0.5, 0}};
    int iter, k;
    for (iter = 0; iter < 8; ++iter) {
        double sum[PREDICTORS][2];
        long count[PREDICTORS], at;
        memset(sum, 0, sizeof(sum));
        memset(count, 0, sizeof(count));
        for (at = 0; at < n; at += FRAME) {
            double a1, a2, best = 1e30;
            int pick = 0;
            if (!solve_frame(s, n, at, &a1, &a2)) continue;
            for (k = 0; k < PREDICTORS; ++k) {
                const double d = (a1 - c[k][0]) * (a1 - c[k][0]) + (a2 - c[k][1]) * (a2 - c[k][1]);
                if (d < best) { best = d; pick = k; }
            }
            sum[pick][0] += a1; sum[pick][1] += a2; ++count[pick];
        }
        for (k = 1; k < PREDICTORS; ++k) /* pair 0 stays (0,0) for transients */
            if (count[k]) { c[k][0] = sum[k][0] / (double)count[k]; c[k][1] = sum[k][1] / (double)count[k]; }
    }
    for (k = 0; k < PREDICTORS; ++k) {
        coefs[k * 2] = (int16_t)(c[k][0] * 2048.0);
        coefs[k * 2 + 1] = (int16_t)(c[k][1] * 2048.0);
    }
}

/* Encode one frame with a given predictor/scale; returns squared error. */
static double try_frame(const int16_t *in, int count, int c1, int c2, int scale,
    int h1, int h2, uint8_t *nibbles, int *out1, int *out2)
{
    double error = 0;
    int i;
    for (i = 0; i < FRAME; ++i) {
        const int target = i < count ? in[i] : 0;
        const int predicted = c1 * h1 + c2 * h2;
        const int diff = target - ((predicted + 1024) >> 11);
        const int step = 1 << scale;
        int q = (diff >= 0 ? diff + step / 2 : diff - step / 2) / step;
        int value;
        if (q > 7) q = 7;
        if (q < -8) q = -8;
        value = clamp16((q * step * 2048 + 1024 + predicted) >> 11); /* DSP decoder */
        error += (double)(target - value) * (double)(target - value);
        nibbles[i] = (uint8_t)(q & 15);
        h2 = h1;
        h1 = value;
    }
    *out1 = h1;
    *out2 = h2;
    return error;
}

static int encode_channel(FILE *out, const int16_t *s, long n, const int16_t coefs[16])
{
    long at;
    int h1 = 0, h2 = 0;
    for (at = 0; at < n; at += FRAME) {
        const int count = n - at < FRAME ? (int)(n - at) : FRAME;
        double best = 1e300;
        uint8_t frame[8], nib[FRAME], best_nib[FRAME];
        int p, scale, i, header = 0, best1 = 0, best2 = 0;
        for (p = 0; p < PREDICTORS; ++p) {
            for (scale = 0; scale <= 12; ++scale) {
                int o1, o2;
                const double e = try_frame(s + at, count, coefs[p * 2], coefs[p * 2 + 1],
                    scale, h1, h2, nib, &o1, &o2);
                if (e < best) {
                    best = e; header = (p << 4) | scale; best1 = o1; best2 = o2;
                    memcpy(best_nib, nib, sizeof(nib));
                }
            }
        }
        frame[0] = (uint8_t)header;
        for (i = 0; i < 7; ++i) frame[i + 1] = (uint8_t)((best_nib[i * 2] << 4) | best_nib[i * 2 + 1]);
        if (fwrite(frame, 1, 8, out) != 8) return 0;
        h1 = best1;
        h2 = best2;
    }
    return 1;
}

int main(int argc, char **argv)
{
    FILE *in, *out;
    long bytes, samples, i;
    uint32_t channels, rate, header[3], c;
    int16_t *pcm, *mono[2] = {NULL, NULL}, coefs[2][16];
    if (argc != 5) { fprintf(stderr, "usage: %s in.raw out.nta channels rate\n", argv[0]); return 2; }
    channels = (uint32_t)atoi(argv[3]);
    rate = (uint32_t)atoi(argv[4]);
    if (channels < 1 || channels > 2 || !rate) return 2;
    in = fopen(argv[1], "rb");
    if (!in) return 1;
    fseek(in, 0, SEEK_END);
    bytes = ftell(in);
    fseek(in, 0, SEEK_SET);
    samples = bytes / (long)(2 * channels);
    if (samples <= 0) return 1;
    pcm = (int16_t *)malloc((size_t)bytes);
    if (!pcm || fread(pcm, 1, (size_t)bytes, in) != (size_t)bytes) return 1;
    fclose(in);
    memset(coefs, 0, sizeof(coefs));
    for (c = 0; c < channels; ++c) {
        mono[c] = (int16_t *)malloc((size_t)samples * 2);
        if (!mono[c]) return 1;
        for (i = 0; i < samples; ++i) mono[c][i] = pcm[i * channels + c];
        build_coefs(mono[c], samples, coefs[c]);
    }
    out = fopen(argv[2], "wb");
    if (!out) return 1;
    header[0] = rate; header[1] = channels; header[2] = (uint32_t)samples;
    fwrite("NTA1", 1, 4, out);
    fwrite(header, 4, 3, out);
    fwrite(coefs, 2, 32, out);
    for (c = 0; c < channels; ++c)
        if (!encode_channel(out, mono[c], samples, coefs[c])) return 1;
    fclose(out);
    free(pcm); free(mono[0]); free(mono[1]);
    return 0;
}
