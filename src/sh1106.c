#include "sh1106.h"
#include "ch32fun.h"
#include <string.h>

/* 1 KB framebuffer: 8 pages x 128 columns */
static uint8_t fb[SH1106_WIDTH * (SH1106_HEIGHT / 8)];

/* I2C1 Fast Mode 400 kHz, modest timeout so LEDs stay responsive if OLED is unplugged */
#define I2C_CLKRATE     400000
#define I2C_PRERATE     2000000
#define I2C_TIMEOUT     15000

#define I2C_EVT_MASTER_MODE_SELECT \
	((uint32_t)0x00030001)
#define I2C_EVT_MASTER_TX_SELECTED \
	((uint32_t)0x00070082)
#define I2C_EVT_MASTER_BYTE_TRANSMITTED \
	((uint32_t)0x00070084)

/* Compact 5x7 ASCII font for 0x20 (' ') through 0x5A ('Z') */
static const uint8_t font5x7[][5] = {
	{0x00, 0x00, 0x00, 0x00, 0x00}, /*   */
	{0x00, 0x00, 0x5F, 0x00, 0x00}, /* ! */
	{0x00, 0x07, 0x00, 0x07, 0x00}, /* " */
	{0x14, 0x7F, 0x14, 0x7F, 0x14}, /* # */
	{0x24, 0x2A, 0x7F, 0x2A, 0x12}, /* $ */
	{0x23, 0x13, 0x08, 0x64, 0x62}, /* % */
	{0x36, 0x49, 0x55, 0x22, 0x50}, /* & */
	{0x00, 0x05, 0x03, 0x00, 0x00}, /* ' */
	{0x00, 0x1C, 0x22, 0x41, 0x00}, /* ( */
	{0x00, 0x41, 0x22, 0x1C, 0x00}, /* ) */
	{0x14, 0x08, 0x3E, 0x08, 0x14}, /* * */
	{0x08, 0x08, 0x3E, 0x08, 0x08}, /* + */
	{0x00, 0x50, 0x30, 0x00, 0x00}, /* , */
	{0x08, 0x08, 0x08, 0x08, 0x08}, /* - */
	{0x00, 0x60, 0x60, 0x00, 0x00}, /* . */
	{0x20, 0x10, 0x08, 0x04, 0x02}, /* / */
	{0x3E, 0x51, 0x49, 0x45, 0x3E}, /* 0 */
	{0x00, 0x42, 0x7F, 0x40, 0x00}, /* 1 */
	{0x42, 0x61, 0x51, 0x49, 0x46}, /* 2 */
	{0x21, 0x41, 0x45, 0x4B, 0x31}, /* 3 */
	{0x18, 0x14, 0x12, 0x7F, 0x10}, /* 4 */
	{0x27, 0x45, 0x45, 0x45, 0x39}, /* 5 */
	{0x3C, 0x4A, 0x49, 0x49, 0x30}, /* 6 */
	{0x01, 0x71, 0x09, 0x05, 0x03}, /* 7 */
	{0x36, 0x49, 0x49, 0x49, 0x36}, /* 8 */
	{0x06, 0x49, 0x49, 0x29, 0x1E}, /* 9 */
	{0x00, 0x36, 0x36, 0x00, 0x00}, /* : */
	{0x00, 0x56, 0x36, 0x00, 0x00}, /* ; */
	{0x08, 0x14, 0x22, 0x41, 0x00}, /* < */
	{0x14, 0x14, 0x14, 0x14, 0x14}, /* = */
	{0x00, 0x41, 0x22, 0x14, 0x08}, /* > */
	{0x02, 0x01, 0x51, 0x09, 0x06}, /* ? */
	{0x32, 0x49, 0x79, 0x41, 0x3E}, /* @ */
	{0x7E, 0x11, 0x11, 0x11, 0x7E}, /* A */
	{0x7F, 0x49, 0x49, 0x49, 0x36}, /* B */
	{0x3E, 0x41, 0x41, 0x41, 0x22}, /* C */
	{0x7F, 0x41, 0x41, 0x22, 0x1C}, /* D */
	{0x7F, 0x49, 0x49, 0x49, 0x41}, /* E */
	{0x7F, 0x09, 0x09, 0x09, 0x01}, /* F */
	{0x3E, 0x41, 0x49, 0x49, 0x7A}, /* G */
	{0x7F, 0x08, 0x08, 0x08, 0x7F}, /* H */
	{0x00, 0x41, 0x7F, 0x41, 0x00}, /* I */
	{0x20, 0x40, 0x41, 0x3F, 0x01}, /* J */
	{0x7F, 0x08, 0x14, 0x22, 0x41}, /* K */
	{0x7F, 0x40, 0x40, 0x40, 0x40}, /* L */
	{0x7F, 0x02, 0x0C, 0x02, 0x7F}, /* M */
	{0x7F, 0x04, 0x08, 0x10, 0x7F}, /* N */
	{0x3E, 0x41, 0x41, 0x41, 0x3E}, /* O */
	{0x7F, 0x09, 0x09, 0x09, 0x06}, /* P */
	{0x3E, 0x41, 0x51, 0x21, 0x5E}, /* Q */
	{0x7F, 0x09, 0x19, 0x29, 0x46}, /* R */
	{0x46, 0x49, 0x49, 0x49, 0x31}, /* S */
	{0x01, 0x01, 0x7F, 0x01, 0x01}, /* T */
	{0x3F, 0x40, 0x40, 0x40, 0x3F}, /* U */
	{0x1F, 0x20, 0x40, 0x20, 0x1F}, /* V */
	{0x3F, 0x40, 0x38, 0x40, 0x3F}, /* W */
	{0x63, 0x14, 0x08, 0x14, 0x63}, /* X */
	{0x07, 0x08, 0x70, 0x08, 0x07}, /* Y */
	{0x61, 0x51, 0x49, 0x45, 0x43}, /* Z */
};

static uint8_t i2c_chk_evt(uint32_t event_mask)
{
	uint32_t status = I2C1->STAR1 | ((uint32_t)I2C1->STAR2 << 16);
	return (status & event_mask) == event_mask;
}

static void i2c1_setup(void)
{
	RCC->APB1PRSTR |= RCC_APB1Periph_I2C1;
	RCC->APB1PRSTR &= ~RCC_APB1Periph_I2C1;

	uint16_t reg = I2C1->CTLR2;
	reg &= ~I2C_CTLR2_FREQ;
	reg |= (FUNCONF_SYSTEM_CORE_CLOCK / I2C_PRERATE) & I2C_CTLR2_FREQ;
	I2C1->CTLR2 = reg;

	/* Fast mode 400 kHz, 33% duty cycle */
	reg = (FUNCONF_SYSTEM_CORE_CLOCK / (3 * I2C_CLKRATE)) & I2C_CKCFGR_CCR;
	reg |= I2C_CKCFGR_FS;
	I2C1->CKCFGR = reg;

	I2C1->CTLR1 |= I2C_CTLR1_PE;
	I2C1->CTLR1 |= I2C_CTLR1_ACK;
}

static uint8_t i2c1_send(uint8_t control, const uint8_t *data, uint16_t len)
{
	uint32_t timeout;

	timeout = I2C_TIMEOUT;
	while ((I2C1->STAR2 & I2C_STAR2_BUSY) && --timeout);
	if (!timeout) {
		i2c1_setup();
		return 1;
	}

	I2C1->CTLR1 |= I2C_CTLR1_START;
	timeout = I2C_TIMEOUT;
	while (!i2c_chk_evt(I2C_EVT_MASTER_MODE_SELECT) && --timeout);
	if (!timeout) {
		i2c1_setup();
		return 1;
	}

	I2C1->DATAR = (SH1106_I2C_ADDR << 1);
	timeout = I2C_TIMEOUT;
	while (!i2c_chk_evt(I2C_EVT_MASTER_TX_SELECTED) && --timeout);
	if (!timeout) {
		I2C1->CTLR1 |= I2C_CTLR1_STOP;
		i2c1_setup();
		return 1;
	}

	timeout = I2C_TIMEOUT;
	while (!(I2C1->STAR1 & I2C_STAR1_TXE) && --timeout);
	if (!timeout) {
		I2C1->CTLR1 |= I2C_CTLR1_STOP;
		i2c1_setup();
		return 1;
	}
	I2C1->DATAR = control;

	while (len--) {
		timeout = I2C_TIMEOUT;
		while (!(I2C1->STAR1 & I2C_STAR1_TXE) && --timeout);
		if (!timeout) {
			I2C1->CTLR1 |= I2C_CTLR1_STOP;
			i2c1_setup();
			return 1;
		}
		I2C1->DATAR = *data++;
	}

	timeout = I2C_TIMEOUT;
	while (!i2c_chk_evt(I2C_EVT_MASTER_BYTE_TRANSMITTED) && --timeout);
	I2C1->CTLR1 |= I2C_CTLR1_STOP;

	return timeout ? 0 : 1;
}

static void sh1106_cmd(uint8_t c)
{
	i2c1_send(0x00, &c, 1);
}

void sh1106_init(void)
{
	RCC->APB1PCENR |= RCC_APB1Periph_I2C1;
	RCC->APB2PCENR |= RCC_APB2Periph_GPIOC | RCC_APB2Periph_AFIO;

	/* PC1 = I2C1 SDA, PC2 = I2C1 SCL (10 MHz AF Open-Drain) */
	GPIOC->CFGLR &= ~((0xFu << (4 * 1)) | (0xFu << (4 * 2)));
	GPIOC->CFGLR |= ((GPIO_Speed_10MHz | GPIO_CNF_OUT_OD_AF) << (4 * 1)) |
	                ((GPIO_Speed_10MHz | GPIO_CNF_OUT_OD_AF) << (4 * 2));

	i2c1_setup();
	Delay_Ms(20);

	static const uint8_t init_cmds[] = {
		0xAE,       /* Display OFF */
		0xD5, 0x80, /* Clock divide ratio / osc freq */
		0xA8, 0x3F, /* Multiplex ratio = 64 */
		0xD3, 0x00, /* Display offset = 0 */
		0x40,       /* Start line = 0 */
		0xAD, 0x8B, /* SH1106 DC-DC charge pump enable */
		0x8D, 0x14, /* SSD1306 charge pump enable (harmless on SH1106) */
		0xA1,       /* Segment remap (flip horizontal) */
		0xC8,       /* COM scan dir (flip vertical) */
		0xDA, 0x12, /* COM pins hardware config */
		0x81, 0xCF, /* Contrast */
		0xD9, 0xF1, /* Pre-charge period */
		0xDB, 0x40, /* VCOMH deselect level */
		0xA4,       /* Entire display ON follows RAM */
		0xA6,       /* Normal (non-inverted) display */
		0xAF,       /* Display ON */
	};

	for (uint8_t i = 0; i < sizeof(init_cmds); i++) {
		sh1106_cmd(init_cmds[i]);
	}

	sh1106_clear(0);
	sh1106_refresh();
}

void sh1106_refresh_pages(uint8_t first_page, uint8_t last_page)
{
	if (last_page > 7) last_page = 7;
	for (uint8_t page = first_page; page <= last_page; page++) {
		uint8_t addr_cmds[3] = {
			(uint8_t)(0xB0 | page),
			(uint8_t)(0x00 | (SH1106_COL_OFFSET & 0x0F)),
			(uint8_t)(0x10 | (SH1106_COL_OFFSET >> 4)),
		};
		for (uint8_t i = 0; i < 3; i++) {
			sh1106_cmd(addr_cmds[i]);
		}
		i2c1_send(0x40, &fb[page * SH1106_WIDTH], SH1106_WIDTH);
	}
}

void sh1106_refresh(void)
{
	sh1106_refresh_pages(0, 7);
}

void sh1106_clear(uint8_t color)
{
	memset(fb, color ? 0xFF : 0x00, sizeof(fb));
}

void sh1106_pixel(int16_t x, int16_t y, uint8_t color)
{
	if (x < 0 || x >= SH1106_WIDTH || y < 0 || y >= SH1106_HEIGHT) return;
	uint16_t idx = (uint16_t)x + ((uint16_t)(y >> 3) * SH1106_WIDTH);
	uint8_t bit = (uint8_t)(1u << (y & 7));
	if (color) {
		fb[idx] |= bit;
	} else {
		fb[idx] &= (uint8_t)~bit;
	}
}

void sh1106_hline(int16_t x, int16_t y, int16_t w, uint8_t color)
{
	for (int16_t i = 0; i < w; i++) {
		sh1106_pixel(x + i, y, color);
	}
}

void sh1106_vline(int16_t x, int16_t y, int16_t h, uint8_t color)
{
	for (int16_t i = 0; i < h; i++) {
		sh1106_pixel(x, y + i, color);
	}
}

void sh1106_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t color)
{
	int16_t dx = x1 > x0 ? x1 - x0 : x0 - x1;
	int16_t sx = x0 < x1 ? 1 : -1;
	int16_t dy = y1 > y0 ? -(y1 - y0) : -(y0 - y1);
	int16_t sy = y0 < y1 ? 1 : -1;
	int16_t err = dx + dy;

	for (;;) {
		sh1106_pixel(x0, y0, color);
		if (x0 == x1 && y0 == y1) break;
		int16_t e2 = 2 * err;
		if (e2 >= dy) { err += dy; x0 += sx; }
		if (e2 <= dx) { err += dx; y0 += sy; }
	}
}

void sh1106_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color)
{
	if (w <= 0 || h <= 0) return;
	sh1106_hline(x, y, w, color);
	sh1106_hline(x, y + h - 1, w, color);
	sh1106_vline(x, y, h, color);
	sh1106_vline(x + w - 1, y, h, color);
}

void sh1106_fill_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color)
{
	for (int16_t j = 0; j < h; j++) {
		sh1106_hline(x, y + j, w, color);
	}
}

void sh1106_round_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color)
{
	if (w < 4 || h < 4) {
		sh1106_rect(x, y, w, h, color);
		return;
	}
	sh1106_hline(x + 1, y, w - 2, color);
	sh1106_hline(x + 1, y + h - 1, w - 2, color);
	sh1106_vline(x, y + 1, h - 2, color);
	sh1106_vline(x + w - 1, y + 1, h - 2, color);
}

void sh1106_fill_round_rect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t color)
{
	if (w < 4 || h < 4) {
		sh1106_fill_rect(x, y, w, h, color);
		return;
	}
	sh1106_hline(x + 1, y, w - 2, color);
	sh1106_fill_rect(x, y + 1, w, h - 2, color);
	sh1106_hline(x + 1, y + h - 1, w - 2, color);
}

void sh1106_draw_char(int16_t x, int16_t y, char c, uint8_t color, uint8_t scale)
{
	if (c >= 'a' && c <= 'z') {
		c = (char)(c - ('a' - 'A'));
	}
	if (c < ' ' || c > 'Z') {
		c = ' ';
	}
	const uint8_t *glyph = font5x7[(uint8_t)(c - ' ')];
	for (uint8_t col = 0; col < 5; col++) {
		uint8_t bits = glyph[col];
		for (uint8_t row = 0; row < 7; row++) {
			if (bits & (1u << row)) {
				if (scale <= 1) {
					sh1106_pixel(x + col, y + row, color);
				} else {
					sh1106_fill_rect(x + col * scale, y + row * scale, scale, scale, color);
				}
			}
		}
	}
}

void sh1106_draw_str(int16_t x, int16_t y, const char *s, uint8_t color, uint8_t scale)
{
	int16_t adv = (int16_t)(6 * (scale ? scale : 1));
	while (*s) {
		sh1106_draw_char(x, y, *s++, color, scale);
		x += adv;
	}
}

void sh1106_draw_str_center(int16_t y, const char *s, uint8_t color, uint8_t scale)
{
	uint8_t sc = scale ? scale : 1;
	int16_t len = (int16_t)strlen(s);
	int16_t w = len > 0 ? (len * 6 * sc - sc) : 0;
	int16_t x = (SH1106_WIDTH - w) / 2;
	sh1106_draw_str(x, y, s, color, sc);
}
