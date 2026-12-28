#include "oled.h"
#include "sh1106.h"
#include "led.h"

static void draw_turn_arrow_left(int16_t x, int16_t y, uint8_t filled)
{
	for (int16_t i = 0; i < 5; i++) {
		if (filled) {
			sh1106_vline(x + i, y + 4 - i, 1 + 2 * i, 1);
		} else {
			sh1106_pixel(x + i, y + 4 - i, 1);
			sh1106_pixel(x + i, y + 4 + i, 1);
		}
	}
	sh1106_fill_rect(x + 5, y + 2, 5, 5, filled ? 1 : 0);
	if (!filled) {
		sh1106_vline(x + 4, y, 9, 1);
		sh1106_hline(x + 4, y + 2, 6, 1);
		sh1106_hline(x + 4, y + 6, 6, 1);
		sh1106_vline(x + 9, y + 2, 5, 1);
	}
}

static void draw_turn_arrow_right(int16_t x, int16_t y, uint8_t filled)
{
	for (int16_t i = 0; i < 5; i++) {
		if (filled) {
			sh1106_vline(x + 9 - i, y + 4 - i, 1 + 2 * i, 1);
		} else {
			sh1106_pixel(x + 9 - i, y + 4 - i, 1);
			sh1106_pixel(x + 9 - i, y + 4 + i, 1);
		}
	}
	sh1106_fill_rect(x, y + 2, 5, 5, filled ? 1 : 0);
	if (!filled) {
		sh1106_vline(x + 5, y, 9, 1);
		sh1106_hline(x, y + 2, 6, 1);
		sh1106_hline(x, y + 6, 6, 1);
		sh1106_vline(x, y + 2, 5, 1);
	}
}

static void draw_hazard_triangle(int16_t cx, int16_t top_y, uint8_t filled)
{
	for (int16_t r = 0; r < 11; r++) {
		int16_t hw = (r * 6) / 10;
		if (filled) {
			sh1106_hline(cx - hw, top_y + r, hw * 2 + 1, 1);
		} else {
			sh1106_pixel(cx - hw, top_y + r, 1);
			sh1106_pixel(cx + hw, top_y + r, 1);
		}
	}
	sh1106_hline(cx - 6, top_y + 10, 13, 1);
	uint8_t c = filled ? 0 : 1;
	sh1106_vline(cx, top_y + 3, 4, c);
	sh1106_pixel(cx, top_y + 8, c);
}

static void draw_strip_bar(int16_t x, int16_t y, uint8_t lit_count,
                           uint8_t solid, uint8_t from_right)
{
	const int16_t bar_w = 48;
	const int16_t bar_h = 10;
	sh1106_round_rect(x, y, bar_w, bar_h, 1);

	if (solid) {
		sh1106_fill_rect(x + 2, y + 2, bar_w - 4, bar_h - 4, 1);
		return;
	}

	for (uint8_t i = 0; i < NUM_LEDS; i++) {
		if (i < lit_count) {
			uint8_t pos = from_right ? (uint8_t)(NUM_LEDS - 1 - i) : i;
			int16_t sx = x + 2 + (int16_t)(pos * 4);
			sh1106_fill_rect(sx, y + 2, 3, bar_h - 4, 1);
		}
	}
}

/* Mirror live per-LED brightness of the active RUNNING ambient effect */
static void draw_running_bar(int16_t x, int16_t y, uint8_t is_left,
                             uint8_t run_fx, uint8_t run_phase)
{
	const int16_t bar_w = 48;
	const int16_t bar_h = 10;
	sh1106_round_rect(x, y, bar_w, bar_h, 1);

	for (uint8_t i = 0; i < NUM_LEDS; i++) {
		uint8_t sample_idx = (is_left && (run_fx == RUN_FX_WAVE || run_fx == RUN_FX_KNIGHT))
		                     ? (uint8_t)(NUM_LEDS - 1 - i) : i;
		uint8_t lvl = led_run_level(run_fx, sample_idx, run_phase);
		int16_t sx = x + 2 + (int16_t)(i * 4);
		if (lvl >= 180) {
			sh1106_fill_rect(sx, y + 2, 3, 6, 1);
		} else if (lvl >= 100) {
			sh1106_fill_rect(sx, y + 3, 3, 4, 1);
		} else if (lvl >= 45) {
			sh1106_fill_rect(sx, y + 4, 3, 2, 1);
		} else {
			sh1106_pixel(sx + 1, y + 4, 1);
		}
	}
}

static void draw_pill(int16_t x, int16_t y, const char *txt, uint8_t active)
{
	if (active) {
		sh1106_fill_round_rect(x, y, 18, 11, 1);
		sh1106_draw_str(x + 4, y + 2, txt, 0, 1);
	} else {
		sh1106_round_rect(x, y, 18, 11, 1);
		sh1106_draw_str(x + 4, y + 2, txt, 1, 1);
	}
}

static const char *run_fx_name(uint8_t run_fx)
{
	switch (run_fx) {
	case RUN_FX_BREATHE: return "RUN: BREATHE";
	case RUN_FX_KNIGHT:  return "RUN: KNIGHT";
	case RUN_FX_WAVE:    return "RUN: WAVE";
	case RUN_FX_CENTER:  return "RUN: CENTER";
	case RUN_FX_SOLID:
	default:             return "RUN: SOLID";
	}
}

void oled_init(void)
{
	sh1106_init();
}

void oled_show_splash(void)
{
	sh1106_clear(0);
	sh1106_round_rect(2, 2, 124, 60, 1);
	sh1106_draw_str_center(14, "UNDERBODY", 1, 2);
	sh1106_hline(16, 33, 96, 1);
	sh1106_fill_round_rect(18, 39, 38, 6, 1);
	sh1106_fill_round_rect(72, 39, 38, 6, 1);
	sh1106_draw_str_center(50, "5-MODE + FX", 1, 1);
	sh1106_refresh();
}

void oled_draw_dashboard(uint8_t brake, uint8_t reverse, uint8_t hazard,
                         uint8_t ind_side, uint8_t blink_on,
                         uint8_t ind_lit_count, uint8_t run_fx,
                         uint8_t run_phase, uint8_t full_refresh)
{
	sh1106_clear(0);

	/* Header: directional arrows + status title */
	uint8_t show_left  = hazard || (ind_side == IND_LEFT);
	uint8_t show_right = hazard || (ind_side == IND_RIGHT);
	uint8_t fill_left  = (hazard && blink_on) || (ind_side == IND_LEFT && ind_lit_count > 0);
	uint8_t fill_right = (hazard && blink_on) || (ind_side == IND_RIGHT && ind_lit_count > 0);

	if (show_left)  draw_turn_arrow_left(4, 2, fill_left);
	if (show_right) draw_turn_arrow_right(114, 2, fill_right);

	const char *title = run_fx_name(run_fx);
	uint8_t invert_title = 0;

	if (hazard) {
		title = "HAZARD";
		invert_title = blink_on;
	} else if (brake && ind_side == IND_LEFT) {
		title = "BRK + LEFT";
		invert_title = 1;
	} else if (brake && ind_side == IND_RIGHT) {
		title = "BRK + RIGHT";
		invert_title = 1;
	} else if (brake) {
		title = "BRAKE";
		invert_title = 1;
	} else if (reverse && ind_side == IND_LEFT) {
		title = "REV + LEFT";
	} else if (reverse && ind_side == IND_RIGHT) {
		title = "REV + RIGHT";
	} else if (reverse) {
		title = "REVERSE";
	} else if (ind_side == IND_LEFT) {
		title = "IND LEFT";
	} else if (ind_side == IND_RIGHT) {
		title = "IND RIGHT";
	}

	if (invert_title) {
		sh1106_fill_round_rect(22, 1, 84, 11, 1);
		sh1106_draw_str_center(3, title, 0, 1);
	} else {
		sh1106_draw_str_center(3, title, 1, 1);
	}

	sh1106_hline(0, 14, 128, 1);

	/* Strip labels */
	sh1106_draw_str(24, 17, "L", 1, 1);
	sh1106_draw_str(98, 17, "R", 1, 1);

	/* Lightbar visualizer (y = 26..35, fits inside pages 3..4) */
	uint8_t running_active = (!hazard && !brake && !reverse && ind_side == IND_OFF);
	if (hazard) {
		draw_hazard_triangle(64, 25, blink_on);
		draw_strip_bar(4, 26, 0, blink_on ? 1 : 0, 0);
		draw_strip_bar(76, 26, 0, blink_on ? 1 : 0, 0);
	} else if (running_active) {
		sh1106_round_rect(55, 26, 18, 10, 1);
		sh1106_draw_str(58, 28, "RN", 1, 1);
		draw_running_bar(4, 26, 1, run_fx, run_phase);
		draw_running_bar(76, 26, 0, run_fx, run_phase);
	} else {
		if (brake) {
			sh1106_fill_round_rect(55, 26, 18, 10, 1);
			sh1106_draw_str(58, 28, "BK", 0, 1);
		} else if (reverse) {
			sh1106_fill_round_rect(55, 26, 18, 10, 1);
			sh1106_draw_str(58, 28, "RV", 0, 1);
		} else if (ind_side == IND_LEFT) {
			sh1106_round_rect(55, 26, 18, 10, 1);
			sh1106_draw_str(58, 28, "<-", 1, 1);
		} else {
			sh1106_round_rect(55, 26, 18, 10, 1);
			sh1106_draw_str(58, 28, "->", 1, 1);
		}

		uint8_t base_solid = (brake || reverse) ? 1 : 0;

		if (ind_side == IND_LEFT) {
			draw_strip_bar(4, 26, ind_lit_count, 0, 1);
		} else {
			draw_strip_bar(4, 26, 0, base_solid, 0);
		}

		if (ind_side == IND_RIGHT) {
			draw_strip_bar(76, 26, ind_lit_count, 0, 0);
		} else {
			draw_strip_bar(76, 26, 0, base_solid, 0);
		}
	}

	/* 5 mode status pills highlighting active functions */
	draw_pill(10, 40, "RN", running_active);
	draw_pill(32, 40, "IN", (uint8_t)(!hazard && ind_side != IND_OFF));
	draw_pill(54, 40, "HZ", hazard);
	draw_pill(76, 40, "BK", (uint8_t)(!hazard && brake));
	draw_pill(98, 40, "RV", (uint8_t)(!hazard && reverse));

	/* Bottom control legend (21 chars max = 125 px) */
	sh1106_hline(0, 54, 128, 1);
	sh1106_draw_str_center(56, "TRN:IN 1:BK 2:RV H:HZ", 1, 1);

	/* Flush only bar pages (3..4) during animation steps (~6 ms) */
	if (full_refresh) {
		sh1106_refresh();
	} else {
		sh1106_refresh_pages(3, 4);
	}
}
