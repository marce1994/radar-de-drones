/* SPDX-License-Identifier: GPL-3.0-or-later
 * Radar screen for the XIAO ESP32-S3 Plus. No radio here: the C5 listens, this board shows.
 * GC9A01 start-up sequence: values from Espressif's esp_lcd_gc9a01 (Apache-2.0). */
#include <string.h>
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "driver/uart.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_task_wdt.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "radar_draw.h"

#define P_RST 1   /* D0 */
#define P_CS 2    /* D1 */
#define P_BUZ 3   /* D2, transistor base through 1 k */
#define P_DC 4    /* D3 */
#define P_BL 5    /* D4 */
#define P_BTN 6   /* D5, to GND */
#define P_C5_TX 43 /* D6 -> C5 D7 */
#define P_C5_RX 44 /* D7 <- C5 D6 */
#define P_CLK 7   /* D8 */
#define P_GPS 8   /* D9 <- GPS TX */
#define P_DIN 9   /* D10 */
#define C5_BAUD 1000000
#define ROTATE_180 1 /* the module is mounted upside down in the case */
#define C5_START "CFG out=all stat=1\n" /* also makes the C5 answer on this UART instead of USB */
#define C5_LISTEN "DRONEID\n"

static spi_device_handle_t lcd;
static struct rc R;
static uint32_t ms(void) { return (uint32_t)(esp_timer_get_time() / 1000); }

static void tx(int dc, const void *p, size_t n)
{
	if (!n) return;
	gpio_set_level(P_DC, dc);
	spi_transaction_t t = {.length = n * 8, .tx_buffer = p};
	ESP_ERROR_CHECK(spi_device_polling_transmit(lcd, &t));
}
static void cmd(uint8_t c, const uint8_t *d, size_t n)
{
	uint8_t b[16];
	b[0] = c; tx(0, b, 1);
	if (n) { memcpy(b, d, n); tx(1, b, n); }
}
/* length, command, data...; ends with 0xff */
static const uint8_t k_init[] = {
	0,0xfe, 0,0xef, 1,0xeb,0x14, 1,0x84,0x60, 1,0x85,0xff, 1,0x86,0xff, 1,0x87,0xff, 1,0x8e,0xff, 1,0x8f,0xff, 1,0x88,0x0a, 1,0x89,0x23, 1,0x8a,0x00,
	1,0x8b,0x80, 1,0x8c,0x01, 1,0x8d,0x03, 4,0x90,8,8,8,8, 3,0xff,0x60,0x01,0x04, 1,0xc3,0x13, 1,0xc4,0x13, 1,0xc9,0x30, 1,0xbe,0x11, 2,0xe1,0x10,0x0e,
	3,0xdf,0x21,0x0c,0x02, 6,0xf0,0x45,0x09,0x08,0x08,0x26,0x2a, 6,0xf1,0x43,0x70,0x72,0x36,0x37,0x6f, 6,0xf2,0x45,0x09,0x08,0x08,0x26,0x2a,
	6,0xf3,0x43,0x70,0x72,0x36,0x37,0x6f, 2,0xed,0x1b,0x0b, 1,0xae,0x77, 1,0xcd,0x63, 9,0x70,0x07,0x07,0x04,0x0e,0x0f,0x09,0x07,0x08,0x03, 1,0xe8,0x34,
	8,0x60,0x38,0x0b,0x6d,0x6d,0x39,0xf0,0x6d,0x6d, 8,0x61,0x38,0xf4,0x6d,0x6d,0x38,0xf7,0x6d,0x6d,
	12,0x62,0x38,0x0d,0x71,0xed,0x70,0x70,0x38,0x0f,0x71,0xef,0x70,0x70, 12,0x63,0x38,0x11,0x71,0xf1,0x70,0x70,0x38,0x13,0x71,0xf3,0x70,0x70,
	7,0x64,0x28,0x29,0xf1,0x01,0xf1,0x00,0x07, 10,0x66,0x3c,0x00,0xcd,0x67,0x45,0x45,0x10,0x00,0x00,0x00, 10,0x67,0x00,0x3c,0x00,0x00,0x00,0x01,0x54,0x10,0x32,0x98,
	7,0x74,0x10,0x45,0x80,0x00,0x00,0x4e,0x00, 2,0x98,0x3e,0x07, 2,0x99,0x3e,0x07, 2,0xb6,0x00,0x20 /* source scan direction, as Waveshare does: without it the image is mirrored */, 1,0x36,0x08 /* BGR */, 1,0x3a,0x55 /* RGB565 */, 0,0x21 /* IPS: inverted */, 0xff};

static void lcd_init(void)
{
	const spi_bus_config_t bus = {.mosi_io_num = P_DIN, .miso_io_num = -1, .sclk_io_num = P_CLK, .quadwp_io_num = -1, .quadhd_io_num = -1, .max_transfer_sz = 240 * 20 * 2};
	const spi_device_interface_config_t dev = {.clock_speed_hz = 40000000, .mode = 0, .spics_io_num = P_CS, .queue_size = 1};
	ESP_ERROR_CHECK(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO));
	ESP_ERROR_CHECK(spi_bus_add_device(SPI2_HOST, &dev, &lcd));
	const gpio_config_t out = {.pin_bit_mask = 1ULL << P_RST | 1ULL << P_DC | 1ULL << P_BL, .mode = GPIO_MODE_OUTPUT};
	ESP_ERROR_CHECK(gpio_config(&out));
	gpio_set_level(P_BL, 0);
	gpio_set_level(P_RST, 0); vTaskDelay(pdMS_TO_TICKS(20));
	gpio_set_level(P_RST, 1); vTaskDelay(pdMS_TO_TICKS(120));
	for (const uint8_t *p = k_init; *p != 0xff; p += 2 + p[0]) cmd(p[1], p + 2, p[0]);
	cmd(0x11, NULL, 0); vTaskDelay(pdMS_TO_TICKS(120));
	cmd(0x29, NULL, 0);
}
static void lcd_show(uint16_t *fb, uint16_t *line)
{
	const uint8_t xy[4] = {0, 0, 0, 239};
	cmd(0x2a, xy, 4); cmd(0x2b, xy, 4); cmd(0x2c, NULL, 0);
	for (int y = 0; y < 240; y += 20) {
		for (int i = 0; i < 240 * 20; i++) {
			const int k = y * 240 + i;
			line[i] = __builtin_bswap16(fb[ROTATE_180 ? 240 * 240 - 1 - k : k]);
		}
		tx(1, line, 240 * 20 * 2);
	}
}
static void uart_open(uart_port_t u, int baud, int tx_pin, int rx_pin)
{
	const uart_config_t c = {.baud_rate = baud, .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE, .stop_bits = UART_STOP_BITS_1, .source_clk = UART_SCLK_DEFAULT};
	ESP_ERROR_CHECK(uart_driver_install(u, 4096, 0, 0, NULL, 0));
	ESP_ERROR_CHECK(uart_param_config(u, &c));
	ESP_ERROR_CHECK(uart_set_pin(u, tx_pin, rx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
}
/* lines are stamped with the time of the loop turn, so nothing looks newer than "now" */
static void feed(uart_port_t u, struct rc_buf *l, void (*f)(const char *, uint32_t), uint32_t now)
{
	uint8_t in[256]; int k;
	while ((k = uart_read_bytes(u, in, sizeof(in), 0)) > 0)
		for (int i = 0; i < k; i++) if (rc_feed(l, (char)in[i])) f(l->s, now);
}
static bool quiet(uint32_t now) { return !R.radio_seen || now - R.radio_ms > RC_QUIET_MS; }
static void on_c5(const char *s, uint32_t now)
{
	rc_line(&R, s, now);
	/* a command garbled on the wire takes the C5 out of the receiver: it still answers CFG, but it is not listening. If it
	 * was talking a moment ago it is fine: the answer is a repeated or damaged one, and starting again would lose its tracks */
	if (quiet(now) && !strncmp(s, "CFG {", 5) && strstr(s, "\"rx\":0")) uart_write_bytes(UART_NUM_1, C5_LISTEN, strlen(C5_LISTEN));
}
static void on_gps(const char *s, uint32_t now) { (void)now; rc_nmea(&R, s); }
static void drop(const char *s, uint32_t now) { (void)s; (void)now; }
static void buzz(bool on) { gpio_set_level(P_BUZ, on); } /* active buzzer: it only needs power */

void app_main(void)
{
	uint16_t *fb = heap_caps_malloc(240 * 240 * 2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT), *line = heap_caps_malloc(240 * 20 * 2, MALLOC_CAP_DMA);
	ESP_ERROR_CHECK(fb && line ? ESP_OK : ESP_ERR_NO_MEM);
	rc_init(&R);
	const gpio_config_t bz = {.pin_bit_mask = 1ULL << P_BUZ, .mode = GPIO_MODE_OUTPUT};
	ESP_ERROR_CHECK(gpio_config(&bz)); buzz(false);
	const gpio_config_t in = {.pin_bit_mask = 1ULL << P_BTN, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE};
	ESP_ERROR_CHECK(gpio_config(&in));
	uart_open(UART_NUM_1, C5_BAUD, P_C5_TX, P_C5_RX);
	uart_open(UART_NUM_2, 9600, UART_PIN_NO_CHANGE, P_GPS);
	lcd_init();
	static struct rc_buf lc5, lgps;
	uint32_t ask = 0, frame = 0, beep = 0; int left = 0; bool on = false, lit = false;
	const uint32_t start = ms();
	ESP_ERROR_CHECK(esp_task_wdt_add(NULL)); /* if the loop stops for 5 s, the board restarts */
	bool demo = !gpio_get_level(P_BTN);      /* button held while powering up: show every screen once */
	struct rc_key key = {demo, start};
	for (;;) {
		esp_task_wdt_reset();
		const uint32_t now = ms();
		feed(UART_NUM_1, &lc5, demo ? drop : on_c5, now);
		feed(UART_NUM_2, &lgps, demo ? drop : on_gps, now);
		if (demo) demo = rc_demo(&R, start, now);
		/* the C5 starts talking on USB: ask for this UART at boot and whenever it goes quiet (it sends STAT every 10 s) */
		if (!demo && quiet(now) && now - ask > 2000) { uart_write_bytes(UART_NUM_1, C5_START, strlen(C5_START)); ask = now; }
		if (rc_press(&key, !gpio_get_level(P_BTN), now)) rc_button(&R, now);
		rc_tick(&R, now);
		if (R.beeps) { left = 2 * R.beeps; R.beeps = 0; beep = now; }
		if (R.muted) left = 0;
		if (left && (int32_t)(now - beep) >= 0) { on = !on; buzz(on); left--; beep = now + 120; }
		if (!left && on && (R.muted || (int32_t)(now - beep) >= 0)) { on = false; buzz(false); }
		if (now - frame >= 100) { frame = now; rd_draw(fb, &R, now); lcd_show(fb, line); if (!lit) { gpio_set_level(P_BL, 1); lit = true; } }
		vTaskDelay(pdMS_TO_TICKS(5));
	}
}
