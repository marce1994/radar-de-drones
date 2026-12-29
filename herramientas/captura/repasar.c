/* SPDX-License-Identifier: GPL-3.0-or-later
 * Pasa el detector de la C5 (sens.c) por capturas guardadas, en la PC. Sirve para probar otros umbrales con señales reales.
 * Se compila y se usa como dice LEEME.md, en esta carpeta.
 * Otros umbrales (los de fábrica son 190 y 215): agregar -DSENS_RHO15=170 -DSENS_RHO30=200 al compilar. */
#include <stdio.h>
#include "sens.h"
#define N 16380
int main(int n, char **v)
{
	static int16_t iq[2 * N]; static uint32_t w[N]; static _Alignas(16) char mem[SENS_SCRATCH_BYTES];
	int si = 0, mal = 0;
	for (int a = 1; a < n; a++) {
		FILE *f = fopen(v[a], "rb");
		if (!f || fread(iq, 4, N, f) != N) { printf("%s: no se pudo leer\n", v[a]); mal++; if (f) fclose(f); continue; }
		fclose(f);
		for (int k = 0; k < N; k++) w[k] = ((uint32_t)iq[2 * k] & 1023) | ((uint32_t)iq[2 * k + 1] & 1023) << 10;
		struct sens_result r; const int h = sens_find(w, mem, &r); si += h != 0;
		printf("%s: %s  15 kHz %d (resto %d)  30 kHz %d (resto %d)  banda angosta %d\n", v[a], h ? "SEÑAL DJI" : "nada     ", r.rho[0], r.ref[0], r.rho[1], r.ref[1], r.nb);
	}
	printf("%d con señal de %d\n", si, n - 1 - mal);
	return mal != 0;
}
