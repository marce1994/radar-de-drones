/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Banco de pruebas para la C5 real. Comando serie: BENCH <T|D|R|P> [n]. Solo recepcion, salvo lo que ya hace ESP-SDR.
 *   T  ciclos de cada etapa (captura, marcas, detectores exactos y rapidos), primera vez (cache fria) y minimo
 *   D  aire real: por canal, cuanto coinciden el detector exacto y el rapido, y cuantas veces llama al exacto
 *   R  resintonia con y sin recalibrar la continua: tiempo, continua y ruido que quedan
 *   P  captura disparada por registros, sin esperar: ¿completa?, ¿cuanto queda libre la CPU? */
#include "esp_cpu.h"
static void bench_say(const char *f, ...) {
	char b[256]; va_list a; va_start(a, f); int n = vsnprintf(b, sizeof(b), f, a); va_end(a);
	if (n > 0) burst_serial_send(b, n < (int)sizeof(b) ? (size_t)n : sizeof(b) - 1);
}
struct bench_s { uint32_t first, min, max, n; uint64_t sum; };
static void bench_add(struct bench_s *s, uint32_t c) { if (!s->n++) s->first = s->min = c; if (c < s->min) s->min = c; if (c > s->max) s->max = c; s->sum += c; }
static void bench_out(const char *k, const struct bench_s *s) {
	bench_say("BENCH T %s n=%u primera=%u min=%u media=%u max=%u\n", k, (unsigned)s->n, (unsigned)s->first, (unsigned)s->min, (unsigned)(s->n ? s->sum / s->n : 0), (unsigned)s->max);
}
#define BT(s, x) do { const uint32_t c0_ = esp_cpu_get_cycle_count(); x; bench_add(&(s), esp_cpu_get_cycle_count() - c0_); } while (0)

static void bench_times(unsigned n) {
	struct bench_s cap = {0}, fill = {0}, sparse = {0}, ex = {0}, fa = {0}, wx = {0}, w1 = {0}, w3 = {0}, cp = {0}, de = {0};
	struct c5d_result r; struct sens_result s; struct ddec_result d; int64_t ts; unsigned bad = 0; struct c5d_state own = {0};
	did_tune(0);
	for (unsigned k = 0; k < n; k++) {
		bool ok; BT(cap, ok = did_capture(DID_RATE, 0, &ts)); if (!ok) { bad++; continue; }
		c5d_swap(&own); BT(ex, c5d_find(IQ_BUFFER, DID_CAP_N, &did.cfg, &r)); c5d_swap(&own); BT(fa, c5d_find_fast(IQ_BUFFER, DID_CAP_N, &did.cfg, &r, did.mem));
		BT(wx, sens_find(IQ_BUFFER, did.mem, &s)); BT(w1, sens_find_fast(IQ_BUFFER, did.mem, &s, SENS_15)); BT(w3, sens_find_fast(IQ_BUFFER, did.mem, &s, SENS_15 | SENS_30));
		if (k < 4) { BT(cp, ddec_copy20(IQ_BUFFER, DID_CAP_N, 0, did.mem)); BT(de, ddec_decode(did.mem, &d)); }
		BT(fill, for (unsigned j = 0; j < DID_CAP_N; j++) ((volatile uint32_t *)IQ_BUFFER)[j] = DID_CAP_FILL);
		BT(sparse, for (unsigned j = 0; j < DID_CAP_N; j += 97) ((volatile uint32_t *)IQ_BUFFER)[j] = DID_CAP_FILL);
		if (!(k & 15)) vTaskDelay(1);
	}
	bench_out("captura", &cap); bench_out("marcas_todas", &fill); bench_out("marcas_97", &sparse);
	bench_out("busqueda_exacta", &ex); bench_out("busqueda_rapida", &fa);
	bench_out("debil_exacto", &wx); bench_out("debil_rapido_15", &w1); bench_out("debil_rapido_15_30", &w3);
	bench_out("copia", &cp); bench_out("decodificar", &de); bench_say("BENCH T fallidas=%u\n", bad);
}

static void bench_air(unsigned n) {
	for (int ch = 0; ch < DID_NCH; ch++) {
		unsigned e = 0, f = 0, full = 0, lost = 0, lostfull = 0, extra = 0, calls = 0, we = 0, wf = 0, wl = 0, wc = 0, got = 0;
		struct c5d_result a, b; struct sens_result s; int64_t ts; did_tune(ch); struct c5d_state own = {0};
		for (unsigned k = 0; k < n; k++) {
			if (!did_capture(DID_RATE, 0, &ts)) continue;
			/* cada uno con el ruido y la continua que aprendio el mismo; las primeras 8 son solo para aprender */
			const int y = c5d_find_fast(IQ_BUFFER, DID_CAP_N, &did.cfg, &b, did.mem); calls += c5d_exact;
			c5d_swap(&own); const int x = c5d_find(IQ_BUFFER, DID_CAP_N, &did.cfg, &a); c5d_swap(&own);
			if (got++ < 8) { calls = 0; continue; }
			e += x > 0; f += y > 0; full += x > 0 && a.full; lost += x > 0 && !y; lostfull += x > 0 && a.full && !y; extra += y > 0 && !x;
			const int p = sens_find(IQ_BUFFER, did.mem, &s), q = sens_find_fast(IQ_BUFFER, did.mem, &s, SENS_15 | SENS_30); we += p > 0; wf += q > 0; wl += p > 0 && !q; wc += sens_exact;
			if (!(k & 15)) vTaskDelay(1);
		}
		bench_say("BENCH D mhz=%u n=%u fuerte: exacto=%u completas=%u rapido=%u perdidas=%u perdidas_completas=%u nuevas=%u analisis=%u | debil: exacto=%u rapido=%u perdidas=%u analisis=%u\n",
			k_did_mhz[ch], got > 8 ? got - 8 : 0, e, full, f, lost, lostfull, extra, calls, we, wf, wl, wc);
	}
}

/* Cambia de canal como prepare_rx(), pero sin rx_recalibrate(): mantiene las tablas de continua del ultimo canal. */
static void bench_tune_nocal(int ch) {
	frequency_mhz = k_did_mhz[ch]; gain_code = did.gain[ch];
	phy_chip_set_chan(frequency_mhz, rx_channel_mode);
	phy_stop_tx_tone(1); phy_pbus_workmode(); phy_pbus_xpd_tx_off(); phy_pbus_xpd_rx_on(1); phy_set_rxclk_en(1);
	if (rx_filter >= 0) phy_rx_filter_mode((unsigned)rx_filter);
	gain_apply(); rx_ready = true;
}
static void bench_level(const char *k, int ch, uint32_t us) {
	int64_t ts, si = 0, sq = 0; uint64_t emin = ~0ull; unsigned n = 0, bad = 0; uint32_t clip = 0;
	const bool stale = rx_recalibration_stale();
	for (int c = 0; c < 12; c++) {
		if (!did_capture(DID_RATE, 0, &ts)) { bad++; continue; }
		for (unsigned b = 0; b + 512 <= DID_CAP_N; b += 512) { /* el bloque mas quieto: ruido del receptor, sin paquetes */
			int32_t a = 0, q = 0; uint64_t e = 0;
			for (unsigned j = 0; j < 512; j++) { const int i = (int32_t)(IQ_BUFFER[b + j] << 22) >> 22, z = (int32_t)(IQ_BUFFER[b + j] << 12) >> 22; a += i; q += z; e += (uint32_t)(i * i + z * z); clip += i > 509 || i < -510; }
			const uint64_t v = e - ((uint64_t)((int64_t)a * a + (int64_t)q * q) >> 9); if (v < emin) { emin = v; si = a; sq = q; n = 512; }
		}
	}
	bench_say("BENCH R %s mhz=%u us=%u vencida=%d fallidas=%u continua_i=%d continua_q=%d potencia_ruido=%u saturadas=%u\n", k, k_did_mhz[ch], (unsigned)us, stale, bad,
		n ? (int)(si * 10 / (int)n) : 0, n ? (int)(sq * 10 / (int)n) : 0, (unsigned)(emin / 512), (unsigned)clip);
}
static void bench_retune(unsigned n) {
	for (unsigned p = 0; p < n; p++) for (int ch = 0; ch < DID_NCH; ch++) {
		int64_t t = esp_timer_get_time(); did_tune(ch); const uint32_t con = (uint32_t)(esp_timer_get_time() - t); bench_level("con", ch, con);
		did_tune(ch < 4 ? (ch + 1) % 4 : 4 + (ch - 3) % 4); /* viene de otro canal de la misma banda, recien calibrado */
		t = esp_timer_get_time(); bench_tune_nocal(ch); const uint32_t sin = (uint32_t)(esp_timer_get_time() - t); bench_level("sin", ch, sin);
		did_tune(ch < 4 ? 5 : 1); t = esp_timer_get_time(); bench_tune_nocal(ch); bench_level("sin_otra_banda", ch, (uint32_t)(esp_timer_get_time() - t));
		vTaskDelay(1); /* deja correr a lo demas: si no, salta el guardian */
	}
	rx_ready = false; did_tune(0);
}

/* adctrig() deja el volcado configurado; despues alcanza con repetir el pulso. Misma secuencia que la sonda de ESP-SDR
 * para la C5 (acquire_iq con SAMPLE_RATE_PROBE), conservando la fuente que dejo adctrig(). */
static void bench_overlap(unsigned n) {
	int64_t ts; did_tune(0); struct bench_s arm = {0}, tot = {0}; unsigned full = 0, part = 0, none = 0, tmo = 0, edge = 0;
	unsigned sv[2]; uint32_t work = 0;
	if (!did_capture(DID_RATE, 0, &ts)) { bench_say("ERR BENCH P captura\n"); return; }
	bench_say("BENCH P reg9004=%08x reg9008=%08x reg9018=%08x dueno=%08x\n", (unsigned)REG_READ(0x600a9004u), (unsigned)REG_READ(0x600a9008u), (unsigned)REG_READ(0x600a9018u), (unsigned)REG_READ(SRAM_OWNER_REG));
	for (unsigned k = 0; k < n; k++) {
		for (unsigned j = 0; j < DID_CAP_N; j++) IQ_BUFFER[j] = DID_CAP_FILL;
		for (unsigned j = 0; j < 4; j++) IQ_BUFFER[DID_CAP_N + j] = DID_CAP_GUARD ^ j;
		rx_analog_apply(sv); const uint32_t owner = REG_READ(SRAM_OWNER_REG), c0 = esp_cpu_get_cycle_count();
		REG_WRITE(SRAM_OWNER_REG, (owner & ~0xf00u) | 0x10200u);
		const uint32_t ctrl = 0x80000000u | DID_CAP_N; REG_WRITE(0x600a9004u, ctrl); REG_WRITE(0x600a9004u, ctrl | (1u << 19)); REG_WRITE(0x600a9004u, ctrl);
		bench_add(&arm, esp_cpu_get_cycle_count() - c0);
		const int64_t t0 = esp_timer_get_time(); bool done = false;
		while (!(done = REG_READ(0x600a9004u) & (1u << 22)) && esp_timer_get_time() - t0 < 5000) work++; /* aca la CPU esta libre (sin tocar 0x40820000-0x4083ffff) */
		bench_add(&tot, esp_cpu_get_cycle_count() - c0); REG_WRITE(0x600a9004u, 0); REG_WRITE(SRAM_OWNER_REG, owner); rx_analog_restore(sv);
		unsigned w = 0; for (unsigned j = 0; j < DID_CAP_N; j++) w += IQ_BUFFER[j] != DID_CAP_FILL;
		for (unsigned j = 0; j < 4; j++) if (IQ_BUFFER[DID_CAP_N + j] != (DID_CAP_GUARD ^ j)) { edge++; break; }
		if (!done) tmo++;
		if (w == DID_CAP_N) full++; else if (w) part++; else none++;
		vTaskDelay(1);
	}
	bench_out("P_armar", &arm); bench_out("P_total", &tot);
	bench_say("BENCH P n=%u completas=%u parciales=%u vacias=%u sin_aviso=%u desbordes=%u vueltas_libres=%u\n", n, full, part, none, tmo, edge, (unsigned)(n ? work / n : 0));
}

static bool bench_command(const char *line) {
	char m = 0; unsigned n = 0; if (strncmp(line, "BENCH ", 6)) return false;
	const int q = sscanf(line, "BENCH %c %u", &m, &n); if (q < 2) n = m == 'T' ? 64 : m == 'D' ? 300 : m == 'R' ? 2 : 50;
	if (n > 5000) n = 5000;
	if (!did.mem) { bench_say("ERR BENCH memoria\n"); return true; }
	if (m == 'T') bench_times(n); else if (m == 'D') bench_air(n); else if (m == 'R') bench_retune(n); else if (m == 'P') bench_overlap(n);
	else { bench_say("ERR BENCH uso\n"); return true; }
	bench_say("BENCH %c FIN\n", m); return true;
}
