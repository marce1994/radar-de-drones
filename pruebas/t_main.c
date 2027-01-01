/* Corre el main.c REAL de la S3 en una PC, contra una placa inventada: reloj, puertos serie, botón, buzzer y pantalla.
 * No reemplaza a ESP-IDF ni a una placa: prueba la lógica del programa, no la electrónica. Ver rapidas.sh */
#include <setjmp.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* ---- lo mínimo de ESP-IDF que usa main.c ---- */
typedef int esp_err_t; typedef int uart_port_t; typedef void *spi_device_handle_t;
#define ESP_OK 0
#define ESP_ERR_NO_MEM 1
#define ESP_ERROR_CHECK(x) do { if ((x) != ESP_OK) { puts("FALLA ESP_ERROR_CHECK: " #x); exit(2); } } while (0)
#define MALLOC_CAP_INTERNAL 0
#define MALLOC_CAP_8BIT 0
#define MALLOC_CAP_DMA 0
#define heap_caps_malloc(n, c) malloc(n)
#define pdMS_TO_TICKS(x) (x)
enum { UART_NUM_1 = 1, UART_NUM_2, UART_PIN_NO_CHANGE = -1, UART_DATA_8_BITS = 0, UART_PARITY_DISABLE = 0, UART_STOP_BITS_1 = 0, UART_SCLK_DEFAULT = 0 };
enum { GPIO_MODE_INPUT = 1, GPIO_MODE_OUTPUT, GPIO_PULLUP_ENABLE = 1, SPI2_HOST = 1, SPI_DMA_CH_AUTO = 3 };
typedef struct { int baud_rate, data_bits, parity, stop_bits, source_clk; } uart_config_t;
typedef struct { uint64_t pin_bit_mask; int mode, pull_up_en; } gpio_config_t;
typedef struct { int mosi_io_num, miso_io_num, sclk_io_num, quadwp_io_num, quadhd_io_num, max_transfer_sz; } spi_bus_config_t;
typedef struct { int clock_speed_hz, mode, spics_io_num, queue_size; } spi_device_interface_config_t;
typedef struct { size_t length; const void *tx_buffer; } spi_transaction_t;

static int64_t us, fin_us; static jmp_buf salir;
static int level[64]; static uint64_t outs;
static char rx[3][8192]; static size_t rxn[3]; static int pines[3][2], baud[3];
static int pitidos, pedidos, arranques; static int64_t buz_on;
static void (*guion)(void);                       /* se llama cada vez que el programa mira la hora */
static uint8_t ram[240 * 240 * 2]; static size_t rp; static int ult_cmd, cuadros, spi_hz, inicio[64], ninicio;
static bool grande;

static int64_t esp_timer_get_time(void) { us += 40; if (us > fin_us) longjmp(salir, 1); if (guion) guion(); return us; }
static void vTaskDelay(int t) { us += 1000LL * t; }
static int vigilado, max_sin_aviso; static int64_t ult_aviso;
static int esp_task_wdt_add(void *t) { (void)t; vigilado = 1; ult_aviso = us; return 0; }
static int esp_task_wdt_reset(void) { if (us - ult_aviso > max_sin_aviso) max_sin_aviso = (int)(us - ult_aviso); ult_aviso = us; return 0; }
static int gpio_config(const gpio_config_t *c) { if (c->mode == GPIO_MODE_OUTPUT) outs |= c->pin_bit_mask; return 0; }
static int gpio_get_level(int p) { return level[p]; }
static int uart_driver_install(int u, int r, int t, int q, void *h, int f) { (void)u; (void)t; (void)q; (void)h; (void)f; return r <= 128; }
static int uart_param_config(int u, const uart_config_t *c) { baud[u] = c->baud_rate; return 0; }
static int uart_set_pin(int u, int t, int r, int a, int b) { (void)a; (void)b; pines[u][0] = t; pines[u][1] = r; return 0; }
static int uart_write_bytes(int u, const char *s, size_t n) { (void)n; if (u == 1 && !strcmp(s, "CFG out=all stat=1\n")) pedidos++; if (u == 1 && !strcmp(s, "DRONEID\n")) arranques++; us += 200; return (int)n; }
static int uart_read_bytes(int u, void *b, size_t n, int t)
{
	(void)t; if (n > rxn[u]) n = rxn[u];
	memcpy(b, rx[u], n); rxn[u] -= n; memmove(rx[u], rx[u] + n, rxn[u]); us += 300; return (int)n;
}
static int spi_bus_initialize(int h, const spi_bus_config_t *c, int d) { (void)h; (void)d; return c->max_transfer_sz < 9600; }
static int spi_bus_add_device(int h, const spi_device_interface_config_t *c, spi_device_handle_t *d) { (void)h; spi_hz = c->clock_speed_hz; *d = ram; return 0; }
static int gpio_set_level(int p, int v);
static int spi_device_polling_transmit(spi_device_handle_t h, spi_transaction_t *t);
#include "main.c"

static int gpio_set_level(int p, int v)
{
	if (!(outs >> p & 1)) { printf("FALLA GPIO%d no está configurado como salida\n", p); exit(2); }
	if (p == P_BUZ && v && !level[p]) { pitidos++; buz_on = us; }
	level[p] = v; return 0;
}
static int spi_device_polling_transmit(spi_device_handle_t h, spi_transaction_t *t)
{
	(void)h; const uint8_t *b = t->tx_buffer; const size_t n = t->length / 8;
	us += (int64_t)n * 8 * 1000000 / spi_hz + 5;
	if (n > 9600) grande = true;
	if (!level[P_DC]) { ult_cmd = b[0]; if (ninicio < 64) inicio[ninicio++] = b[0]; if (b[0] == 0x2c) { rp = 0; us += 60000; /* dibujar */ } return 0; }
	if (ult_cmd == 0x2c) { if (rp + n <= sizeof(ram)) memcpy(ram + rp, b, n); rp += n; if (rp == sizeof(ram)) cuadros++; }
	return 0;
}
/* ---- pruebas ---- */
static int bien, mal;
static void t(const char *n, bool c) { printf("%s %s\n", c ? "ok   " : "FALLA", n); if (c) bien++; else mal++; }
static void dice(int u, const char *s) { const size_t n = strlen(s); if (rxn[u] < sizeof(rx[u]) && n < sizeof(rx[u]) - rxn[u]) { memcpy(rx[u] + rxn[u], s, n); rxn[u] += n; } }
static int64_t prox, prox2; static bool c5_viva; static int visto_pedidos, sin_radio, perdidos, max_n;
static uint16_t esperado[240 * 240];
static void mirar(void)
{
	const uint32_t n = (uint32_t)(us / 1000);
	if (R.radio_seen && !R.demo && us > 8000000 && !rc_radio_ok(&R, n)) sin_radio++;
	if (max_n && !rc_count(&R)) perdidos++;
	if (rc_count(&R) > max_n) max_n = rc_count(&R);
}
static void correr(void (*g)(void), double s)
{
	us = 0; fin_us = (int64_t)(s * 1e6); guion = g; prox = prox2 = 0; pitidos = pedidos = arranques = visto_pedidos = sin_radio = perdidos = max_n = cuadros = ninicio = 0;
	rxn[1] = rxn[2] = 0; c5_viva = false; memset(level, 0, sizeof(level)); level[P_BTN] = 1; outs = 0;
	if (g) g();
	if (!setjmp(salir)) app_main();
}
/* la C5 sólo habla por este puerto después de recibir CFG; se reinicia a los 60 s */
static void viaje(void)
{
	mirar();
	if (pedidos > visto_pedidos) { visto_pedidos = pedidos; c5_viva = true; }
	static bool reinicio; if (us < 1000000) reinicio = false;
	if (us > 60000000 && !reinicio) { reinicio = true; c5_viva = false; dice(1, "\xff\x80" "ESP-ROM:esp32c5"); rx[1][rxn[1]++] = 0; }
	if (us >= prox2) { prox2 += 1000000; char s[100]; uint8_t c = 0; const double m = 35.7 + (double)us / 1e6 * 27 / 111000; sprintf(s, "$GPRMC,120000.00,A,35%08.5f,S,05830.00000,W,60.0,0.0,281226,,,A", (m - 35) * 60); for (char *p = s + 1; *p; p++) c ^= (uint8_t)*p; sprintf(s + strlen(s), "*%02X\r\n", c); dice(2, s); }
	if (us >= prox) { prox += 640000; if (c5_viva) dice(1, "DET {\"t_us\":1,\"status\":0,\"id4\":\"5ec7a190\",\"snr_db\":14.0}\r\n"); }
}
static void quieta(void) { mirar(); if (pedidos && us >= prox) { prox = us + 10000000; dice(1, "STAT {\"t_s\":1}\r\n"); } }
static void muere(void) { if (us < 15000000) viaje(); else mirar(); } /* la C5 se apaga a los 15 s */
/* una orden rota por ruido sacó a la C5 del modo escucha: contesta los CFG, pero no recibe hasta que le digan DRONEID */
static void parada(void)
{
	mirar();
	if (pedidos > visto_pedidos) { visto_pedidos = pedidos; dice(1, arranques ? "CFG {\"fw\":\"x\",\"rx\":1}\r\n" : "CFG {\"fw\":\"x\",\"rx\":0}\r\n"); }
	if (arranques && us >= prox) { prox = us + 10000000; dice(1, "STAT {\"t_s\":1}\r\n"); }
}
/* anda bien, pero llega un CFG repetido con una cifra cambiada: DRONEID la haría empezar de cero */
static void rota(void) { quieta(); if (us > 20000000 && !prox2) { prox2 = 1; dice(1, "CFG {\"fw\":\"x\",\"rx\":0}\r\n"); } }
static void rebotes(void)
{
	static const int64_t p[] = {5000, 5003, 5006, 5900, 5903, 5908, 5915, 8000, 8004, 8009, 8300, 8305, 8311}; /* ms de cada cambio: dos pulsaciones con rebote */
	quieta(); int v = 1; for (size_t i = 0; i < sizeof(p) / sizeof(p[0]); i++) if (us / 1000 >= p[i]) v = !v;
	level[P_BTN] = v; if (us > 6500000 && us < 7900000 && !R.muted) perdidos = 100;
}
static void apretado(void) { mirar(); level[P_BTN] = us > 3000000; }
static void largo(void) { quieta(); if (us > 9000000 && us < 60000000 && !rxn[1]) { static char b[3000]; memset(b, 'x', sizeof(b) - 1); dice(1, b); } if (us > 60000000 && us < 60100000) dice(1, "\n"); }

int main(void)
{
	correr(quieta, 40);
	t("pines y baudios de los dos puertos", pines[1][0] == 43 && pines[1][1] == 44 && pines[2][0] == -1 && pines[2][1] == 8 && baud[1] == 1000000 && baud[2] == 9600);
	t("arranque de la pantalla: 0xFE primero, después 0x11 y 0x29", inicio[0] == 0xfe && inicio[1] == 0xef && ninicio > 50);
	int k11 = 0, k29 = 0, k21 = 0; for (int i = 0; i < ninicio; i++) { if (inicio[i] == 0x21) k21 = i; if (inicio[i] == 0x11) k11 = i; if (inicio[i] == 0x29) k29 = i; }
	t("la tabla de arranque se lee entera", k21 && k11 == k21 + 1 && k29 == k11 + 1);
	t("dibuja varias veces por segundo y prende la luz", cuadros > 80 && level[P_BL] == 1 && !grande);
	rd_draw(esperado, &R, (uint32_t)(us / 1000)); bool ig = true; for (int i = 0; i < 240 * 240; i++) { const uint16_t v = esperado[240 * 240 - 1 - i]; ig &= ram[2 * i] == v >> 8 && ram[2 * i + 1] == (v & 255); }
	int b6 = -1, m36 = -1;
	for (int i = 0; i < ninicio; i++) { if (inicio[i] == 0xb6 && b6 < 0) b6 = i; if (inicio[i] == 0x36 && m36 < 0) m36 = i; }
	t("fija el sentido de barrido (B6) antes de la orientacion (36): sin eso la imagen sale espejada", b6 >= 0 && m36 > b6);
	t("lo que llega a la pantalla es el dibujo, girado 180° y byte alto primero", ig);
	t("sin drones: ni un pitido, ni «Sin radio»", !pitidos && !sin_radio);
	correr(viaje, 420);
	t("7 min con un drone: el drone nunca se cae de la lista", !perdidos);
	t("reinicio de la C5: nunca muestra «Sin radio» y le vuelve a pedir que hable", !sin_radio && pedidos >= 2 && pedidos <= 12);
	t("suena 1 vez al aparecer y 3 al seguirte, nada más", pitidos == 4 && !level[P_BUZ] && R.t[0].follow);
	t("el perro guardián está puesto y el ciclo le avisa varias veces por segundo", vigilado && max_sin_aviso < 500000);
	correr(muere, 120);
	t("se muere la C5: «Sin radio», 1 pitido del drone y 2 de aviso, una sola vez", sin_radio && pitidos == 3 && !level[P_BUZ]);
	correr(parada, 60); t("C5 parada: la vuelve a arrancar, una sola vez", arranques == 1 && rc_radio_ok(&R, (uint32_t)(us / 1000)));
	correr(rota, 40); t("un CFG dañado no reinicia una C5 que anda bien", !arranques);
	correr(rebotes, 12);
	t("botón con rebotes: silencia y vuelve", perdidos != 100 && !R.muted);
	correr(largo, 75);
	t("línea de 50 s sin fin y después normal: se recupera", rc_radio_ok(&R, (uint32_t)(us / 1000)));
	correr(NULL, 40); t("sin C5: pide cada 2 s, no se cuelga y no suena", pedidos > 15 && !pitidos && cuadros > 80);
	correr(apretado, 27);
	t("demo con el botón apretado al encender: 2 drones, «te sigue», sin silenciar", R.demo && max_n == 2 && !R.muted && !level[P_BUZ]);
	t("demo: 1 pitido por la señal, 1 por drone y 3 por «te sigue»", pitidos == 6 && !pedidos);
	correr(apretado, 40); t("la demo termina sola y arranca lo normal", !R.demo && !rc_count(&R) && pedidos > 0);
	printf("%d bien, %d mal\n", bien, mal); return mal != 0;
}
