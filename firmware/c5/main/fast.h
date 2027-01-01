/* SPDX-License-Identifier: GPL-3.0-or-later
 * Same answers as c5d_find and sens_find, several times faster when there is nothing to find: a cheap filter looks at
 * every capture and the exact detector only runs, and decides, when the filter sees something. */
#pragma once
#include <stdint.h>
#include "sens.h"
enum { SENS_15 = 1, SENS_30 = 2 };   /* subcarrier spacings to look for, in kHz */
int sens_find_fast(const uint32_t *w, void *scratch, struct sens_result *r, int which);
/* Does the capture have the 15 kHz comb? di, dq: DC measured on the quiet part. Used by c5d_find_fast */
int sens_comb15(const uint32_t *w, void *scratch, int di, int dq);
extern int sens_exact, c5d_exact;    /* 1 if the last call needed the exact detector (for the bench) */
#ifdef C5_DETECT_H_
int c5d_find_fast(const uint32_t *w, uint32_t n, const struct c5d_config *cfg, struct c5d_result *r, void *scratch);
/* What the burst detectors learn from one capture to the next (shared by both). Swapping it lets each one keep its own, to
 * compare them on the same capture */
struct c5d_state { int32_t dci, dcq; uint32_t noise; };
void c5d_swap(struct c5d_state *s);
#endif
