#include "ch32fun.h"
#include "led.h"
#include "oled.h"

/* Pin definitions matching reference pinout */
#define ENC_CLK_PIN         2   /* PD2 */
#define ENC_DT_PIN          3   /* PD3 */
#define ENC_SW_PIN          3   /* PC3 (active-low) */
#define BUZZER_PIN          4   /* PC4 */

/* Timing constants (ms) */
#define BTN_DEBOUNCE_MS     25
#define BTN_DOUBLE_MS       280 /* max gap after first release for double press */
#define BTN_LONG_PRESS_MS   600
#define HAZARD_HALF_MS      350 /* 350 ms ON / 350 ms OFF yellow warning flash */
#define IND_STEP_MS         40  /* 11 * 40 ms = 440 ms sequential wipe */
#define IND_HOLD_MS         140 /* all lit hold -> 580 ms ON total */
#define IND_CYCLE_MS        780 /* 580 ms ON / 200 ms OFF (~1.3 Hz turn signal) */
#define RUN_FRAME_MS        35  /* ~28 FPS smooth always-on ambient effects */
#define RUN_PHASE_STEP      4   /* 64 frames -> ~2.24 s per effect loop */
#define RUN_FX_HOLD_MS      5000 /* auto-advance always-on effect every ~5 s */

/* Set to 0 to silence buzzer feedback on PC4 */
#define ENABLE_BUZZER       1

/* Drift-free millisecond clock handling 32-bit SysTick wrap (~89.5 s @ 48 MHz) */
static uint32_t last_tick = 0;
static uint32_t tick_rem = 0;
static uint32_t ms_now = 0;

static uint32_t millis_update(void)
{
	uint32_t cur = SysTick->CNT;
	uint32_t elapsed = (cur - last_tick) + tick_rem;
	last_tick = cur;
	const uint32_t ticks_per_ms = FUNCONF_SYSTEM_CORE_CLOCK / 1000u;
	ms_now += elapsed / ticks_per_ms;
	tick_rem = elapsed % ticks_per_ms;
	return ms_now;
}

/* Non-blocking buzzer pulse on PC4 */
static uint32_t buzz_until_ms = 0;

static void buzz_tick(void)
{
#if ENABLE_BUZZER
	GPIOC->BSHR = (1u << BUZZER_PIN);
	Delay_Ms(2);
	GPIOC->BSHR = (1u << (16 + BUZZER_PIN));
#endif
}

static void buzz_ms(uint16_t dur_ms)
{
#if ENABLE_BUZZER
	GPIOC->BSHR = (1u << BUZZER_PIN);
	buzz_until_ms = ms_now + dur_ms;
#else
	(void)dur_ms;
#endif
}

static void buzz_service(uint32_t now)
{
#if ENABLE_BUZZER
	if (buzz_until_ms && (int32_t)(now - buzz_until_ms) >= 0) {
		GPIOC->BSHR = (1u << (16 + BUZZER_PIN));
		buzz_until_ms = 0;
	}
#else
	(void)now;
#endif
}

/* Configure GPIO inputs (encoder + switch) and buzzer output */
static void io_init(void)
{
	RCC->APB2PCENR |= RCC_APB2Periph_GPIOC | RCC_APB2Periph_GPIOD;

	/* PD2 (CLK), PD3 (DT): input with internal pull-up */
	GPIOD->CFGLR &= ~((0xFu << (4 * ENC_CLK_PIN)) | (0xFu << (4 * ENC_DT_PIN)));
	GPIOD->CFGLR |= (GPIO_CNF_IN_PUPD << (4 * ENC_CLK_PIN)) |
	                (GPIO_CNF_IN_PUPD << (4 * ENC_DT_PIN));
	GPIOD->BSHR = (1u << ENC_CLK_PIN) | (1u << ENC_DT_PIN);

	/* PC3 (SW): input with internal pull-up (active-low) */
	GPIOC->CFGLR &= ~(0xFu << (4 * ENC_SW_PIN));
	GPIOC->CFGLR |= (GPIO_CNF_IN_PUPD << (4 * ENC_SW_PIN));
	GPIOC->BSHR = (1u << ENC_SW_PIN);

	/* PC4 (Buzzer): push-pull output, initially LOW */
	GPIOC->CFGLR &= ~(0xFu << (4 * BUZZER_PIN));
	GPIOC->CFGLR |= (GPIO_Speed_2MHz | GPIO_CNF_OUT_PP) << (4 * BUZZER_PIN);
	GPIOC->BSHR = (1u << (16 + BUZZER_PIN));
}

/* Quadrature Gray-code lookup table returning -1, 0, or +1 per transition */
static const int8_t enc_table[16] = {
	 0, -1,  1,  0,
	 1,  0,  0, -1,
	-1,  0,  0,  1,
	 0,  1, -1,  0
};

static uint8_t enc_prev = 0;
static int8_t enc_acc = 0;

static int8_t encoder_poll(void)
{
	uint8_t clk = (GPIOD->INDR >> ENC_CLK_PIN) & 1u;
	uint8_t dt  = (GPIOD->INDR >> ENC_DT_PIN)  & 1u;
	uint8_t cur = (uint8_t)((clk << 1) | dt);

	if (cur != enc_prev) {
		uint8_t idx = (uint8_t)((enc_prev << 2) | cur);
		enc_prev = cur;
		enc_acc = (int8_t)(enc_acc + enc_table[idx]);

		if (cur == 0x03) {
			int8_t step = 0;
			if (enc_acc >= 2) step = 1;       /* CW  -> RIGHT */
			else if (enc_acc <= -2) step = -1; /* CCW -> LEFT  */
			enc_acc = 0;
			return step;
		}
	}
	return 0;
}

/* Button event enum */
#define BTN_NONE    0
#define BTN_SHORT   1
#define BTN_DOUBLE  2
#define BTN_LONG    3

static uint8_t btn_stable = 0;
static uint8_t btn_raw_prev = 0;
static uint8_t btn_long_sent = 0;
static uint8_t btn_pending_single = 0;
static uint32_t btn_change_ms = 0;
static uint32_t btn_press_ms = 0;
static uint32_t btn_first_rel_ms = 0;

static uint8_t button_poll(uint32_t now)
{
	uint8_t raw = ((GPIOC->INDR >> ENC_SW_PIN) & 1u) ? 0u : 1u; /* active-low */

	if (raw != btn_raw_prev) {
		btn_raw_prev = raw;
		btn_change_ms = now;
	}

	if ((now - btn_change_ms) >= BTN_DEBOUNCE_MS && raw != btn_stable) {
		btn_stable = raw;
		if (btn_stable) {
			btn_press_ms = now;
			btn_long_sent = 0;
		} else {
			if (!btn_long_sent) {
				if (btn_pending_single) {
					btn_pending_single = 0;
					return BTN_DOUBLE;
				}
				btn_pending_single = 1;
				btn_first_rel_ms = now;
			}
		}
	}

	/* Long press fires immediately while held (cancels pending single click) */
	if (btn_stable && !btn_long_sent && (now - btn_press_ms) >= BTN_LONG_PRESS_MS) {
		btn_long_sent = 1;
		btn_pending_single = 0;
		return BTN_LONG;
	}

	/* Commit single press once the double-click window expires (and not held) */
	if (btn_pending_single && !btn_stable && (now - btn_first_rel_ms) >= BTN_DOUBLE_MS) {
		btn_pending_single = 0;
		return BTN_SHORT;
	}

	return BTN_NONE;
}

int main(void)
{
	SystemInit();
	io_init();
	led_init();

	last_tick = SysTick->CNT;
	enc_prev = (uint8_t)((((GPIOD->INDR >> ENC_CLK_PIN) & 1u) << 1) |
	                     ((GPIOD->INDR >> ENC_DT_PIN) & 1u));

	oled_init();
	oled_show_splash();
	led_welcome();

	/* Sync millisecond timer after splash welcome animation */
	last_tick = SysTick->CNT;
	tick_rem = 0;

	/* Lighting state (default: all flags 0 -> RUNNING breathing warm light) */
	uint8_t brake = 0;
	uint8_t reverse = 0;
	uint8_t hazard = 0;
	uint8_t ind_side = IND_OFF;
	uint8_t run_fx = RUN_FX_BREATHE;
	uint8_t run_phase = 0;
	uint32_t anim_start_ms = 0;
	uint32_t last_run_ms = 0;
	uint32_t run_fx_start_ms = 0;

	/* Cached frame state to avoid redundant bus writes */
	uint8_t last_brake = 0xFF;
	uint8_t last_rev = 0xFF;
	uint8_t last_hazard = 0xFF;
	uint8_t last_side = 0xFF;
	uint8_t last_blink = 0xFF;
	uint8_t last_lit = 0xFF;
	uint8_t last_run_fx = 0xFF;
	uint8_t last_run_phase = 0xFF;

	for (;;) {
		uint32_t now = millis_update();
		buzz_service(now);

		/* Turn encoder: 3-position indicator stalk (LEFT <-> OFF/RUNNING <-> RIGHT) */
		int8_t dir = encoder_poll();
		if (dir != 0) {
			if (!hazard) {
				uint8_t next = ind_side;
				if (dir < 0) {
					next = (ind_side == IND_RIGHT) ? IND_OFF : IND_LEFT;
				} else {
					next = (ind_side == IND_LEFT) ? IND_OFF : IND_RIGHT;
				}
				if (next != ind_side) {
					ind_side = next;
					anim_start_ms = now;
					buzz_ms(8);
				}
			} else {
				buzz_ms(4);
			}
		}

		/* Button events:
		 *   Short press  -> toggle BRAKE (red)
		 *   Double press -> toggle REVERSE (bright white)
		 *   Long press   -> toggle HAZARD (flashing yellow) */
		uint8_t evt = button_poll(now);
		if (evt == BTN_SHORT) {
			brake = (uint8_t)!brake;
			if (brake) reverse = 0;
			buzz_ms(18);
		} else if (evt == BTN_DOUBLE) {
			reverse = (uint8_t)!reverse;
			if (reverse) brake = 0;
			buzz_ms(32);
		} else if (evt == BTN_LONG) {
			hazard = (uint8_t)!hazard;
			if (hazard) {
				brake = 0;
				reverse = 0;
				ind_side = IND_OFF;
				anim_start_ms = now;
				buzz_ms(55);
			} else {
				buzz_ms(28);
			}
		}

		/* Compute current animation phase */
		uint8_t blink_on = 0;
		uint8_t ind_lit = 0;
		uint8_t running_active = (!hazard && !brake && !reverse && ind_side == IND_OFF);

		if (hazard) {
			uint32_t phase = (now - anim_start_ms) % (HAZARD_HALF_MS * 2u);
			blink_on = (phase < HAZARD_HALF_MS) ? 1u : 0u;
		} else if (ind_side != IND_OFF) {
			uint32_t phase = (now - anim_start_ms) % IND_CYCLE_MS;
			if (phase < (NUM_LEDS * IND_STEP_MS)) {
				ind_lit = (uint8_t)(phase / IND_STEP_MS + 1u);
			} else if (phase < (NUM_LEDS * IND_STEP_MS + IND_HOLD_MS)) {
				ind_lit = NUM_LEDS;
			} else {
				ind_lit = 0;
			}
		} else if (running_active) {
			/* Auto-cycle ambient always-on effects (no triple-press needed) */
			if ((now - run_fx_start_ms) >= RUN_FX_HOLD_MS) {
				run_fx_start_ms = now;
				run_fx = (uint8_t)((run_fx + 1u) % RUN_FX_AUTO_COUNT);
				run_phase = 0;
			}
			if (run_fx != RUN_FX_SOLID && (now - last_run_ms) >= RUN_FRAME_MS) {
				last_run_ms = now;
				run_phase = (uint8_t)(run_phase + RUN_PHASE_STEP);
			}
		}

		/* Update LEDs and OLED only when state or animation frame changes */
		if (brake != last_brake || reverse != last_rev || hazard != last_hazard ||
		    ind_side != last_side || blink_on != last_blink || ind_lit != last_lit ||
		    run_fx != last_run_fx || (running_active && run_phase != last_run_phase)) {

			uint8_t state_changed = (brake != last_brake || reverse != last_rev ||
			                         hazard != last_hazard || ind_side != last_side ||
			                         run_fx != last_run_fx);
			uint8_t arrow_changed = (hazard && blink_on != last_blink) ||
			                        (!hazard && ind_side != IND_OFF &&
			                         ((ind_lit > 0) != (last_lit > 0)));

			/* Crisp relay tick on blink-cycle start */
			if (hazard && blink_on && !last_blink && last_hazard == hazard) {
				buzz_tick();
			} else if (!hazard && ind_side != IND_OFF && ind_lit == 1 &&
			           last_lit == 0 && last_side == ind_side) {
				buzz_tick();
			}

			led_update(brake, reverse, hazard, ind_side, blink_on, ind_lit, run_fx, run_phase);
			oled_draw_dashboard(brake, reverse, hazard, ind_side, blink_on, ind_lit,
			                    run_fx, run_phase,
			                    (uint8_t)(state_changed || arrow_changed));

			last_brake = brake;
			last_rev = reverse;
			last_hazard = hazard;
			last_side = ind_side;
			last_blink = blink_on;
			last_lit = ind_lit;
			last_run_fx = run_fx;
			last_run_phase = run_phase;
		}
	}
}
