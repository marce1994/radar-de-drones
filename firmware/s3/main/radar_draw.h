/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include "radar_core.h"
/* Draws the whole 240 x 240 screen, RGB565, first pixel at the top left. */
void rd_draw(uint16_t *fb, const struct rc *r, uint32_t now);
