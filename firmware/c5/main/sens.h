/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdint.h>
#ifndef SENS_RHO15
#define SENS_RHO15 190
#define SENS_RHO30 215
#endif
#define SENS_RATIO10 25
#define SENS_NB_MAX 350
#define SENS_SIDE10 8
struct sens_result {
	int found;            /* 0: nothing, 1: 15 kHz (DroneID, O2/O3 and some O4 video), 2: 30 kHz (O4 video) */
	int rho[2], ref[2];   /* x1000, peak and mean of the other phases, per numerology */
	int side[2];          /* x1000, highest peak with the lag 13 and 37 samples off (0: not needed) */
	int nb;               /* x1000, correlation at 0.2 us: high in narrowband signals */
	int32_t sym1;         /* sample of the first prefix of the best run */
};
#define SENS_SCRATCH_BYTES (45 * 1024)
int sens_find(const uint32_t *w, void *scratch, struct sens_result *r);
