/* Casos borde de la lógica de la S3 (radar_core.c) y de las pantallas. Sólo necesita gcc: ver rapidas.sh */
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
/* cuadro como lo manda la C5: largo, tipo, cuerpo y 2 bytes de CRC (el bajo primero), en hexa */
static const char *frame(uint32_t id, bool old)
{
	static char s[200]; uint8_t b[91] = {0x58, 0x10, 'I', 'N', 'F', 'P', (uint8_t)(id >> 24), (uint8_t)(id >> 16), (uint8_t)(id >> 8), (uint8_t)id};
	if (old) { b[2] = 2; b[3] = b[4] = b[5] = b[6] = 0; for (int i = 7; i < 23; i++) b[i] = (uint8_t)('A' + (id + (uint32_t)i) % 20); }
	uint16_t c = 0x3692; for (int i = 0; i < 89; i++) { c ^= b[i]; for (int k = 0; k < 8; k++) c = (uint16_t)(c & 1 ? c >> 1 ^ 0x8408 : c >> 1); }
	b[89] = (uint8_t)c; b[90] = (uint8_t)(c >> 8);
	for (int i = 0; i < 91; i++) sprintf(s + 2 * i, "%02x", b[i]);
	return strcat(s, "\r");
}
/* cómo llama la C5 a ese modelo viejo en su DET: los bytes 6 a 9 del cuadro, igual que en los nuevos */
static uint32_t corto(uint32_t id) { uint32_t v = 0; for (uint32_t i = 7; i < 10; i++) v = v << 8 | ('A' + (id + i) % 20); return v; }
static const char *rmc(double la, double lo, char st)
{
	static char s[120]; uint8_t c = 0; la = fabs(la); lo = fabs(lo);
	if (st == 'V') strcpy(s, "$GPRMC,120000.00,V,,,,,,,281226,,,N");
	else sprintf(s, "$GPRMC,120000.00,A,%02d%08.5f,S,%03d%08.5f,W,60.0,0.0,281226,,,A", (int)la, (la - (int)la) * 60, (int)lo, (lo - (int)lo) * 60);
	for (char *p = s + 1; *p; p++) c ^= (uint8_t)*p;
	sprintf(s + strlen(s), "*%02X\r", c); return s;
}
static bool follow(void) { for (int i = 0; i < RC_MEM; i++) if (R.t[i].used && R.t[i].follow) return true; return false; }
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
	rc_init(&R); for (uint32_t k = 0; k < 20; k++) { line(frame(3, true), 640 * k + 1); line(det(corto(3), 15), 640 * k + 2); line(empty(corto(3), 9), 640 * k + 300); }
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
	/* el drone se pierde un rato (un edificio, un camión) y vuelve: es el mismo */
	for (int hueco = 10; hueco <= 300; hueco += 145) { /* cada 3 min se corta 10, 155 y 300 s */
		rc_init(&R); beeps = 0; int cuando = 0; la = 35.7;
		for (int s = 0; s < 1500; s++, la += 27 / 111000.) {
			now = 1000 + 1000 * (uint32_t)s; rc_nmea(&R, rmc(la, 58.5, 'A'));
			if (s % (180 + hueco) < 180) line(frame(5, false), now); else rc_tick(&R, now);
			beeps += R.beeps; R.beeps = 0; if (!cuando && follow()) cuando = s;
		}
		char n[90]; snprintf(n, sizeof(n), "se pierde %d s cada 3 min: «te sigue» igual (a los %d s)", hueco, cuando); t(n, cuando >= 300 && cuando < 660);
		if (hueco == 10) t("... y no vuelve a sonar por cada corte corto", beeps == 4);
	}
	rc_init(&R); beeps = 0; for (int k = 0; k < 20; k++) { now = 1000 + 25000 * (uint32_t)k; line(frame(5, false), now); rc_tick(&R, now + 24000); beeps += R.beeps; R.beeps = 0; }
	t("un drone que se lee cada 25 s: un solo pitido", beeps == 1);
	rc_init(&R); line(frame(5, false), 1000); line("STAT {\"t_s\":1}\r", 199000); rc_tick(&R, 200000); t("fuera de la pantalla a los 20 s", rc_count(&R) == 0); R.beeps = 0; line(frame(5, false), 200001); t("vuelve después de 3 min: avisa otra vez", R.beeps == 1);
	rc_init(&R); line(frame(5, false), 1000); rc_tick(&R, 1000 + RC_FORGET_MS + 1); t("a los 10 min se olvida", R.t[0].id == 0);
	rc_init(&R); for (uint32_t k = 0; k < 40; k++) { now = 1000 + 30000 * k; line(frame(100 + k, false), now); rc_tick(&R, now + 25000); } line(frame(999, false), now + 25001);
	t("40 drones seguidos: siempre hay lugar para el nuevo", rc_count(&R) == 1);
	/* tramas dañadas */
	rc_init(&R); snprintf(cut, 100, "%s", frame(3, true)); line(cut, 1); line(det(corto(3), 15), 2); line(frame(3, true), 640); line(det(corto(3), 15), 641);
	t("modelo viejo con el primer cuadro cortado: un solo drone", rc_count(&R) == 1);
	sane = true; for (size_t n = 0; n < 182; n++) { rc_init(&R); strcpy(cut, frame(0xdeadbeef, false)); cut[n] = cut[n] == '3' ? '4' : '3'; if (cut[n] != frame(0xdeadbeef, false)[n]) line(cut, 1); sane &= rc_count(&R) == 0; }
	t("cuadro con una cifra cambiada en cualquier lugar: se descarta", sane);
	rc_init(&R); strcpy(cut, frame(5, false)); cut[30] = cut[30] == '3' ? '4' : '3'; line(cut, 1); line(det(5, 9), 2); t("... y el drone se ve igual por su DET", rc_count(&R) == 1 && R.t[0].id == 5);
	/* dos drones y se pierde un DET en el cable */
	rc_init(&R); line(frame(7, false), 1); line(det(7, 9), 2); line(frame(8, false), 100); line(empty(7, 9), 200); line(det(7, 9), 201);
	t("se pierde el DET de uno y sigue el EMPTY del otro: quedan los dos", rc_count(&R) == 2 && R.t[0].id == 7 && R.t[1].id == 8);
	rc_init(&R); line(frame(7, false), 1); line(det(7, 9), 2); line(frame(8, false), 100); line(det(7, 9), 200);
	t("se pierden un DET y el cuadro siguiente: quedan los dos", rc_count(&R) == 2 && R.t[0].id == 7 && R.t[1].id == 8);
	rc_init(&R); line(det(7, 9), 1); line(frame(3, true), 100); line(det(7, 9), 200);
	t("... y también si uno es un modelo viejo", rc_count(&R) == 2 && R.t[0].id == 7 && R.t[0].alias == 7 && R.t[1].alias == 0);
	/* drone sin ID: la C5 le inventa uno (ffff0001...) y vuelve a empezar la cuenta cuando se reinicia */
	rc_init(&R); la = 35.7; for (int s = 0; s < 700; s++, la += 27 / 111000.) { now = 1000 + 1000 * (uint32_t)s; rc_nmea(&R, rmc(la, 58.5, 'A')); if (s < 60 || s > 400) { line(empty(0xffff0001, 9), now); line(det(0xffff0001, 9), now); } else rc_tick(&R, now); }
	t("dos drones sin ID con el mismo número inventado: no dice que te sigue", rc_count(&R) == 1 && !follow());
	for (int corte = 0; corte < 2; corte++) { /* la C5 se reinicia a los 290 s: calla hasta que la pantalla le manda CFG, a los 12 s, y enseguida ve otro */
		rc_init(&R); la = 35.7; for (int s = 0; s < 400; s++, la += 27 / 111000.) { now = 1000 + 1000 * (uint32_t)s; rc_nmea(&R, rmc(la, 58.5, 'A')); if (!corte && s % 50 == 0) line("CFG {\"fw\":\"x\",\"rx\":1}\r", now); if (!corte || s < 290 || s >= 303) { line(empty(0xffff0001, 9), now); line(det(0xffff0001, 9), now); } else rc_tick(&R, now); }
		t(corte ? "... ni aunque la C5 se reinicie y vuelva enseguida" : "uno solo sin ID, seguido casi 7 min: te sigue", rc_count(&R) == 1 && follow() == !corte);
	}
	/* la radio se muere */
	rc_init(&R); rc_tick(&R, 60000); t("la radio nunca habló: no suena", !R.beeps);
	line("STAT {\"t_s\":1}\r", 1000); rc_tick(&R, 20000); t("20 s callada: todavía no", !R.beeps);
	rc_tick(&R, 27000); beeps = R.beeps; R.beeps = 0; for (uint32_t k = 27000; k < 90000; k += 100) rc_tick(&R, k); t("más de 25 s callada: 2 pitidos, una sola vez", beeps == 2 && !R.beeps);
	line("STAT {\"t_s\":1}\r", 90000); rc_tick(&R, 120000); t("volvió y se calló otra vez: avisa de nuevo", R.beeps == 2);
	rc_init(&R); line("STAT {\"t_s\":1}\r", 1000); for (uint32_t k = 1; k < 30; k++) rc_tick(&R, 1000 + k * 86400000); t("la radio muerta sigue muerta a los 29 días", !rc_radio_ok(&R, 1000 + 29u * 86400000));
	rc_init(&R); line("PRES {\"hit\":2,\"rho\":300}\r", 1000); line("PRES {\"hit\":2,\"rho\":300}\r", 2000); for (uint32_t k = 1; k < 30; k++) rc_tick(&R, k * 86400000);
	line("PRES {\"hit\":2,\"rho\":300}\r", 29u * 86400000 + 1); t("dos avisos de hace 29 días no cuentan para la alarma de hoy", !R.pres);
	rc_init(&R); line("PRES {\"hit\":1,\"rho\":1e30}\r", 1); t("puntaje disparatado: no se usa", R.pres_rho == 0);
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
