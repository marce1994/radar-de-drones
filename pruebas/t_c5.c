/* Los detectores de la C5 solos: señales extremas con los sanitizers, que detecten, y que el rápido conteste lo mismo que el exacto.
 * Con -DCON_RAFAGAS prueba en cambio el detector de ráfagas, que necesita el original (firmware/c5/preparar.sh). Ver rapidas.sh
 * La señal es OFDM inventada con los tiempos de DJI. Las grabaciones reales se prueban con correr.sh */
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef CON_RAFAGAS
#include "c5_detect.h"
#endif
#include "fast.h"
#define N 16380
static uint32_t w[N]; static _Alignas(16) char mem[SENS_SCRATCH_BYTES + 16]; static int bien, mal;
static void t(const char *n, bool c) { printf("%s %s\n", c ? "ok   " : "FALLA", n); if (c) bien++; else mal++; }
static double g(void) { return sqrt(-2 * log((rand() + 1.) / (RAND_MAX + 2.))) * cos(6.283185307 * rand() / RAND_MAX); }
static void put(int k, double i, double q)
{
	const int a = (int)lrint(i < -512 ? -512 : i > 511 ? 511 : i), b = (int)lrint(q < -512 ? -512 : q > 511 ? 511 : q);
	w[k] = ((uint32_t)a & 1023) | ((uint32_t)b & 1023) << 10 | (uint32_t)(rand() & 0xfff) << 20; /* los bits altos no se usan */
}
static void marca(void) { for (int i = 0; i < 16; i++) mem[SENS_SCRATCH_BYTES + i] = 85; }
static void mira(void) { for (int i = 0; i < 16; i++) if (mem[SENS_SCRATCH_BYTES + i] != 85) { puts("FALLA escribió fuera de su memoria"); exit(1); } }
static void ruido(double rms) { for (int k = 0; k < N; k++) put(k, rms * g(), rms * g()); }
static void rara(void)
{
	const double a = rand() % 1200, d = rand() % 1000 - 500; const int p = 1 + rand() % 3000;
	for (int k = 0; k < N; k++) put(k, k / p % 2 ? a * g() + d : d, k / p % 2 ? a * g() - d : -512);
}
/* símbolos con prefijo cíclico: Tu = 20e6/scs muestras, prefijo de 4,69 us (15 kHz) o 2,34 us (30 kHz) */
static void ofdm(double scs, double snr_db, double rms, double t0) /* t0: dónde empieza un símbolo */
{
	static float xi[N], xq[N]; const double tu = 20e6 / scs, cp = tu * 72 / 1024, amp = pow(10, snr_db / 20); const int nc = (int)(9e6 / scs);
	memset(xi, 0, sizeof xi); memset(xq, 0, sizeof xq);
	while (t0 > 0) t0 -= tu + cp;
	for (; t0 < N; t0 += tu + cp) {
		const int a = t0 < 0 ? 0 : (int)ceil(t0), b = (int)fmin(N, ceil(t0 + tu + cp));
		for (int c = 0; c < nc; c++) { /* cada portadora con una fase al azar: 4 posibles, como en QPSK */
			const double v = 6.283185307 * (c - nc / 2) * scs / 20e6, f = v * (a - t0 - cp) + 1.5707963 * (rand() & 3); const float dr = cos(v), di = sin(v), z = 1 / sqrt(nc);
			float x = z * cos(f), y = z * sin(f);
			for (int k = a; k < b; k++) { xi[k] += x; xq[k] += y; const float n = x * dr - y * di; y = x * di + y * dr; x = n; }
		}
	}
	for (int k = 0; k < N; k++) put(k, rms * (amp * xi[k] + g() * .7071), rms * (amp * xq[k] + g() * .7071));
}
#ifdef CON_RAFAGAS
static struct c5d_config cfg;
static int exacto, rapido, perdidas; static struct c5d_state otro; /* lo que aprendió el exacto */
static void las_dos(void)
{
	struct c5d_result a, b; marca(); const int f = c5d_find_fast(w, N, &cfg, &b, mem); mira(); c5d_swap(&otro); const int e = c5d_find(w, N, &cfg, &a); c5d_swap(&otro);
	exacto += e != 0; rapido += f != 0; perdidas += e && !f;
}
/* una ráfaga del largo de DroneID (el primer símbolo va en silencio: quedan 8) con ruido alrededor */
static void rafaga(int ini, double snr)
{
	static uint32_t s[N]; ofdm(15e3, snr, 20, ini); memcpy(s, w, sizeof s); ruido(20 * .7071);
	for (int k = ini; k < N && k < ini + 11428; k++) w[k] = s[k];
}
int main(void)
{
	srand(11); c5d_default_config(&cfg);
	for (int m = 0; m < 200; m++) { rara(); las_dos(); }
	for (int k = 0; k < N; k++) put(k, 0, 0);
	las_dos();
	for (int k = 0; k < N; k++) put(k, 511, -512);
	las_dos(); t("señales extremas: ni desbordes ni accesos fuera de lugar", 1);
	c5d_set_noise(0); otro.noise = 0; exacto = rapido = perdidas = 0; int completos = 0;
	for (int m = 0; m < 300; m++) { ruido(30); las_dos(); completos += c5d_exact; }
	printf("      ruido: %d falsas en 300, %d con el exacto; %d análisis completos\n", rapido, exacto, completos); t("sólo ruido: no avisa y casi nunca hace el análisis completo", rapido <= exacto && completos < 15);
	for (int j = 0; j < 3; j++) {
		const double snr = (double[]){25, 15, 8}[j]; exacto = rapido = perdidas = 0;
		for (int m = 0; m < 100; m++) { rafaga(200 + rand() % 4000, snr); las_dos(); }
		printf("      ráfaga de %g dB: exacto %d, rápido %d de 100\n", snr, exacto, rapido); t("el rápido ve lo mismo que el original", exacto >= 80 && perdidas <= 2);
	}
	printf("%d bien, %d mal\n", bien, mal); return mal != 0;
}
#else
/* el rápido y el exacto sobre la misma señal; devuelve lo que dijo el rápido y deja en *e lo del exacto */
static int run(int *e)
{
	struct sens_result a, b; marca(); const int f = sens_find_fast(w, mem, &b, SENS_15 | SENS_30); mira(); *e = sens_find(w, mem, &a); mira();
	return f;
}
int main(void)
{
	int e; srand(3);
	for (int k = 0; k < N; k++) put(k, 0, 0);
	t("silencio total", !run(&e) && !e);
	for (int m = 0; m < 16; m++) { for (int k = 0; k < N; k++) put(k, (k & (m & 3 ? 1 << (m & 3) : 1)) ? 511 : -512, m & 4 ? 511 : (k & 2) && (m & 8) ? 511 : -512); run(&e); }
	for (int m = 0; m < 200; m++) { rara(); run(&e); }
	t("señales extremas: ni desbordes ni accesos fuera de lugar", 1);
	int f = 0, fe = 0, completos = 0; for (int m = 0; m < 1000; m++) { ruido(1 + rand() % 200); f += run(&e) != 0; fe += e != 0; completos += sens_exact; }
	printf("      ruido: %d falsas en 1000 (exacto %d), %d análisis completos\n", f, fe, completos); t("sólo ruido: no avisa", f == 0 && fe == 0);
	f = fe = 0; for (int m = 0; m < 200; m++) { for (int k = 0; k < N; k++) put(k, 200 * cos(k * .3), 200 * sin(k * .3)); f += run(&e) != 0; fe += e != 0; } t("un tono: no avisa", f == 0 && fe == 0);
	for (int j = 0; j < 2; j++) for (int z = 1; z <= 2; z++) {
		const double snr = (double[]){0, -3}[j]; int a = 0, b = 0, menos = 0, distintas = 0;
		for (int m = 0; m < 100; m++) { ofdm(z * 15e3, snr, 40, -(rand() % 1400)); const int x = run(&e); a += e == z; b += x == z; menos += e && !x; distintas += x && x != e; }
		printf("      señal de %d kHz a %g dB del ruido: exacto %d, rápido %d de 100\n", z * 15, snr, a, b);
		t("el rápido ve lo mismo que el exacto", a >= 80 && menos <= 3 && distintas == 0);
	}
	printf("%d bien, %d mal\n", bien, mal); return mal != 0;
}
#endif
