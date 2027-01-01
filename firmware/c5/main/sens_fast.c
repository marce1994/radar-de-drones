/* SPDX-License-Identifier: GPL-3.0-or-later
 * sens_find_fast: sens_find behind a 1-bit filter. Only the signs of I and Q, 32 samples per word, no multiplications in
 * the correlation. If the comb of prefixes does not show up, sens_find is not called; if it does, sens_find decides. */
#include <stdint.h>
#include <string.h>
#include "fast.h"
#define N 16380
#define NW 512
/* same numbers as k_num in sens.c, in blocks of 8 samples. per2: half a period. thr: 3.0 sigma of noise */
static const struct { uint16_t lag; uint8_t win, run, per2; uint32_t per_q8; int thr; } K1[2] = {{1333, 11, 8, 89, 45667, 6336}, {667, 5, 16, 45, 22833, 5760}};
#define THR_BURST 16000 /* sens_comb15: a burst that stands out of the noise has a much higher comb */
struct s1 { uint32_t bi[NW + 1], bq[NW + 1]; int32_t p[2048 + 16], s[2048 + 16]; };
_Static_assert(sizeof(struct s1) <= SENS_SCRATCH_BYTES, "scratch");
int sens_exact;

/* signs of the samples, DC removed, as two bit streams */
static void bits(struct s1 *m, const uint32_t *w, int di, int dq)
{
	const uint32_t t = ((uint32_t)-di & 1023) | (((uint32_t)-dq & 1023) << 10), k = 0x80200;
	uint8_t *oi = (uint8_t *)m->bi, *oq = (uint8_t *)m->bq;
	const uint32_t *const z = w + 16376;
	for (; w != z; w += 8) {
		uint32_t a = ((w[0] + t) & k) >> 1; a = (a | ((w[1] + t) & k)) >> 1; a = (a | ((w[2] + t) & k)) >> 1; a = (a | ((w[3] + t) & k)) >> 1;
		a = (a | ((w[4] + t) & k)) >> 1; a = (a | ((w[5] + t) & k)) >> 1; a = (a | ((w[6] + t) & k)) >> 1; a |= (w[7] + t) & k;
		*oi++ = (uint8_t)(a >> 2); *oq++ = (uint8_t)(a >> 12);
	}
	memset(oi, 0, (uint8_t *)(m->bi + NW + 1) - oi); memset(oq, 0, (uint8_t *)(m->bq + NW + 1) - oq);
}

/* highest |sum|^2 of the comb, counting signs */
static int comb(struct s1 *m, int q)
{
	const int lag = K1[q].lag, win = K1[q].win, L = K1[q].run, W = lag >> 5, sh = lag & 31, nb = (16376 - lag) / 8;
	int32_t *o = m->p;
	const uint32_t *I = m->bi, *Q = m->bq;
	const uint32_t m5 = 0x55555555u, m3 = 0x33333333u, mf = 0x0f0f0f0fu;
	uint32_t i2 = I[W], q2 = Q[W];
	for (int j = 0; j < (nb + 3) / 4; j++) {
		const uint32_t i3 = I[W + 1 + j < NW + 1 ? W + 1 + j : NW], q3 = Q[W + 1 + j < NW + 1 ? W + 1 + j : NW];
		const uint32_t u = i2 >> sh | i3 << (32 - sh), v = q2 >> sh | q3 << (32 - sh); i2 = i3; q2 = q3;
		uint32_t a = I[j] ^ u, b = Q[j] ^ v, c = I[j] ^ v, d = ~(Q[j] ^ u);
		a -= a >> 1 & m5; b -= b >> 1 & m5; c -= c >> 1 & m5; d -= d >> 1 & m5;
		a = (a & m3) + (a >> 2 & m3) + (b & m3) + (b >> 2 & m3); c = (c & m3) + (c >> 2 & m3) + (d & m3) + (d >> 2 & m3);
		a = (a & mf) + (a >> 4 & mf); c = (c & mf) + (c >> 4 & mf); /* per byte: 0..16, mean 8 */
		/* each byte to a word: real in 0..15, imaginary in 16..31 (unsigned; the mean is taken out at the end) */
		o[0] = (int32_t)((a & 255) | (c & 255) << 16); o[1] = (int32_t)((a >> 8 & 255) | (c & 0xff00) << 8);
		o[2] = (int32_t)((a >> 16 & 255) | (c & 0xff0000)); o[3] = (int32_t)(a >> 24 | (c >> 24) << 16);
		o += 4;
	}
	int32_t s = 0; const int32_t *p = m->p; int32_t *const S = m->s;
	for (int j = 0; j < win; j++) s += p[j];
	const int ne = nb - win;
	for (int b = 0; b < ne; b++) { S[b] = s; s += p[b + win] - p[b]; }
	const int32_t *c[24]; int ns = 0;
	for (; ns < 24; ns++) { const int off = (int)((ns * K1[q].per_q8 + 128) >> 8); if (off + 2 * K1[q].per2 > ne) break; c[ns] = S + off; }
	const int32_t mean = 8 * win * L; int32_t best = 0;
	for (int f = 0; f < 2 * K1[q].per2; f += 2) {
		int32_t t = 0;
		for (int k = 0; k < L; k++) t += c[k][f];
		for (int k = 0;; k++) {
			const int32_t re = (t & 0xffff) - mean, im = (int32_t)((uint32_t)t >> 16) - mean, e = re * re + im * im;
			if (e > best) best = e;
			if (k + L >= ns) break;
			t += c[k + L][f] - c[k][f];
		}
	}
	return best;
}

int sens_find_fast(const uint32_t *w, void *scratch, struct sens_result *r, int which)
{
	int32_t di = 0, dq = 0;
	for (int k = 0; k < 16384 - 16; k += 16) { di += (int32_t)(w[k] << 22) >> 22; dq += (int32_t)(w[k] << 12) >> 22; }
	di = (di + 512) >> 10; dq = (dq + 512) >> 10;
	bits(scratch, w, di, dq);
	sens_exact = 0;
	for (int q = 0; q < 2 && !sens_exact; q++) sens_exact = (which >> q & 1) && comb(scratch, q) > K1[q].thr;
	if (sens_exact) return sens_find(w, scratch, r);
	memset(r, 0, sizeof(*r));
	return 0;
}
int sens_comb15(const uint32_t *w, void *scratch, int di, int dq)
{
	bits(scratch, w, di, dq);
	return comb(scratch, 0) > THR_BURST;
}
