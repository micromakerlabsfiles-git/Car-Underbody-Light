#include "led.h"
#include "ch32fun.h"

#define WS2812BSIMPLE_IMPLEMENTATION
#include "ws2812b_simple.h"

/* Shared single-strip GRB buffer saves RAM (33 bytes instead of 66) */
static uint8_t strip_buf[NUM_LEDS * 3];
static uint8_t under_buf[3];

static void set_px(uint8_t *buf, uint8_t idx, uint8_t r, uint8_t g, uint8_t b)
{
	uint8_t o = (uint8_t)(idx * 3);
	buf[o + 0] = g; /* WS2812B expects GRB byte order */
	buf[o + 1] = r;
	buf[o + 2] = b;
}

static uint8_t scale8(uint8_t v, uint8_t s)
{
	return (uint8_t)(((uint16_t)v * (uint16_t)s) >> 8);
}

static uint8_t tri_wave(uint8_t p)
{
	/* 0..127 rises 0..254, 128..255 falls 254..0 */
	return (p < 128) ? (uint8_t)(p << 1) : (uint8_t)((255u - p) << 1);
}

static void fill_solid(uint8_t *buf, uint8_t r, uint8_t g, uint8_t b)
{
	for (uint8_t i = 0; i < NUM_LEDS; i++) {
		set_px(buf, i, r, g, b);
	}
}

static void fill_sequential(uint8_t *buf, uint8_t lit_count, uint8_t reverse,
                            uint8_t r, uint8_t g, uint8_t b)
{
	for (uint8_t i = 0; i < NUM_LEDS; i++) {
		uint8_t pos = reverse ? (uint8_t)(NUM_LEDS - 1 - i) : i;
		if (i < lit_count) {
			set_px(buf, pos, r, g, b);
		} else {
			set_px(buf, pos, 0, 0, 0);
		}
	}
}

/* Compute per-LED brightness (0..255) for always-on RUNNING effects */
uint8_t led_run_level(uint8_t run_fx, uint8_t idx, uint8_t run_phase)
{
	switch (run_fx) {
	case RUN_FX_BREATHE: {
		/* Soft always-on warm breath: 22%..100% */
		uint8_t t = tri_wave(run_phase);
		return (uint8_t)(56u + (((uint16_t)t * 199u) >> 8));
	}
	case RUN_FX_KNIGHT: {
		/* Ping-pong scanner 0..10..0 with faint ambient bed */
		uint8_t step = (uint8_t)(((uint16_t)run_phase * 20u) >> 8);
		uint8_t head = (step < NUM_LEDS) ? step : (uint8_t)(20u - step);
		uint8_t dist = (idx > head) ? (uint8_t)(idx - head) : (uint8_t)(head - idx);
		if (dist == 0) return 255;
		if (dist == 1) return 125;
		if (dist == 2) return 55;
		return 26; /* subtle always-on warm glow */
	}
	case RUN_FX_WAVE: {
		/* Flowing travelling wave across strip */
		uint8_t p = (uint8_t)(run_phase + (uint8_t)(idx * 23u));
		uint8_t t = tri_wave(p);
		return (uint8_t)(48u + (((uint16_t)t * 207u) >> 8));
	}
	case RUN_FX_CENTER: {
		/* Pulse expanding outward from center LED (5) to ends (0, 10) */
		uint8_t center = NUM_LEDS / 2;
		uint8_t d = (idx > center) ? (uint8_t)(idx - center) : (uint8_t)(center - idx);
		uint8_t head = (uint8_t)(((uint16_t)run_phase * 8u) >> 8); /* 0..7 */
		if (d == head) return 255;
		if (head > 0 && d == (uint8_t)(head - 1)) return 110;
		if (head > 1 && d == (uint8_t)(head - 2)) return 48;
		return 28;
	}
	case RUN_FX_SOLID:
	default:
		return 255;
	}
}

static void fill_running(uint8_t *buf, uint8_t is_left, uint8_t run_fx, uint8_t run_phase)
{
	for (uint8_t i = 0; i < NUM_LEDS; i++) {
		/* Mirror Knight and Wave symmetrically on Left strip for a balanced car look */
		uint8_t sample_idx = (is_left && (run_fx == RUN_FX_WAVE || run_fx == RUN_FX_KNIGHT))
		                     ? (uint8_t)(NUM_LEDS - 1 - i) : i;
		uint8_t lvl = led_run_level(run_fx, sample_idx, run_phase);
		uint8_t r = scale8(RUN_R, lvl);
		uint8_t g = scale8(RUN_G, lvl);
		uint8_t b = scale8(RUN_B, lvl);
		set_px(buf, i, r, g, b);
	}
}

static void render_strip(uint8_t is_left, uint8_t brake, uint8_t reverse,
                         uint8_t hazard, uint8_t ind_side, uint8_t blink_on,
                         uint8_t ind_lit_count, uint8_t run_fx, uint8_t run_phase)
{
	uint8_t this_ind = is_left ? IND_LEFT : IND_RIGHT;

	if (hazard) {
		if (blink_on) {
			fill_solid(strip_buf, HAZARD_R, HAZARD_G, HAZARD_B);
		} else {
			fill_solid(strip_buf, 0, 0, 0);
		}
	} else if (ind_side == this_ind) {
		fill_sequential(strip_buf, ind_lit_count, is_left, IND_R, IND_G, IND_B);
	} else if (brake) {
		fill_solid(strip_buf, BRAKE_R, BRAKE_G, BRAKE_B);
	} else if (reverse) {
		fill_solid(strip_buf, REV_R, REV_G, REV_B);
	} else if (ind_side != IND_OFF) {
		/* When indicating without brake/reverse, keep opposite strip off for clarity */
		fill_solid(strip_buf, 0, 0, 0);
	} else {
		/* Always-on RUNNING ambient effect */
		fill_running(strip_buf, is_left, run_fx, run_phase);
	}
}

void led_init(void)
{
	RCC->APB2PCENR |= RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOD;

	/* Configure PD0, PA2, PA1 as push-pull outputs, LOW */
	GPIOD->CFGLR &= ~(0xFu << (4 * STRIP_LEFT_PIN));
	GPIOD->CFGLR |= (GPIO_Speed_2MHz | GPIO_CNF_OUT_PP) << (4 * STRIP_LEFT_PIN);
	GPIOD->BSHR = (1u << (16 + STRIP_LEFT_PIN));

	GPIOA->CFGLR &= ~((0xFu << (4 * STRIP_RIGHT_PIN)) | (0xFu << (4 * UNDERLIGHT_PIN)));
	GPIOA->CFGLR |= ((GPIO_Speed_2MHz | GPIO_CNF_OUT_PP) << (4 * STRIP_RIGHT_PIN)) |
	                ((GPIO_Speed_2MHz | GPIO_CNF_OUT_PP) << (4 * UNDERLIGHT_PIN));
	GPIOA->BSHR = (1u << (16 + STRIP_RIGHT_PIN)) | (1u << (16 + UNDERLIGHT_PIN));

	fill_solid(strip_buf, 0, 0, 0);
	set_px(under_buf, 0, 0, 0, 0);
	WS2812BSimpleSend(STRIP_LEFT_PORT, STRIP_LEFT_PIN, strip_buf, sizeof(strip_buf));
	WS2812BSimpleSend(STRIP_RIGHT_PORT, STRIP_RIGHT_PIN, strip_buf, sizeof(strip_buf));
	WS2812BSimpleSend(UNDERLIGHT_PORT, UNDERLIGHT_PIN, under_buf, sizeof(under_buf));
}

/* Car-style warm startup welcome sweep (runs alongside splash) */
void led_welcome(void)
{
	for (uint8_t step = 0; step < 26; step++) {
		uint8_t p = (uint8_t)((step * 255u) / 25u);
		fill_running(strip_buf, 1, RUN_FX_CENTER, p);
		WS2812BSimpleSend(STRIP_LEFT_PORT, STRIP_LEFT_PIN, strip_buf, sizeof(strip_buf));

		fill_running(strip_buf, 0, RUN_FX_CENTER, p);
		WS2812BSimpleSend(STRIP_RIGHT_PORT, STRIP_RIGHT_PIN, strip_buf, sizeof(strip_buf));

		uint8_t lvl = led_run_level(RUN_FX_BREATHE, 0, p);
		set_px(under_buf, 0, scale8(RUN_R / 2, lvl), scale8(RUN_G / 2, lvl), scale8(RUN_B / 2, lvl));
		WS2812BSimpleSend(UNDERLIGHT_PORT, UNDERLIGHT_PIN, under_buf, sizeof(under_buf));

		Delay_Ms(35);
	}
}

void led_update(uint8_t brake, uint8_t reverse, uint8_t hazard,
                uint8_t ind_side, uint8_t blink_on, uint8_t ind_lit_count,
                uint8_t run_fx, uint8_t run_phase)
{
	/* Left strip (PD0) */
	render_strip(1, brake, reverse, hazard, ind_side, blink_on, ind_lit_count, run_fx, run_phase);
	WS2812BSimpleSend(STRIP_LEFT_PORT, STRIP_LEFT_PIN, strip_buf, sizeof(strip_buf));

	/* Right strip (PA2) */
	render_strip(0, brake, reverse, hazard, ind_side, blink_on, ind_lit_count, run_fx, run_phase);
	WS2812BSimpleSend(STRIP_RIGHT_PORT, STRIP_RIGHT_PIN, strip_buf, sizeof(strip_buf));

	/* Single underlight LED (PA1) mirrors active mode */
	if (hazard) {
		if (blink_on) {
			set_px(under_buf, 0, HAZARD_R / 2, HAZARD_G / 2, HAZARD_B / 2);
		} else {
			set_px(under_buf, 0, 0, 0, 0);
		}
	} else if (brake) {
		set_px(under_buf, 0, BRAKE_R / 2, 0, 0);
	} else if (reverse) {
		set_px(under_buf, 0, REV_R / 2, REV_G / 2, REV_B / 2);
	} else if (ind_side != IND_OFF) {
		if (ind_lit_count > 0) {
			set_px(under_buf, 0, IND_R / 2, IND_G / 2, IND_B / 2);
		} else {
			set_px(under_buf, 0, 0, 0, 0);
		}
	} else {
		uint8_t lvl = (run_fx == RUN_FX_SOLID) ? 255 : led_run_level(RUN_FX_BREATHE, 0, run_phase);
		set_px(under_buf, 0, scale8(RUN_R / 2, lvl), scale8(RUN_G / 2, lvl), scale8(RUN_B / 2, lvl));
	}
	WS2812BSimpleSend(UNDERLIGHT_PORT, UNDERLIGHT_PIN, under_buf, sizeof(under_buf));
}
