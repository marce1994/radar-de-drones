/* SPDX-License-Identifier: GPL-3.0-or-later
 * Radar logic: what the C5 says (text lines over UART) -> what the screen shows. Portable C, tested on a PC. */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define RC_MAX 4                /* drones on screen */
#define RC_MEM 12               /* drones remembered, on screen or not */
#define RC_LOST_MS 20000        /* off the screen: the C5 drops a track after ~18 s */
#define RC_AGAIN_MS 60000       /* away for longer than this: it beeps again when it comes back */
#define RC_FORGET_MS 600000     /* a drone that hides behind a building is still the same one: needed for "is following" */
#define RC_RADIO_MS 25000       /* no line at all from the C5 for this long: radio fault */
#define RC_PRES_ON 3            /* presence hits ... */
#define RC_PRES_WIN_MS 6000     /* ... within this time */
#define RC_PRES_OFF_MS 8000
#define RC_FOLLOW_MS 300000     /* "is following": same id for 5 min ... */
#define RC_FOLLOW_M 3000        /* ... and 3 km. First guess, to be tuned on the road */
#define RC_MUTE_MS 600000
#define RC_QUIET_MS 12000       /* the C5 sends STAT every 10 s: quiet for longer than this, ask it what is going on */
/* id 0: free place. used: on the screen now; if not, only remembered */
struct rc_track { bool used; uint32_t id, alias, first_ms, last_ms; float snr; double lat0, lon0; bool follow, gps; };
struct rc {
	struct rc_track t[RC_MEM];
	uint32_t pres_ms[RC_PRES_ON]; bool pres; int pres_rho;
	uint32_t radio_ms; bool radio_seen, radio_lost;
	double lat, lon; bool gps;
	uint32_t mute_until; bool muted;
	int beeps;                    /* pending beeps, consumed by the caller */
	uint32_t pending_id;          /* id of the frame that came just before its DET line, or 0 */
	uint32_t pending_det;         /* ... and how that DET line has to call it */
	int demo;                     /* next step of the demo; 0: not running */
};
struct rc_buf { char s[1024]; size_t n; bool skip; };  /* a line being received */
struct rc_key { bool down; uint32_t t; };              /* a button to GND */
void rc_init(struct rc *r);
void rc_line(struct rc *r, const char *line, uint32_t now);  /* one line from the C5 */
bool rc_nmea(struct rc *r, const char *line);                /* one line from the GPS (RMC) */
void rc_button(struct rc *r, uint32_t now);
void rc_tick(struct rc *r, uint32_t now);
int rc_count(const struct rc *r);
bool rc_quiet(const struct rc *r, uint32_t now);              /* time to send CFG to the C5 */
bool rc_radio_ok(const struct rc *r, uint32_t now);
bool rc_feed(struct rc_buf *b, char c);                      /* true: b->s has a whole line */
bool rc_press(struct rc_key *k, bool low, uint32_t now);     /* true once per press */
bool rc_demo(struct rc *r, uint32_t start, uint32_t now);    /* false when it ends */
