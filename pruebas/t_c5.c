/* El detector de la C5 (sens.c) solo: señales extremas con los sanitizers y una prueba básica de que detecta. Ver rapidas.sh
 * La señal es OFDM inventada con los tiempos de DJI. Las grabaciones reales se prueban con correr.sh */
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include "sens.h"
#define N 16380
static uint32_t w[N]; static _Alignas(16) char mem[SENS_SCRATCH_BYTES + 16]; static int bien, mal;
static void t(const char *n, bool c) { printf("%s %s\n", c ? "ok   " : "FALLA", n); if (c) bien++; else mal++; }
static double g(void) { return sqrt(-2 * log((rand() + 1.) / (RAND_MAX + 2.))) * cos(6.283185307 * rand() / RAND_MAX); }
static void put(int k, double i, double q)
{
	const int a = (int)lrint(i < -512 ? -512 : i > 511 ? 511 : i), b = (int)lrint(q < -512 ? -512 : q > 511 ? 511 : q);
	w[k] = ((uint32_t)a & 1023) | ((uint32_t)b & 1023) << 10 | (uint32_t)(rand() & 0xfff) << 20; /* los bits altos no se usan */
}
static int run(struct sens_result *r) { for (int i = 0; i < 16; i++) mem[SENS_SCRATCH_BYTES + i] = 85; const int f = sens_find(w, mem, r); for (int i = 0; i < 16; i++) if (mem[SENS_SCRATCH_BYTES + i] != 85) { puts("FALLA escribió fuera de su memoria"); exit(1); } return f; }
/* símbolos con prefijo cíclico: Tu = 20e6/scs muestras, prefijo de 4,69 us (15 kHz) o 2,34 us (30 kHz) */
static void ofdm(double scs, double snr_db, double rms)
{
	static double xi[N + 4000], xq[N + 4000]; const double tu = 20e6 / scs, cp = tu * 72 / 1024; const double amp = pow(10, snr_db / 20);
	double t0 = -(double)(rand() % 1400); const int nc = (int)(9e6 / scs);
	for (; t0 < N; t0 += tu + cp) {
		static double fr[600], ph[600]; for (int c = 0; c < nc; c++) { fr[c] = (c - nc / 2) * scs / 20e6; ph[c] = 1.5707963 * (rand() & 3); }
		for (int k = (int)ceil(t0) < 0 ? 0 : (int)ceil(t0); k < N && k < t0 + tu + cp; k++) { double a = 0, b = 0; for (int c = 0; c < nc; c += 6) { const double p = 6.283185307 * fr[c] * (k - t0 - cp) + ph[c]; a += cos(p); b += sin(p); } const double z = 1 / sqrt((nc + 5) / 6); xi[k] = a * z; xq[k] = b * z; }
	}
	for (int k = 0; k < N; k++) put(k, rms * (amp * xi[k] + g() * .7071), rms * (amp * xq[k] + g() * .7071));
}
int main(void)
{
	struct sens_result r; srand(3);
	for (int k = 0; k < N; k++) put(k, 0, 0);
	t("silencio total", !run(&r));
	for (int m = 0; m < 16; m++) { for (int k = 0; k < N; k++) put(k, (k & (m & 3 ? 1 << (m & 3) : 1)) ? 511 : -512, m & 4 ? 511 : (k & 2) && (m & 8) ? 511 : -512); run(&r); }
	for (int m = 0; m < 200; m++) { const double a = rand() % 1200, d = rand() % 1000 - 500; const int p = 1 + rand() % 3000; for (int k = 0; k < N; k++) put(k, k / p % 2 ? a * g() + d : d, k / p % 2 ? a * g() - d : -512); run(&r); }
	t("señales extremas: ni desbordes ni accesos fuera de lugar", 1);
	int f = 0; for (int m = 0; m < 1000; m++) { const double a = 1 + rand() % 200; for (int k = 0; k < N; k++) put(k, a * g(), a * g()); f += run(&r) != 0; }
	printf("      ruido: %d falsas en 1000\n", f); t("sólo ruido: no avisa", f == 0);
	f = 0; for (int m = 0; m < 200; m++) { for (int k = 0; k < N; k++) put(k, 200 * cos(k * .3), 200 * sin(k * .3)); f += run(&r) != 0; } t("un tono: no avisa", f == 0);
	int a = 0, b = 0; for (int m = 0; m < 30; m++) { ofdm(15e3, 0, 40); a += run(&r) == 1; ofdm(30e3, 0, 40); b += run(&r) == 2; }
	printf("      señal igual al ruido: 15 kHz %d de 30, 30 kHz %d de 30\n", a, b); t("encuentra las dos señales al nivel del ruido", a >= 27 && b >= 27);
	printf("%d bien, %d mal\n", bien, mal); return mal != 0;
}
