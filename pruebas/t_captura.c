/* Una C5 inventada con el modo presencia real (presencia.inc) y señales inventadas. Con -DCAPTURA, el programa de captura.
 * Escribe por la salida lo mismo que la placa por USB y guarda en verdad/ lo que "captó". Ver t_captura.py y rapidas.sh */
#include <stdarg.h>
#include <string.h>
#define main main_c5
#include "t_c5.c"
#undef main
#define IQ_BUFFER w
#define DID_RATE 2u
#define DDEC_MEM_BYTES (57 * 1024)
#define C5D_SYM0 0
struct did_track { int64_t t_exp; };
struct c5d_result { int found, full, start20, end20, rho, rho_ref; int32_t hint20; };
static struct { char *mem; uint8_t gain[8]; } did = {mem, {60, 60, 60, 60, 55, 55, 55, 55}};
static const uint16_t k_did_mhz[8] = {2414, 2429, 2444, 2459, 5756, 5776, 5796, 5816};
static int64_t reloj = 5000000; static int canal; static const char *verdad;
static int64_t esp_timer_get_time(void) { return reloj; }
static int64_t did_t_ns(int64_t ts, int32_t s) { return ts * 1000 + s * 50; }
static int did_next_ch(int c) { return (c + 1) & 7; }
static void did_tune(int c) { canal = c; }
static void vTaskDelay(int t) { reloj += t * 10000; }
__attribute__((format(printf, 1, 2))) static void did_always_printf(const char *f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); }
static bool did_capture(unsigned r, int x, int64_t *ts)
{
	(void)r; (void)x; reloj += 1000; *ts = reloj;
	if (canal == 3) ofdm(15e3, 3, 40, -(rand() % 1400)); else if (canal == 5) ofdm(30e3, 3, 40, -(rand() % 1400));
	else if (canal == 0) for (int k = 0; k < N; k++) put(k, 900 * g(), 900 * g()); /* saturada */
	else for (int k = 0; k < N; k++) put(k, 30 * g(), 30 * g());
	char n[500]; snprintf(n, sizeof n, "%s/%lld", verdad, (long long)(reloj / 1000));
	FILE *f = fopen(n, "wb"); if (!f) exit(3);
	fwrite(w, 4, N, f); fclose(f);
	return true;
}
#define DID_FW ""
#include "presencia.inc"
int main(int n, char **v)
{
	if (n != 2) return 2;
	verdad = v[1]; srand(7);
	(void)did_weak; (void)main_c5; (void)vTaskDelay;
	/* sin nada más que hacer, 120 pasos: con la captura andando, el envío los demora; sin ella, una vuelta cada 1,5 s justo */
	for (int k = 0; k < 120;) { if (did_pres_due(NULL, reloj)) { did_pres_step(); k++; } else reloj += 1000; }
#ifndef CAPTURA
	printf("FIN %lld\r\n", (long long)(reloj - 5000000) / 1000);
#endif
	return 0;
}
