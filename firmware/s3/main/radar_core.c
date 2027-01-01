/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "radar_core.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
void rc_init(struct rc *r) { memset(r, 0, sizeof(*r)); }
static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
/* ms from t to now. A line can be stamped a little after "now": that is 0, not 49 days. Safe when the clock wraps. */
static uint32_t since(uint32_t t, uint32_t now) { const int32_t d = (int32_t)(now - t); return d > 0 ? (uint32_t)d : 0; }
static bool num(const char *l, const char *key, float *v)
{
	const char *p = strstr(l, key);
	if (!p) return false;
	*v = strtof(p + strlen(key), NULL);
	return isfinite(*v);
}
static bool hexkey(const char *l, const char *key, uint32_t *v)
{
	const char *p = strstr(l, key);
	if (!p) return false;
	char *e;
	*v = (uint32_t)strtoul(p + strlen(key), &e, 16);
	return *e == '"' && *v; /* no closing quote: cut or merged line */
}
static float dist_m(double la, double lo, double lb, double lp)
{
	const float k = 0.0174533f, x = (float)(lp - lo) * k * cosf((float)la * k), y = (float)(lb - la) * k;
	return 6371000.0f * sqrtf(x * x + y * y);
}
/* CRC-16 of a DJI frame (X-25 polynomial, its own start value): 0 over the whole frame, CRC included, if it arrived intact */
#define CRC_INIT 0x3692
static uint16_t crc16(uint16_t c, uint8_t b) { c ^= b; for (int i = 0; i < 8; i++) c = (uint16_t)(c & 1 ? c >> 1 ^ 0x8408 : c >> 1); return c; }
static struct rc_track *find(struct rc *r, uint32_t id) { for (int i = 0; i < RC_MEM; i++) if (r->t[i].id == id) return &r->t[i]; return NULL; }
static void beep(struct rc *r, int n) { if (!r->muted && r->beeps < n) r->beeps = n; }
/* snr: NAN if the line does not carry it. alias: how the C5 calls this track in its EMPTY lines, or 0 */
static void seen(struct rc *r, uint32_t id, uint32_t alias, float snr, uint32_t now)
{
	if (!id) return;
	struct rc_track *t = find(r, id);
	if (snr < -20) snr = -20;
	if (snr > 60) snr = 60;
	if (!t || !t->used) {
		if (rc_count(r) >= RC_MAX) return; /* a 5th drone waits for a free place: swapping would beep on every message */
		if (!t) {
			for (int i = 0; i < RC_MEM; i++) { /* a free place, or the one that has been away the longest */
				struct rc_track *const q = &r->t[i];
				if (!q->used && (!t || (t->id && (!q->id || since(q->last_ms, now) > since(t->last_ms, now))))) t = q;
			}
			memset(t, 0, sizeof(*t));
			t->id = id; t->first_ms = now;
			t->gps = r->gps; t->lat0 = r->lat; t->lon0 = r->lon;
			beep(r, 1);
		} else if (since(t->last_ms, now) > RC_AGAIN_MS) beep(r, t->follow ? 3 : 1);
		t->used = true; t->snr = isnan(snr) ? 8 : snr;
	}
	if (alias) t->alias = alias;
	if (!isnan(snr)) t->snr += 0.35f * (snr - t->snr);
	t->last_ms = now;
	if (!t->gps && r->gps) { t->gps = true; t->lat0 = r->lat; t->lon0 = r->lon; }
	if (!t->follow && t->gps && r->gps && since(t->first_ms, now) > RC_FOLLOW_MS && dist_m(t->lat0, t->lon0, r->lat, r->lon) > RC_FOLLOW_M) {
		t->follow = true;
		beep(r, 3);
	}
}
void rc_line(struct rc *r, const char *l, uint32_t now)
{
	float v; uint32_t id;
	size_t n = 0;
	while (hexv(l[n]) >= 0) n++;
	if (n >= 40 && n % 2 == 0 && (l[n] == 0 || l[n] == '\r')) { /* frame: length, type, body, CRC-16 */
		uint8_t b[24] = {0}; uint16_t crc = CRC_INIT;
		for (size_t i = 0; i < n / 2; i++) {
			const uint8_t v = (uint8_t)(hexv(l[2 * i]) << 4 | hexv(l[2 * i + 1]));
			if (i < sizeof(b)) b[i] = v;
			crc = crc16(crc, v);
		}
		if (n != 2 * ((size_t)b[0] + 3) || crc) { r->pending_id = 0; return; } /* cut, merged or damaged: it would invent a drone. Its DET line still counts */
		r->radio_ms = now; r->radio_seen = true; r->radio_lost = false;
		id = r->pending_det = (uint32_t)b[6] << 24 | (uint32_t)b[7] << 16 | (uint32_t)b[8] << 8 | b[9];
		if (memcmp(b + 2, "INFP", 4) && memcmp(b + 2, "CRYP", 4)) { id = 2166136261u; for (int i = 7; i < 23; i++) id = (id ^ b[i]) * 16777619u; } /* older models: hash of the serial */
		r->pending_id = id;
		seen(r, id, 0, NAN, now);
		return;
	}
	if (!strncmp(l, "DET {", 5)) {
		if (hexkey(l, "\"id4\":\"", &id) && num(l, "\"status\":", &v) && v == 0 && num(l, "\"snr_db\":", &v)) {
			/* for an older model the DET id is not the serial hash: use the frame that came just before, or, if it
			 * got lost, the drone that the C5 already called like this */
			uint32_t k = r->pending_det == id ? r->pending_id : 0; /* 0: that frame was from another drone */
			for (int i = 0; i < RC_MEM && !k; i++) if (r->t[i].used && r->t[i].alias == id) k = r->t[i].id;
			struct rc_track *const o = find(r, id);
			if (o && k && k != id) memset(o, 0, sizeof(*o)); /* it was here under the short name: one drone, not two */
			seen(r, k ? k : id, id, v, now);
		}
		r->pending_id = 0;
	} else if (!strncmp(l, "EMPTY {", 7)) {
		r->pending_id = 0; /* the DET line that comes now is for this one */
		if (hexkey(l, "\"trk\":\"", &id)) { /* the C5 still follows a drone it already told us about: never a new one */
			const float s = num(l, "\"snr_db\":", &v) && v >= 0 ? v : NAN;
			for (int i = 0; i < RC_MEM; i++) if (r->t[i].used && (r->t[i].id == id || r->t[i].alias == id)) { seen(r, r->t[i].id, 0, s, now); break; }
		}
	} else if (!strncmp(l, "PRES {", 6)) {
		if (num(l, "\"hit\":", &v) && v >= 1) {
			for (int i = RC_PRES_ON - 1; i > 0; i--) r->pres_ms[i] = r->pres_ms[i - 1];
			r->pres_ms[0] = now ? now : 1;
			if (num(l, "\"rho\":", &v) && v >= 0 && v <= 1000) r->pres_rho = (int)v;
			if (!r->pres && r->pres_ms[RC_PRES_ON - 1] && since(r->pres_ms[RC_PRES_ON - 1], now) < RC_PRES_WIN_MS) {
				r->pres = true;
				if (!rc_count(r)) beep(r, 1);
			}
		}
	} else if (!strncmp(l, "CFG {", 5)) {
		/* the answer to a question we only ask when the C5 was quiet: it may have restarted, and the
		 * numbers it makes up for drones without id (ffffNNNN) start again: the next ffff0001 is another drone */
		for (int i = 0; i < RC_MEM; i++) if (r->t[i].id >> 16 == 0xffff) memset(&r->t[i], 0, sizeof(r->t[i]));
		return;
	} else if (strncmp(l, "STAT {", 6) && strncmp(l, "HOP {", 5) && strncmp(l, "DRONEID {", 9)) return; /* noise on the wire */
	r->radio_ms = now; r->radio_seen = true; r->radio_lost = false;
}
static double nmea_deg(const char *p) { double v = atof(p); if (!(v >= 0 && v < 18100)) v = 0; const int d = (int)(v / 100); return d + (v - 100.0 * d) / 60.0; }
bool rc_nmea(struct rc *r, const char *l)
{
	if (strlen(l) < 20 || l[0] != '$' || strncmp(l + 3, "RMC", 3)) return false;
	uint8_t ck = 0; const char *p = l + 1;
	while (*p && *p != '*') ck ^= (uint8_t)*p++;
	if (*p != '*' || (uint8_t)strtoul(p + 1, NULL, 16) != ck) return false;
	const char *f[7] = {0}; int k = 0;
	for (p = l; *p && k < 7; p++) if (*p == ',') f[k++] = p + 1;
	r->gps = k >= 6 && f[1][0] == 'A' && f[2][0] != ',' && f[4][0] != ',';
	if (!r->gps) return true;
	r->lat = nmea_deg(f[2]) * (f[3][0] == 'S' ? -1 : 1);
	r->lon = nmea_deg(f[4]) * (f[5][0] == 'W' ? -1 : 1);
	return true;
}
void rc_button(struct rc *r, uint32_t now) { r->muted = !r->muted; r->mute_until = now + RC_MUTE_MS; r->beeps = 0; }
void rc_tick(struct rc *r, uint32_t now)
{
	for (int i = 0; i < RC_MEM; i++) if (r->t[i].id) {
		const uint32_t away = since(r->t[i].last_ms, now);
		if (away > RC_LOST_MS) r->t[i].used = false;
		/* ffffNNNN is never the same drone again: the C5 gives a new number to each track, or starts counting after a restart */
		if (away > (r->t[i].id >> 16 == 0xffff ? RC_LOST_MS : RC_FORGET_MS)) r->t[i].id = 0;
	}
	if (r->radio_seen && !r->radio_lost && !rc_radio_ok(r, now)) { r->radio_lost = true; beep(r, 2); } /* a silent radar is not a clear sky */
	if (r->pres_ms[0] && since(r->pres_ms[0], now) > RC_PRES_OFF_MS) { r->pres = false; memset(r->pres_ms, 0, sizeof(r->pres_ms)); }
	if (r->muted && (int32_t)(now - r->mute_until) >= 0) r->muted = false;
}
int rc_count(const struct rc *r) { int n = 0; for (int i = 0; i < RC_MEM; i++) n += r->t[i].used; return n; }
bool rc_radio_ok(const struct rc *r, uint32_t now) { return r->radio_seen && !r->radio_lost && since(r->radio_ms, now) < RC_RADIO_MS; }
bool rc_feed(struct rc_buf *b, char c)
{
	if (c == '\n') {
		const bool ok = b->n && !b->skip;
		b->s[b->n] = 0; b->n = 0; b->skip = false;
		return ok;
	}
	if ((unsigned char)c < ' ') return false; /* CR, and the zeros a board sends while it restarts */
	if (b->n < sizeof(b->s) - 1) b->s[b->n++] = c;
	else b->skip = true;
	return false;
}
bool rc_press(struct rc_key *k, bool low, uint32_t now)
{
	if (low == k->down) { k->t = now; return false; }
	if (since(k->t, now) < (k->down ? 50 : 15)) return false; /* contacts bounce when pressed and when released */
	k->down = low; k->t = now;
	return low;
}
/* Every screen with invented messages, to check display, buzzer and button without a drone. "!" and "?" are not from the C5. */
bool rc_demo(struct rc *r, uint32_t start, uint32_t now)
{
	static const struct { uint16_t ms; const char *l; } k[] = {
		{0, "STAT {"}, {4000, "PRES {\"hit\":2,"}, {4800, "PRES {\"hit\":2,"}, {5600, "PRES {\"hit\":2,"}, {8000, "PRES {\"hit\":2,"},
		{10000, "DET {\"status\":0,\"id4\":\"00000001\",\"snr_db\":20"}, {15000, "DET {\"status\":0,\"id4\":\"00000002\",\"snr_db\":6"},
		{20000, "EMPTY {\"trk\":\"00000001\""}, {20000, "EMPTY {\"trk\":\"00000002\""}, {20000, "!"}, {25000, "?"}, {29000, "."}};
	if (!r->demo) { rc_init(r); r->demo = 1; }
	const size_t n = sizeof(k) / sizeof(k[0]);
	while ((size_t)r->demo <= n && since(start, now) >= k[r->demo - 1].ms) {
		const char *l = k[r->demo++ - 1].l;
		if (*l == '!') { r->t[0].follow = true; beep(r, 3); }
		else if (*l == '?') r->radio_seen = false;
		else if (*l == '.') { rc_init(r); return false; }
		else rc_line(r, l, now);
	}
	return true;
}
