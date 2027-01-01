#include "radar_core.h"
#include "radar_draw.h"
static struct rc R; static uint16_t fb[240*240];
void a_init(void){rc_init(&R);} void a_line(const char*l,uint32_t t){rc_line(&R,l,t);} int a_nmea(const char*l){return rc_nmea(&R,l);} void a_tick(uint32_t t){rc_tick(&R,t);} void a_btn(uint32_t t){rc_button(&R,t);}
int a_n(void){return rc_count(&R);} int a_pres(void){return R.pres;} int a_beep(void){int b=R.beeps;R.beeps=0;return b;} int a_follow(void){for(int i=0;i<RC_MEM;i++)if(R.t[i].used&&R.t[i].follow)return 1;return 0;} int a_ok(uint32_t t){return rc_radio_ok(&R,t);} int a_muted(void){return R.muted;} float a_snr(int i){return R.t[i].snr;} uint16_t*a_draw(uint32_t t){rd_draw(fb,&R,t);return fb;}
