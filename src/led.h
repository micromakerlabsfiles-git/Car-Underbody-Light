#ifndef _LED_H
#define _LED_H

#include <stdint.h>

/* Reference pinout (CH32V003) */
#define NUM_LEDS            11

#define STRIP_LEFT_PORT     GPIOD
#define STRIP_LEFT_PIN      0       /* PD0 - Strip 1 (Left) */

#define STRIP_RIGHT_PORT    GPIOA
#define STRIP_RIGHT_PIN     2       /* PA2 - Strip 2 (Right) */

#define UNDERLIGHT_PORT     GPIOA
#define UNDERLIGHT_PIN      1       /* PA1 - Single status LED */

/* Indicator stalk position */
#define IND_OFF             0
#define IND_LEFT            1
#define IND_RIGHT           2

/* Always-on RUNNING mode ambient effects (auto-cycled automatically) */
#define RUN_FX_BREATHE      0       /* Smooth breathing warm glow */
#define RUN_FX_KNIGHT       1       /* Bouncing scanner with warm ambient bed */
#define RUN_FX_WAVE         2       /* Travelling brightness wave */
#define RUN_FX_CENTER       3       /* Center-outward pulse */
#define RUN_FX_AUTO_COUNT   4       /* Number of auto-cycled ambient effects */
#define RUN_FX_SOLID        4       /* Optional steady warm glow */

/* Color tuning (0..255). Safe USB-friendly defaults; raise for a car 5V buck. */
#define RUN_R               160     /* 1. Running warm light */
#define RUN_G               95
#define RUN_B               25

#define IND_R               200     /* 2. Indicator amber */
#define IND_G               75
#define IND_B               0

#define HAZARD_R            200     /* 3. Hazard yellow */
#define HAZARD_G            135
#define HAZARD_B            0

#define BRAKE_R             200     /* 4. Brake bright red */
#define BRAKE_G             0
#define BRAKE_B             0

#define REV_R               120     /* 5. Reverse bright white (raise to 200-255 on 5V buck) */
#define REV_G               120
#define REV_B               120

void led_init(void);
void led_welcome(void);
uint8_t led_run_level(uint8_t run_fx, uint8_t idx, uint8_t run_phase);
void led_update(uint8_t brake, uint8_t reverse, uint8_t hazard,
                uint8_t ind_side, uint8_t blink_on, uint8_t ind_lit_count,
                uint8_t run_fx, uint8_t run_phase);

#endif
