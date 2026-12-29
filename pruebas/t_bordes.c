/* Casos borde de la lógica de la S3 (radar_core.c) y de las pantallas. Sólo necesita gcc: ver s3.sh */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "radar_core.h"
#include "radar_draw.h"
static int bien, mal;
static void t(const char *n, bool c) { printf("%s %s\n", c ? "ok   " : "FALLA", n); if (c) bien++; else mal++; }
static struct rc R;
static uint16_t fb[240 * 240 + 2]; /* un guardia en cada punta */
static void line(const char *l, uint32_t now) { rc_line(&R, l, now); rc_tick(&R, now); }
static const char *det(uint32_t id, double snr) { static char b[200]; snprintf(b, sizeof(b), "DET {\"t_us\":1,\"ch_mhz\":2414.5,\"timed\":1,\"status\":0,\"id4\":\"%08x\",\"snr_db\":%.1f}\r", id, snr); return b; }
static const char *empty(uint32_t id, double snr) { static char b[200]; snprintf(b, sizeof(b), "EMPTY {\"t_us\":1,\"trk\":\"%08x\",\"snr_db\":%.1f}\r", id, snr); return b; }
/* cuadro como lo manda la C5: largo, tipo, cuerpo y 2 bytes de CRC, en hexa */
static const char *frame(uint32_t id, bool old)
{
	static char s[200]; uint8_t b[91] = {0x58, 0x10, 'I', 'N', 'F', 'P', (uint8_t)(id >> 24), (uint8_t)(id >> 16), (uint8_t)(id >> 8), (uint8_t)id};
	if (old) { b[2] = 2; b[3] = b[4] = b[5] = b[6] = 0; for (int i = 7; i < 23; i++) b[i] = (uint8_t)('A' + (id + (uint32_t)i) % 20); }
	for (int i = 0; i < 91; i++) sprintf(s + 2 * i, "%02x", b[i]);
	return strcat(s, "\r");
}
static const char *rmc(double la, double lo, char st)
{
	static char s[120]; uint8_t c = 0; la = fabs(la); lo = fabs(lo);
	if (st == 'V') strcpy(s, "$GPRMC,120000.00,V,,,,,,,281226,,,N");
	else sprintf(s, "$GPRMC,120000.00,A,%02d%08.5f,S,%03d%08.5f,W,60.0,0.0,281226,,,A", (int)la, (la - (int)la) * 60, (int)lo, (lo - (int)lo) * 60);
	for (char *p = s + 1; *p; p++) c ^= (uint8_t)*p;
	sprintf(s + strlen(s), "*%02X\r", c); return s;
}
static bool follow(void) { for (int i = 0; i < RC_MAX; i++) if (R.t[i].used && R.t[i].follow) return true; return false; }
static bool draw_ok(uint32_t now) { fb[0] = fb[240 * 240 + 1] = 0xbeef; rd_draw(fb + 1, &R, now); return fb[0] == 0xbeef && fb[240 * 240 + 1] == 0xbeef; }

int main(void)
{
	/* 5 o más drones: el 5.º no puede echar a los otros ni hacer sonar el buzzer sin parar */
	rc_init(&R); int beeps = 0;
	for (int k = 0; k < 600; k++) { line(det(0x100 + (uint32_t)k % 6, 10), 1000 + (uint32_t)k * 107); beeps += R.beeps; R.beeps = 0; }
	t("6 drones a la vez: muestra 4", rc_count(&R) == 4);
	t("6 drones a la vez: 4 pitidos, no uno por mensaje", beeps == 4);
	/* desborde del reloj de 32 bits (49,7 días) */
	rc_init(&R); uint32_t w = 0xffffffffu - 3000;
	line("STAT {\"t_s\":1}\r", w); line(det(1, 10), w); line(det(2, 10), w + 2000); line(det(3, 10), w + 5000); line(det(1, 10), w + 5500);
	t("desborde del reloj: siguen los 3", rc_count(&R) == 3 && rc_radio_ok(&R, w + 6000));
	rc_tick(&R, w + 24000); t("desborde del reloj: vence cada uno a su hora", rc_count(&R) == 2);
	rc_init(&R); for (uint32_t k = 0; k < 3; k++) line("PRES {\"n\":4,\"hit\":2,\"rho\":300}\r", w + 1500 * k + 1);
	t("desborde del reloj: 3 avisos suenan igual", R.pres);
	/* la línea llega 1 ms DESPUÉS de tomar la hora del ciclo */
	rc_init(&R); rc_line(&R, "STAT {\"t_s\":1}\r", 5001); rc_line(&R, det(7, 10), 5001);
	for (uint32_t k = 0; k < 3; k++) rc_line(&R, "PRES {\"n\":4,\"hit\":2,\"rho\":300}\r", 5001 + k);
	rc_tick(&R, 5000);
	t("mensaje 1 ms más nuevo que el ciclo: no se pierde el drone", rc_count(&R) == 1);
	t("mensaje 1 ms más nuevo que el ciclo: no se apaga la alarma", R.pres);
	t("mensaje 1 ms más nuevo que el ciclo: no parpadea «Sin radio»", rc_radio_ok(&R, 5000));
	/* señal */
	rc_init(&R); line(det(5, -4), 1); t("señal bajo el ruido (-4 dB): anillo grande, no uno de 8 dB", R.t[0].snr < 0);
	rc_init(&R); line("DET {\"status\":0,\"id4\":\"00000005\",\"snr_db\":inf}\r", 1); line("DET {\"status\":0,\"id4\":\"00000005\",\"snr_db\":nan}\r", 2); line(det(5, 12), 3);
	t("inf y nan en la señal no la rompen", !R.t[0].used || isfinite(R.t[0].snr)); t("... y se puede dibujar", draw_ok(3));
	/* IDs */
	rc_init(&R); line("DET {\"status\":0,\"id4\":\"5ec7DET {\"status\":0,\"id4\":\"5ec7a190\",\"snr_db\":8.0}\r", 1);
	t("dos líneas pegadas no inventan un ID", rc_count(&R) == 0 || (rc_count(&R) == 1 && R.t[0].id == 0x5ec7a190));
	rc_init(&R); line(empty(0, 5), 1); t("EMPTY con ID 0 no es un drone", rc_count(&R) == 0);
	rc_init(&R); for (uint32_t k = 0; k < 20; k++) { line(frame(3, true), 640 * k + 1); line(det(0x33440000, 15), 640 * k + 2); line(empty(0x33440000, 9), 640 * k + 300); }
	t("modelo viejo con DET y EMPTY: un solo drone", rc_count(&R) == 1);
	rc_init(&R); line(det(9, 15), 1); for (uint32_t k = 1; k < 60; k++) line(empty(9, 9), 640 * k); t("EMPTY mantiene vivo al drone conocido", rc_count(&R) == 1);
	rc_init(&R); line(frame(3, true), 1); line("DET {\"status\":4,\"id4\":\"00000000\",\"snr_db\":1.0}\r", 2); line(det(0xabc, 9), 3); t("un DET fallido no hereda el ID anterior", R.t[1].used && R.t[1].id == 0xabc);
	/* cortar un cuadro y un DET en cada posición posible */
	bool sane = true; char cut[256];
	for (size_t n = 0; n < strlen(frame(0xdeadbeef, false)) - 1; n++) { rc_init(&R); snprintf(cut, n + 1, "%s", frame(0xdeadbeef, false)); line(cut, 1); sane &= rc_count(&R) == 0; }
	t("cuadro cortado en cualquier punto: se descarta", sane); sane = true;
	for (size_t n = 0; n < strlen(det(0xdeadbeef, 9)); n++) { rc_init(&R); snprintf(cut, n + 1, "%s", det(0xdeadbeef, 9)); line(cut, 1); sane &= rc_count(&R) == 0 || R.t[0].id == 0xdeadbeef; }
	t("DET cortado en cualquier punto: nunca un ID equivocado", sane);
	/* «te sigue» */
	rc_init(&R); uint32_t now = 1000; double la = 35.7;
	for (int k = 0; k < 700; k++, now += 1000) { rc_nmea(&R, rmc(0, 0, 'V')); line(frame(5, false), now); } t("GPS sin fix 11 min: no dice que te sigue", !follow());
	for (int k = 0; k < 90; k++, now += 1000, la += 27 / 111000.) { rc_nmea(&R, rmc(la, 58.5, 'A')); line(frame(5, false), now); } t("aparece el fix y van 2,4 km: todavía no", !follow());
	for (int k = 0; k < 30; k++, now += 1000, la += 27 / 111000.) { rc_nmea(&R, rmc(la, 58.5, 'A')); line(frame(5, false), now); } t("pasados los 3 km: te sigue", follow());
	rc_init(&R); now = 1000; la = 35.7; rc_nmea(&R, rmc(la, 58.5, 'A'));
	for (int k = 0; k < 310; k++, now += 1000) line(frame(5, false), now);
	uint8_t ck = 0; char bad[80] = "$GPRMC,120000.00,A,,,,,0.0,0.0,281226,,,A"; for (char *p = bad + 1; *p; p++) ck ^= (uint8_t)*p; sprintf(bad + strlen(bad), "*%02X", ck);
	rc_nmea(&R, bad); line(frame(5, false), now); t("GPS que dice «A» sin coordenadas no salta a 0,0", !follow());
	rc_init(&R); now = 1000; la = 35.7; beeps = 0;
	for (int k = 0; k < 302; k++, now += 1000, la += 27 / 111000.) { rc_nmea(&R, rmc(la, 58.5, 'A')); if (k == 301) R.beeps = 0; line(frame(5, false), now); if (R.beeps == 3) { line(frame(0x77, false), now); beeps = R.beeps; } }
	t("el aviso de «te sigue» no lo pisa un drone nuevo", beeps == 3);
	/* silencio */
	rc_init(&R); rc_button(&R, w); rc_tick(&R, w + 500000); t("silencio a través del desborde", R.muted); rc_tick(&R, w + RC_MUTE_MS); t("... y vence", !R.muted);
	/* basura */
	srand(1); char g[700];
	static const char *const K[] = {"DET {", "EMPTY {", "PRES {", "STAT {", "\"id4\":\"", "\"trk\":\"", "\"snr_db\":", "\"hit\":", "\"status\":0", "\"rho\":", "$GPRMC,", "$GNRMC,", ",A,", "*", "1e39", "-", "99999999999", "INFP", "5810", "}"};
	for (int i = 0; i < 300000; i++) {
		g[0] = 0; for (int k = rand() % 9; k >= 0; k--) { strcat(g, K[(size_t)rand() % (sizeof(K) / sizeof(K[0]))]); size_t n = strlen(g); for (int j = rand() % 12; j > 0; j--) g[n++] = (char)(1 + rand() % 255); g[n] = 0; }
		rc_line(&R, g, (uint32_t)rand()); rc_nmea(&R, g); if (i % 50 == 0) rc_tick(&R, (uint32_t)rand()); if (i % 3000 == 0) draw_ok((uint32_t)rand());
	}
	t("300.000 líneas basura con palabras válidas adentro", rc_count(&R) >= 0 && rc_count(&R) <= RC_MAX);
	bool dr = true; for (float s = -60; s < 90; s += 2.5f) { rc_init(&R); line(det(1, s), 1); R.t[0].snr = s; line(det(2, 3), 2); R.muted = true; dr &= draw_ok(2) && draw_ok(19000); }
	t("dibuja con cualquier señal sin salirse de la pantalla", dr);
	printf("%d bien, %d mal\n", bien, mal); return mal != 0;
}
