/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * c5d_find_fast: c5d_find behind a filter. Energy with 1 of every 4 samples; if no run is long enough to be a burst, or
 * it has no cyclic-prefix comb, c5d_find is not called. Compiled together with c5_detect.c, untouched: it shares its
 * noise floor and DC.
 */
#include "c5_detect.c"
#include "fast.h"

/* Does this run of energy have the 15 kHz comb? A Wi-Fi packet does not. The DC comes from the quiet blocks only: with a
 * strong signal the mean of the whole capture moves more than the noise, the signs get stuck and correlate by themselves. */
static int comb(const uint32_t *w, void *scratch, int nb, uint32_t thr)
{
	int32_t si = 0, sq = 0, n = 0;
	for (int pass = 0; pass < 2 && n < 1024; pass++) { /* hardly any quiet part: average of everything */
		si = sq = n = 0;
		for (int b = 0; b < nb; b++) if (pass || g_e[b] <= thr) {
			const uint32_t *p = w + b * C5D_BLK;
			for (int k = 0; k < C5D_BLK; k += 4, n++) { si += wi(p[k]); sq += wq(p[k]); }
		}
	}
	return sens_comb15(w, scratch, si / n, sq / n);
}

void c5d_swap(struct c5d_state *s)
{
	const struct c5d_state t = {g_dci, g_dcq, g_noise};
	g_dci = s->dci; g_dcq = s->dcq; g_noise = s->noise; *s = t;
}
int c5d_exact;
int c5d_find_fast(const uint32_t *w, uint32_t n, const struct c5d_config *cfg, struct c5d_result *r, void *scratch)
{
	const int nb = (int)(n / C5D_BLK) > MAXB ? MAXB : (int)(n / C5D_BLK);
	int32_t si = 0, sq = 0; uint32_t emin = 0xffffffffu;
	const int32_t di = g_dci, dq = g_dcq;
	for (int b = 0; b < nb; b++) {
		const uint32_t *p = w + b * C5D_BLK, *const z = p + C5D_BLK;
		uint32_t e = 0;
		do {
#define ONE(k) { const uint32_t u = p[k]; const int32_t a = wi(u) - di, c = wq(u) - dq; si += a; sq += c; e += (uint32_t)(a * a + c * c); }
			ONE(0) ONE(5) ONE(10) ONE(15)
			p += 16;
		} while (p != z);
		g_e[b] = e;
		if (e < emin) emin = e;
	}
	/* noise floor: the minimum of 255 blocks is ~0.40 of their mean with 16 samples per block, ~0.68 with c5d_find's 64 */
	const uint32_t est = emin * 8, noise = est > g_noise ? est : g_noise; /* 4 (samples) x 2.0 */
	const uint32_t thr = (uint32_t)(((uint64_t)noise * (uint32_t)(cfg->thr_factor * 256.0f) * 11) >> 14); /* 0.69 x thr / 4 */
	int run = 0, gap = 0, best = 0;
	for (int b = 0; b < nb; b++) {
		if (g_e[b] > thr) { run += gap + 1; gap = 0; if (run > best) best = run; }
		else if (run && ++gap > 2) run = gap = 0;
	}
	g_dci = di + si / (nb * 16); g_dcq = dq + sq / (nb * 16);
	c5d_exact = !g_noise || (best >= cfg->min_blocks - 6 && comb(w, scratch, nb, thr));
	if (c5d_exact) return c5d_find(w, n, cfg, r);
	memset(r, 0, sizeof(*r));
	r->start20 = r->end20 = -1;
	r->est = est;
	if (est < g_noise) g_noise -= (g_noise - est) / 8;
	else g_noise += (est - g_noise) / 64 + 1;
	r->noise = noise;
	return 0;
}
