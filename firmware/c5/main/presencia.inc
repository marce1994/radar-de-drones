/* SPDX-License-Identifier: GPL-3.0-or-later */
/*
 * What the radar adds to ESP32-DroneID, included by droneid_app.inc right before did_process():
 *   did_weak()       search and tracking: a DroneID burst too weak for the energy detector
 *   did_pres_step()  presence mode: any DJI signal, DroneID or video link, on one of the 8 channels
 * Both look for the cyclic-prefix comb below the noise floor (sens.h). "idf.py -D CAPTURA=1" adds the raw captures
 * over USB (captura.h), a bench tool.
 */
#include "fast.h"

#undef DID_FW
#ifdef CAPTURA
#define DID_FW "c5-1.0+radar-1.1+captura"
#define CAP_PRINTF did_always_printf
#define CAP_PAUSA() vTaskDelay(1)
#include "captura.h"
#else
#define DID_FW "c5-1.0+radar-1.1"
#endif

#define DID_WEAK_GAP_US 500000LL     /* search: at most one decoding attempt of a weak signal in this time */
/* One presence step per channel every 187.5 ms: 8 channels in 1.5 s, however fast the detector is. The alarm of the
 * screen counts hits in 6 s, so a faster round would mean more false alarms next to a router. */
#define DID_PRES_EVERY_US 187500LL
#define DID_PRES_GUARD_US 170000LL   /* no presence step if the next predicted slot is closer than this */
#define DID_PRES_CAPS 4              /* captures per channel */
_Static_assert(DDEC_MEM_BYTES >= SENS_SCRATCH_BYTES, "the presence detector borrows the decoder's memory");
static int did_next_ch(int ch);
static int64_t did_weak_t, did_pres_t; /* last weak decoding attempt; start of the last presence step */
static int did_pres_ch;
static bool did_every; /* search: look for weak bursts in every capture, or only in 1 of 4 (faster). Alternates each round */

/* The energy detector saw no burst: look for one below its threshold. Fills r like c5d_find does. */
static bool did_weak(int64_t ts, const struct did_track *sel, struct c5d_result *r) {
	static unsigned turn;
	const int64_t now = esp_timer_get_time();
	if (!sel && (now - did_weak_t < DID_WEAK_GAP_US || (!did_every && (++turn & 3)))) return false;
	struct sens_result s;
	if (sens_find_fast(IQ_BUFFER, did.mem, &s, SENS_15) != 1) return false;
	const int32_t hint = s.sym1 - C5D_SYM0;
	if (sel) {
		const int64_t dt = did_t_ns(ts, hint) - sel->t_exp;
		/* the best run may start one or two symbols late */
		if (dt > 300000 || dt < -300000) return false;
	}
	did_weak_t = now;
	r->found = r->full = 1;
	r->hint20 = hint;
	r->start20 = s.sym1;
	r->end20 = -1;
	r->rho = s.rho[0];
	r->rho_ref = s.ref[0];
	return true;
}

/* Is it time for a presence step? sel: next predicted track, or NULL. */
static bool did_pres_due(const struct did_track *sel, int64_t now) {
	return now - did_pres_t >= DID_PRES_EVERY_US && (!sel || sel->t_exp > (now + DID_PRES_GUARD_US) * 1000);
}

/* A quick look at the next channel for any DJI OFDM signal. It cannot tell which drone. Leaves the radio tuned there. */
static void did_pres_step(void) {
	did_pres_t = esp_timer_get_time();
	did_pres_ch = did_next_ch(did_pres_ch);
	did_tune(did_pres_ch);
	int hit = 0, rho = 0, num = 0, n = 0;
	for (int k = 0; k < DID_PRES_CAPS; k++) {
		int64_t ts;
		struct sens_result s;
		if (!did_capture(DID_RATE, 0, &ts)) continue;
		n++;
#ifdef CAPTURA /* the exact detector, so that the numbers sent with each capture are always there */
		const int f = sens_find(IQ_BUFFER, did.mem, &s);
		const int64_t t = esp_timer_get_time();
		if (cap_toca(did_pres_ch, f != 0, t))
			cap_enviar(IQ_BUFFER, k_did_mhz[did_pres_ch], did.gain[did_pres_ch], t, &s);
#else
		const int f = sens_find_fast(IQ_BUFFER, did.mem, &s, SENS_15 | SENS_30);
#endif
		if (!f) continue;
		hit++;
		if (s.rho[f - 1] > rho) {
			rho = s.rho[f - 1];
			num = f == 1 ? 15 : 30;
		}
	}
	if (hit)
		did_always_printf("PRES {\"ch_mhz\":%u.5,\"n\":%d,\"hit\":%d,\"rho\":%d,\"scs_khz\":%d}\r\n", k_did_mhz[did_pres_ch], n, hit, rho, num);
}
