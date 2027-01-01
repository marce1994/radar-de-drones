/* SPDX-License-Identifier: GPL-3.0-or-later
 * Raw signal capture for the ESP32-C5: sends 0.8 ms of IQ over USB as text. A bench tool, only with "idf.py -D CAPTURA=1".
 * 16380 samples at 20 MS/s, 20 bits each (I in bits 0..9, Q in bits 10..19), little-endian bit order, in base64 lines:
 *   IQB {...}                  start: number, channel, reason, gain, what the detector saw
 *   IQD <line> <base64> <crc>  24 samples, 60 bytes
 *   IQE <number> <crc>         end: CRC of all the samples, taken before sending the first line
 * Whoever includes it defines CAP_PRINTF and CAP_PAUSA (gives time to the other tasks). */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "sens.h"
#define CAP_N 16380
#define CAP_SPL 24                    /* samples per line */
#define CAP_BPL (CAP_SPL * 20 / 8)
#define CAP_LINES ((CAP_N + CAP_SPL - 1) / CAP_SPL)
#define CAP_MIN_US 1000000LL          /* between any two captures: the DroneID search needs its time */
#define CAP_HIT_US 2000000LL          /* between two captures with a signal on the same channel */
#define CAP_BG_US 20000000LL          /* between two captures without a signal on the same channel */

static uint16_t cap_crc(uint16_t c, const uint8_t *p, int n) { /* CRC-16/CCITT-FALSE */
	while (n--) {
		c ^= (uint16_t)(*p++ << 8);
		for (int i = 0; i < 8; i++) c = (uint16_t)(c & 0x8000 ? (c << 1) ^ 0x1021 : c << 1);
	}
	return c;
}

/* Line l of the capture as bytes. The last one is completed with zeros. */
static void cap_pack(const uint32_t *w, int l, uint8_t out[CAP_BPL]) {
	for (int k = 0; k < CAP_SPL; k += 2) {
		const int i = l * CAP_SPL + k;
		const uint64_t v = (uint64_t)(i < CAP_N ? w[i] & 0xfffff : 0) | (uint64_t)(i + 1 < CAP_N ? w[i + 1] & 0xfffff : 0) << 20;
		for (int b = 0; b < 5; b++) *out++ = (uint8_t)(v >> (8 * b));
	}
}

/* Is it time to send what was just captured on channel ch (0..7)? */
static bool cap_toca(int ch, bool hit, int64_t now) {
	static int64_t last, t_hit[8], t_bg[8];
	int64_t *const t = hit ? &t_hit[ch & 7] : &t_bg[ch & 7];
	if ((last && now - last < CAP_MIN_US) || (*t && now - *t < (hit ? CAP_HIT_US : CAP_BG_US))) return false;
	last = *t = now;
	return true;
}

static void cap_enviar(const uint32_t *w, unsigned mhz, int gain, int64_t now, const struct sens_result *s) {
	static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	static unsigned num;
	uint8_t p[CAP_BPL];
	char t[CAP_BPL / 3 * 4 + 1];
	uint16_t all = 0xffff;
	for (int l = 0; l < CAP_LINES; l++) {
		cap_pack(w, l, p);
		all = cap_crc(all, p, CAP_BPL);
	}
	CAP_PRINTF("\r\nIQB {\"num\":%u,\"ch_mhz\":%u.5,\"found\":%d,\"gain\":%d,\"ms\":%lu}\r\n", ++num, mhz, s->found, gain,
	           (unsigned long)(now / 1000));
	CAP_PRINTF("IQS {\"rho15\":%d,\"ref15\":%d,\"rho30\":%d,\"ref30\":%d,\"nb\":%d}\r\n", s->rho[0], s->ref[0], s->rho[1], s->ref[1], s->nb);
	for (int l = 0; l < CAP_LINES; l++) {
		cap_pack(w, l, p);
		char *o = t;
		for (int k = 0; k < CAP_BPL; k += 3) {
			const uint32_t v = (uint32_t)p[k] << 16 | (uint32_t)p[k + 1] << 8 | p[k + 2];
			*o++ = b64[v >> 18];
			*o++ = b64[v >> 12 & 63];
			*o++ = b64[v >> 6 & 63];
			*o++ = b64[v & 63];
		}
		*o = 0;
		CAP_PRINTF("IQD %03d %s %04x\r\n", l, t, (unsigned)cap_crc((uint16_t)l, p, CAP_BPL));
		if (l % 32 == 31) CAP_PAUSA();
	}
	CAP_PRINTF("IQE %u %04x\r\n", num, (unsigned)all);
}
