/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "radar_draw.h"
#include <math.h>
#include <string.h>
#define W 240
static uint16_t *g;
static uint16_t rgb(int r, int gg, int b) { return (uint16_t)((r & 0xf8) << 8 | (gg & 0xfc) << 3 | b >> 3); }
static void mix(int x, int y, uint16_t c, float a)
{
	if (x < 0 || y < 0 || x >= W || y >= W || a <= 0) return;
	if (a > 1) a = 1;
	const uint16_t o = g[y * W + x]; const int k = (int)(a * 32);
	const int r = (o >> 11) + ((((c >> 11) - (o >> 11)) * k) >> 5), gr = (o >> 5 & 63) + ((((c >> 5 & 63) - (o >> 5 & 63)) * k) >> 5), b = (o & 31) + ((((c & 31) - (o & 31)) * k) >> 5);
	g[y * W + x] = (uint16_t)(r << 11 | gr << 5 | b);
}
static void ring(float R, float th, uint16_t c, float alpha, int dashes)
{
	const float cx = 119.5f, lim = R + th;
	for (int y = (int)(cx - lim) - 1; y <= (int)(cx + lim) + 1; y++) for (int x = (int)(cx - lim) - 1; x <= (int)(cx + lim) + 1; x++) {
		const float dx = x - cx, dy = y - cx, d2 = dx * dx + dy * dy;
		if (d2 > (lim + 1) * (lim + 1) || (R > th + 1 && d2 < (R - th - 1) * (R - th - 1))) continue;
		if (dashes && ((int)floorf((atan2f(dy, dx) + 3.14159f) * dashes / 3.14159f) & 1)) continue;
		const float d = fabsf(sqrtf(d2) - R);
		mix(x, y, c, alpha * (th / 2 + .5f - d));
	}
}
/* 5 x 7 font, only the characters used; each byte is a column, bit 0 at the top */
static const struct { char c; uint8_t b[5]; } F[] = {
	{'0', {62, 81, 73, 69, 62}}, {'1', {0, 66, 127, 64, 0}}, {'2', {66, 97, 81, 73, 70}}, {'3', {33, 65, 69, 75, 49}}, {'4', {24, 20, 18, 127, 16}},
	{'D', {127, 65, 65, 34, 28}}, {'E', {127, 73, 73, 73, 65}}, {'S', {70, 73, 73, 73, 49}}, {'J', {32, 64, 65, 63, 1}}, {'I', {0, 65, 127, 65, 0}}, {'T', {1, 1, 127, 1, 1}},
	{'a', {32, 84, 84, 84, 120}}, {'c', {56, 68, 68, 68, 32}}, {'d', {56, 68, 68, 72, 127}}, {'e', {56, 84, 84, 84, 24}}, {'h', {127, 8, 4, 4, 120}}, {'g', {12, 82, 82, 82, 62}},
	{'i', {0, 68, 125, 64, 0}}, {'l', {0, 65, 127, 64, 0}}, {'n', {124, 8, 4, 4, 120}}, {'o', {56, 68, 68, 68, 56}}, {'r', {124, 8, 4, 4, 8}}, {'s', {72, 84, 84, 84, 32}},
	{'t', {4, 63, 68, 64, 32}}, {'u', {60, 64, 64, 32, 124}}, {'~', {120, 10, 9, 10, 112}}, {'x', {68, 40, 16, 40, 68}},
	{'M', {127, 2, 12, 2, 127}}, {'O', {62, 65, 65, 65, 62}}};
static void text(const char *s, int cy, int k, uint16_t c)
{
	int x = 120 - (int)strlen(s) * 3 * k;
	const int x1 = 240 - x + 5;
	for (int yy = cy - 6; yy < cy + 8 * k + 4; yy++) for (int xx = x - 6; xx < x1; xx++) mix(xx, yy, rgb(6, 40, 22), .8f); /* plate: readable over a ring */
	for (; *s; s++, x += 6 * k) for (unsigned i = 0; i < sizeof(F) / sizeof(F[0]); i++) if (F[i].c == *s)
		for (int a = 0; a < 5 * k; a++) for (int b = 0; b < 8 * k; b++) if (F[i].b[a / k] >> (b / k) & 1) mix(x + a, cy + b, c, 1);
}
void rd_draw(uint16_t *fb, const struct rc *r, uint32_t now)
{
	g = fb;
	const bool ok = rc_radio_ok(r, now); const int n = rc_count(r);
	const uint16_t bg = ok ? rgb(12, 92, 48) : rgb(48, 52, 50), ln = ok ? rgb(66, 164, 100) : rgb(92, 98, 95), white = rgb(255, 255, 255);
	for (int i = 0; i < W * W; i++) fb[i] = bg;
	for (int i = 0; i < W; i++) for (int j = 12; j < W; j += 27) { fb[j * W + i] = ln; fb[i * W + j] = ln; }
	if (ok && !n && r->pres) { /* DJI signal without an id: no ring position, just a pulsing dashed edge */
		ring(104, 8, rgb(255, 176, 32), .55f + .45f * sinf(now * .006f), 12);
	}
	for (int i = 0; ok && i < RC_MEM; i++) {
		const struct rc_track *t = &r->t[i];
		if (!t->used) continue;
		float q = t->snr < 0 ? 0 : t->snr > 28 ? 1 : t->snr / 28;
		const float age = (int32_t)(now - t->last_ms) / 1000.0f, fade = age < 4 ? 1 : 1 - (age - 4) / 20;
		ring(98 - 74 * q, 7, t->follow ? rgb(255, 64, 48) : rgb(255, 176, 32), fade * (.8f + .2f * sinf(now * .005f + i)), 0);
	}
	for (int y = 0; y < 17; y++) for (int x = -y / 2 - 1; x <= y / 2 + 1; x++) mix(120 + x, 110 + y, rgb(255, 72, 52), 1); /* you */
	char s[12] = "0 drones"; s[0] = (char)('0' + n); if (n == 1) s[7] = 0;
	bool f = false; for (int i = 0; i < RC_MEM; i++) f |= r->t[i].used && r->t[i].follow;
	text(!ok ? "Sin radio" : f ? "Te sigue" : n ? s : r->pres ? "Se~al DJI" : "Escuchando", 176, 2, white);
	if (r->muted) text("x", 40, 3, white);
	if (r->demo) text("DEMO", 204, 2, rgb(255, 176, 32));
	for (int y = 0; y < W; y++) for (int x = 0; x < W; x++) { const int a = x * 2 - 239, b = y * 2 - 239; if (a * a + b * b > 239 * 239) fb[y * W + x] = 0; }
}
