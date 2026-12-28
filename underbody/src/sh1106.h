#ifndef _SH1106_H
#define _SH1106_H

#include <stdint.h>

#define SH1106_WIDTH        128
#define SH1106_HEIGHT       64
#define SH1106_I2C_ADDR     0x3C

/* SH1106 128x64 modules map columns 2..129 of internal 132-col RAM.
 * Change to 0 if using an SSD1306 display and image appears shifted 2px right. */
#define SH1106_COL_OFFSET   2

void sh1106_init(void);
void sh1106_refresh(void);
void sh1106_refresh_pages(uint8_t first_page, uint8_t last_page);
void sh1106_clear(uint8_t color);

void sh1106_pixel(int16_t x, int16_t y, uint8_t color);
void sh1106_hline(int16_t x, int16_t y, int16_t w, uint8_t color);
void sh1106_vline(int16_t x, int16_t y, int16_t h, uint8_t color);
void sh1106_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color);
void sh1106_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color);
void sh1106_fill_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color);
void sh1106_round_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color);
void sh1106_fill_round_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color);

void sh1106_draw_char(int16_t x, int16_t y, char c, uint8_t color, uint8_t scale);
void sh1106_draw_str(int16_t x, int16_t y, const char *s, uint8_t color, uint8_t scale);
void sh1106_draw_str_center(int16_t y, const char *s, uint8_t color, uint8_t scale);

#endif
