#ifndef _OLED_H
#define _OLED_H

#include <stdint.h>

void oled_init(void);
void oled_show_splash(void);
void oled_draw_dashboard(uint8_t brake, uint8_t reverse, uint8_t hazard,
                         uint8_t ind_side, uint8_t blink_on,
                         uint8_t ind_lit_count, uint8_t run_fx,
                         uint8_t run_phase, uint8_t full_refresh);

#endif
