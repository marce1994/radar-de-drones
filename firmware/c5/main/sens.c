/* SPDX-License-Identifier: GPL-3.0-or-later
 * "Presence mode" for the ESP32-C5: finds the cyclic-prefix comb of DJI OFDM signals (DroneID bursts and the
 * OcuSync video link, 15 and 30 kHz spacing) below the noise floor. It cannot identify a drone, only say one is there.
 * Capture format of c5_detect: 16380 words at 20 MS/s, I in bits 0..9, Q in bits 10..19. Inner loop in integers. */
#include "sens.h"
#include <math.h>
#include <string.h>
#define N 16380
#define BLK 8
#define NBMAX (N / BLK)
static const struct num { uint16_t lag, win; uint32_t per_q8; uint8_t run; int rho; } k_num[2] = {
	{1333, 11, 45667, 8, SENS_RHO15},   /* 15 kHz: prefix 93.75 samples, period 1427.08 = 178.39 blocks */
	{667, 5, 22833, 16, SENS_RHO30}};  /* 30 kHz: prefix 46.9 samples, period 713.54 = 89.19 blocks */
/* Scratch: lent by the caller. On the C5 it is the DroneID decoder's region (57 KB), idle while this runs. */
struct scratch { int32_t br[NBMAX], bi[NBMAX], be[NBMAX]; int16_t zr[24][180], zi[24][180]; /* Q11 */ int32_t pk[180]; };
_Static_assert(sizeof(struct scratch) <= SENS_SCRATCH_BYTES, "scratch");

static void one(struct scratch *m_, const uint32_t *w, int di, int dq, const struct num *u, int *rho, int *ref, int32_t *pos)
{
	int32_t *const br = m_->br, *const bi = m_->bi, *const be = m_->be, *const pk = m_->pk;
	int16_t(*const zr)[180] = m_->zr, (*const zi)[180] = m_->zi;
	const int nb = (N - u->lag) / BLK, per = (int)(u->per_q8 >> 8);
	for (int b = 0; b < nb; b++) {
		const uint32_t *p = w + b * BLK, *q = p + u->lag;
		int32_t cr = 0, ci = 0, e = 0;
		for (int k = 0; k < BLK; k++) {
			const int32_t a = ((int32_t)(p[k] << 22) >> 22) - di, c = ((int32_t)(p[k] << 12) >> 22) - dq;
			const int32_t f = ((int32_t)(q[k] << 22) >> 22) - di, g = ((int32_t)(q[k] << 12) >> 22) - dq;
			cr += a * f + c * g; ci += c * f - a * g; e += a * a + c * c + f * f + g * g;
		}
		br[b] = cr; bi[b] = ci; be[b] = e >> 1;
	}
	int ns = 0;
	for (int s = 0; s < 24; s++) {
		const int off = (int)((s * u->per_q8 + 128) >> 8);
		if (off + u->win >= nb) break;
		int32_t sr = 0, si = 0, se = 0; /* 88 samples x 2 x 512^2 fit */
		for (int j = 0; j < u->win; j++) { sr += br[off + j]; si += bi[off + j]; se += be[off + j]; }
		for (int f = 0; f < per; f++) {
			const int b = off + f;
			if (b + u->win < nb) {
				const int h = se < 1 << 17 ? 13 : se < 1 << 22 ? 8 : 3; /* keep precision with weak signals */
				const int32_t d = ((se << h) >> 11) + 1;
				zr[s][f] = (int16_t)(sr * (1 << h) / d); zi[s][f] = (int16_t)(si * (1 << h) / d);
				sr += br[b + u->win] - br[b]; si += bi[b + u->win] - bi[b]; se += be[b + u->win] - be[b];
			} else zr[s][f] = zi[s][f] = 0;
		}
		ns++;
	}
	int32_t best = 0; int bf = 0, bs = 0;
	const int L = u->run, S = ns > L ? ns - L + 1 : 1;
	for (int f = 0; f < per; f++) {
		int32_t a = 0, b = 0, m = 0;
		for (int s = 0; s < L && s < ns; s++) { a += zr[s][f]; b += zi[s][f]; }
		for (int s0 = 0;; s0++) {
			const int32_t v = (a * a >> 1) + (b * b >> 1);
			if (v > m) m = v;
			if (v > best) { best = v; bf = f; bs = s0; }
			if (s0 + 1 >= S) break;
			a += zr[s0 + L][f] - zr[s0][f]; b += zi[s0 + L][f] - zi[s0][f];
		}
		pk[f] = m;
	}
	/* tones and repetitive signals correlate at every phase: compare with the phases away from the peak */
	int64_t o = 0; int n = 0;
	for (int f = 0; f < per; f++) { int d = f > bf ? f - bf : bf - f; if (d > per / 2) d = per - d; if (d > 2 * u->win) { o += pk[f]; n++; } }
	*rho = (int)(1000.0f * sqrtf((float)best * 2) / (2048 * L)); *ref = (int)(1000.0f * sqrtf((float)(o / n) * 2) / (2048 * L));
	*pos = (bf + (int)((bs * u->per_q8) >> 8)) * BLK;
}
/* The same comb a few samples off. A cyclic prefix only matches at its exact lag; what also matches beside it is something else
 * (Wi-Fi, a narrow signal, luck). Idea from rotorscope and esp32-drone-detector. Only runs on what would be a detection. */
static int beside(struct scratch *m, const uint32_t *w, int di, int dq, const struct num *u)
{
	static const int8_t off[4] = {-37, -13, 13, 37};
	int top = 0;
	for (int i = 0; i < 4; i++) {
		struct num v = *u; int rho, ref; int32_t pos;
		v.lag = (uint16_t)(u->lag + off[i]);
		one(m, w, di, dq, &v, &rho, &ref, &pos);
		if (rho > top) top = rho;
	}
	return top;
}
int sens_find(const uint32_t *w, void *scratch, struct sens_result *r)
{
	memset(r, 0, sizeof(*r));
	int32_t si = 0, sq = 0;
	for (int k = 0; k < N; k += 4) { si += (int32_t)(w[k] << 22) >> 22; sq += (int32_t)(w[k] << 12) >> 22; }
	/* narrowband signals (Bluetooth, tones) stay correlated after 0.2 us; a 9-18 MHz OFDM signal or noise does not */
	const int di = si / (N / 4), dq = sq / (N / 4);
	int64_t nr = 0, ni = 0, ne = 0;
	for (int k = 0; k + 4 < N; k += 11) {
		const int32_t a = ((int32_t)(w[k] << 22) >> 22) - di, c = ((int32_t)(w[k] << 12) >> 22) - dq;
		const int32_t f = ((int32_t)(w[k + 4] << 22) >> 22) - di, g = ((int32_t)(w[k + 4] << 12) >> 22) - dq;
		nr += a * f + c * g; ni += c * f - a * g; ne += a * a + c * c;
	}
	r->nb = (int)(1000.0f * sqrtf((float)nr * (float)nr + (float)ni * (float)ni) / ((float)ne + 1.0f));
	if (r->nb > SENS_NB_MAX) return 0;
	for (int i = 0; i < 2; i++) {
		int32_t pos;
		one(scratch, w, di, dq, &k_num[i], &r->rho[i], &r->ref[i], &pos);
		if (r->rho[i] >= k_num[i].rho && 10 * r->rho[i] > SENS_RATIO10 * r->ref[i]) {
			r->side[i] = beside(scratch, w, di, dq, &k_num[i]);
			if (10 * r->side[i] > SENS_SIDE10 * r->rho[i]) continue;
			if (!r->found || r->rho[i] > r->rho[r->found - 1]) { r->found = i + 1; r->sym1 = pos; }
		}
	}
	return r->found;
}
