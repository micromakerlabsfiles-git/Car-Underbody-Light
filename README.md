# Car Smart Underbody

Interactive WS2812B **car underbody light controller** with a 128×64 I²C OLED status display (SH1106/SSD1306), rotary encoder input, and buzzer feedback, built for the WCH **CH32V003** (`genericCH32V003F4P6`) using [ch32fun](https://github.com/cnlohr/ch32fun) (`ch32v003fun` framework) and PlatformIO.

## Features

- **5 Automotive Lighting Modes** across two synchronized 11-LED WS2812B strips (`PD0` Left, `PA2` Right) plus a single status underlight LED (`PA1`):
  1. **`RUNNING`** (default/idle) — warm glow (`R=160, G=95, B=25`) that auto-cycles every `5 s` through 4 ambient effects (`BREATHE`, `KNIGHT`, `WAVE`, `CENTER`) plus a warm center-out startup welcome sweep (`led_welcome()`)
  2. **`INDICATOR`** — dynamic sequential outward amber sweep (`R=200, G=75, B=0`, `40 ms/LED`, `140 ms` hold, `200 ms` off) on one strip only
  3. **`HAZARD`** — synchronized flashing yellow warning light (`R=200, G=135, B=0`, `350 ms` ON / `350 ms` OFF)
  4. **`BRAKE`** — solid bright red on both strips (`R=200, G=0, B=0`)
  5. **`REVERSE`** — solid bright white on both strips (`R=120, G=120, B=120`)
- **Combined Signal Support**: When `BRAKE` or `REVERSE` is active alongside an indicator, the indicating strip continues sweeping amber while the opposite strip holds solid red (`BRAKE`) or white (`REVERSE`).
- **128×64 I²C OLED Dashboard**:
  - `UNDERBODY` splash screen on startup
  - Header with directional turn arrows and active mode label (`RUN: BREATHE`, `RUN: KNIGHT`, `RUN: WAVE`, `RUN: CENTER`, `IND LEFT`, `IND RIGHT`, `BRAKE`, `REVERSE`, `BRK + LEFT`, `BRK + RIGHT`, `REV + LEFT`, `REV + RIGHT`, `HAZARD`)
  - Real-time `L` / `R` lightbar gauges mirroring `PD0` and `PA2` (including live ambient effect frames) plus a hazard triangle indicator
  - Active mode status pills (`RN`, `IN`, `HZ`, `BK`, `RV`) and bottom control legend (`TRN:IN 1:BK 2:RV H:HZ`)
  - Partial page refresh (`pages 3..4`) during intermediate animation steps to keep encoder input responsive
- **Audio Feedback (`PC4`)**: Short buzzer clicks on turn/press/long-press and crisp `2 ms` relay ticks at the start of each indicator or hazard blink cycle.
- **Compact Footprint**: `1112 / 2048` bytes RAM (`54.3%`) and `6880 / 16384` bytes Flash (`42.0%`), sharing a single 33-byte `GRB` strip buffer.

## Hardware & Pinout

| Peripheral | Signal | MCU Pin | Notes |
| --- | --- | --- | --- |
| WS2812B Strip 1 — Left (11 LEDs) | Data In | `PD0` | `GRB` byte order |
| WS2812B Strip 2 — Right (11 LEDs) | Data In | `PA2` | `GRB` byte order |
| Under Light WS2812B (1 LED) | Data In | `PA1` | Mirrors active mode at half brightness |
| OLED Display (`I2C1`) | `SDA` | `PC1` | Address `0x3C`, 400 kHz fast mode (`AF_OD`) |
| OLED Display (`I2C1`) | `SCL` | `PC2` | Open-drain alternate function |
| Rotary Encoder | `CLK` | `PD2` | Input with internal pull-up |
| Rotary Encoder | `DT` | `PD3` | Input with internal pull-up |
| Rotary Encoder | `SW` | `PC3` | Active-low button with internal pull-up |
| Buzzer | Signal | `PC4` | Push-pull output (toggleable via `ENABLE_BUZZER`) |

> **Free ADC pins** (for future sensors like current sensing, LDR dusk auto-on, mic sync, or conditioned 12 V car triggers): `PD4`, `PD5`, `PD6`. Do **not** reuse `PD1` (SWIO programmer).

## Controls

| Action | Function | Behavior |
| --- | --- | --- |
| **Idle (startup / all off)** | `RUNNING` | Warm ambient light on both strips and `PA1`, auto-cycling `BREATHE → KNIGHT → WAVE → CENTER` every `5 s` |
| **Turn encoder (`PD2`/`PD3`)** | `INDICATOR` | 3-position stalk (`LEFT ↔ OFF ↔ RIGHT`). Turn CCW for left (`PD0`), CW for right (`PA2`); turn back one click to cancel to `RUNNING`. Opposite strip turns off unless Brake or Reverse is active. |
| **Short press (`PC3`)** | `BRAKE` | Toggles solid bright **red** on both strips. Clears `REVERSE`. |
| **Double press (`PC3`, `< 280 ms`)** | `REVERSE` | Toggles solid bright **white** on both strips. Clears `BRAKE`. |
| **Long press (`PC3`, `≥ 600 ms`)** | `HAZARD` | Triggers immediately while held (release will not toggle `BRAKE`). Toggles flashing **yellow** on both strips and clears `BRAKE`, `REVERSE`, and indicator. |

## Project Structure

- [platformio.ini](platformio.ini) — PlatformIO environment (`genericCH32V003F4P6`, `ch32v003fun`, `upload_protocol = minichlink`)
- [src/funconfig.h](src/funconfig.h) — `ch32fun` clock and SysTick config (`HSI` + `PLL` @ 48 MHz, `FUNCONF_SYSTICK_USE_HCLK=1`, printf disabled)
- [src/main.c](src/main.c) — Wrap-safe millisecond clock, Gray-code quadrature encoder decoder, debounced single/double/long button handler, animation timing, and `PC4` buzzer feedback
- [src/led.h](src/led.h) / [src/led.c](src/led.c) — WS2812B driver (`ws2812b_simple.h`) and mode/color definitions for `PD0`, `PA2`, and `PA1`
- [src/sh1106.h](src/sh1106.h) / [src/sh1106.c](src/sh1106.c) — Native SH1106 `I2C1` driver, 1 KB framebuffer, compact 5×7 font, and drawing primitives
- [src/oled.h](src/oled.h) / [src/oled.c](src/oled.c) — `UNDERBODY` splash screen and live 5-mode status dashboard

## Configuration & Tuning

- **SH1106 vs SSD1306 OLED**: In [src/sh1106.h](src/sh1106.h), `SH1106_COL_OFFSET` defaults to `2`. Change to `0` if your screen is an SSD1306 and appears shifted right by 2 pixels.
- **Colors & Brightness**: Adjust `RUN_*`, `IND_*`, `HAZARD_*`, `BRAKE_*`, and `REV_*` in [src/led.h](src/led.h). Defaults are USB-safe (especially `REVERSE` white at `120` per channel). Raise up to `255` when powering the strips from a dedicated 5 V automotive buck converter.
- **Strip Length**: Update `NUM_LEDS` in [src/led.h](src/led.h) if using a different LED count per strip.
- **Buzzer**: Set `ENABLE_BUZZER` to `0` in [src/main.c](src/main.c) to mute `PC4`.
- **Button & Animation Timing**: Tune `BTN_DOUBLE_MS` (`280`), `BTN_LONG_PRESS_MS` (`600`), `HAZARD_HALF_MS` (`350`), `IND_STEP_MS` (`40`), `IND_HOLD_MS` (`140`), `IND_CYCLE_MS` (`780`), `RUN_FRAME_MS` (`35`), `RUN_PHASE_STEP` (`4`), and `RUN_FX_HOLD_MS` (`5000`) in [src/main.c](src/main.c).
- **Inverted Indicator Direction**: If CW/CCW feels reversed for your mounting, swap the `dir < 0` / `else` branches in `main()` in [src/main.c](src/main.c).

## Automotive Installation Notes

- Power the WS2812B strips from a properly rated **5 V buck converter** (not USB or the MCU pin) and share a common `GND` with the CH32V003.
- For long underbody data wire runs, add a fast **3.3 V → 5 V logic level shifter** (such as a `74AHCT125` buffer) and a `330 Ω`–`470 Ω` series resistor on the strip data line. Do **not** use a standard op-amp on the WS2812B data line — it is too slow for the 800 kHz digital protocol.

## Building & Flashing

Requires [PlatformIO](https://platformio.org/) and a WCH-Link / `minichlink`-compatible programmer.

Build:

```sh
pio run
```

Upload:

```sh
pio run -t upload
```

> `platformio.ini` sets `upload_protocol = minichlink` because the default `wch-link` OpenOCD backend can crash with `Error 3221225477` (`0xC0000005`) on Windows with WCH-LinkE.
