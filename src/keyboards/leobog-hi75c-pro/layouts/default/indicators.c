// Per-key RGB for the Leobog Hi75C Pro.
//
// Topology (docs/keyboards/leobog-hi75c-pro.md): each subframe pulls one key column LOW
// (the LED cathodes) and loads the 18 PWM anode channels on P1/P2/P3, one per LED row and
// colour. The PWM scheme is the eyooso-z11's (same arrangement): channels in PWM_SS mode,
// DUTY1 = period, on-time = period - DUTY2.
//
// The Timer2 ISR only copies one column of the frame buffer into the PWM duties and moves
// the cathode. Everything else (effects, indicators, settings) runs in the main loop from
// indicators_render().

#include "indicators.h"
#include "kbdef.h"
#include "gpio.h"
#include "pwm.h"
#include "settings.h"
#include "tick.h"
#include "keyboard.h"
#include "led_effect.h"
#include "user_matrix.h"
#include "rgb.h"
#include <string.h>

#include LED_GEOMETRY_HEADER
_Static_assert(LED_GEOMETRY_ROWS == LED_ROWS && LED_GEOMETRY_COLS == LED_COLS, "generated LED geometry size does not match the LED matrix");

#define PWM_PERD    0x0400u
#define LED_DUTY(v) (uint16_t)(PWM_PERD - ((uint16_t)(uint8_t)(v) << 2))

#define LED_BRIGHTNESS_DEFAULT 160
#define LED_BRIGHTNESS_STEP    32
#define LED_SPEED_DEFAULT      4
#define LED_SPEED_MIN          1
#define LED_SPEED_MAX          16

#define INDICATOR_LEVEL 255 // full: Caps/Scroll Lock, battery, link key and the knob's confirm flashes

// The effect clock: one step per this many subframes (~38 ms at 400 us each, plus scans).
#define ANIM_SUBFRAMES 96

// Knob confirm flash, in effect steps (~0.4 s).
#define FLASH_STEPS 10

// Bits of flash_mask: which rail of the (5, 6) slot to light.
#define FLASH_BLUE  0x01                                   // R rail: effect changed
#define FLASH_GREEN 0x02                                   // G rail: brightness changed
#define FLASH_RED   0x04                                   // B rail: speed changed
#define FLASH_ALL   (FLASH_BLUE | FLASH_GREEN | FLASH_RED) // colour changed

extern uint8_t matrix[MATRIX_COLS]; // matrix.c: bit r of matrix[c] set while (r, c) is pressed

static uint8_t led_fb[LED_COLS][LED_ROWS][3];

// Boost subframes: column `boost_col[i]` again, with only its row-5 LEDs (boost_fb[i & 1]).
// Caps/Scroll/battery and the knob flash LEDs get three times a column's on-time.
_Static_assert(LED_BOOST_SUBFRAMES == 4, "boost_col lists four subframes");
static const __code uint8_t boost_col[LED_BOOST_SUBFRAMES] = {LED_IND_COL, LED_KNOB_FLASH_COL, LED_IND_COL, LED_KNOB_FLASH_COL};
static uint8_t              boost_fb[2][LED_ROWS][3]; // rows 0-4 stay dark
static uint8_t              heat[LED_COLS][LED_ROWS]; // reactive: 255 on press, fading to 0

static uint8_t          led_col;        // ISR: the column lit this subframe
static volatile uint8_t anim_subframes; // ISR counts, the main loop drains

static uint16_t anim_acc;
static uint8_t  led_phase;
static uint8_t  flash_steps;
static uint8_t  flash_mask;
static uint8_t  last_led_state;
static uint8_t  blink_steps; // effect steps, for the link key's blink
static uint8_t  link_ind;    // kb_link_indicator()
static bool     link_lit;    // the link key is on in this blink phase
static bool     win_locked;  // kb_win_locked()
static uint8_t  bat_ind;     // kb_battery_indicator()
static bool     bat_lit;
static bool     render_dirty;

// ---------------------------------------------------------------- PWM

static void load_anodes(__xdata uint8_t (*col)[3])
{
    // Colour index 0/1/2 = R/G/B per row, in the stock frame buffer's channel order (0x7108).
    SET_PWM_DUTY_2(PWM20, LED_DUTY(col[0][0]));
    SET_PWM_DUTY_2(PWM21, LED_DUTY(col[0][1]));
    SET_PWM_DUTY_2(PWM22, LED_DUTY(col[0][2]));
    SET_PWM_DUTY_2(PWM23, LED_DUTY(col[1][0]));
    SET_PWM_DUTY_2(PWM24, LED_DUTY(col[1][1]));
    SET_PWM_DUTY_2(PWM25, LED_DUTY(col[1][2]));
    SET_PWM_DUTY_2(PWM10, LED_DUTY(col[2][0]));
    SET_PWM_DUTY_2(PWM11, LED_DUTY(col[2][1]));
    SET_PWM_DUTY_2(PWM12, LED_DUTY(col[2][2]));
    SET_PWM_DUTY_2(PWM13, LED_DUTY(col[3][0]));
    SET_PWM_DUTY_2(PWM14, LED_DUTY(col[3][1]));
    SET_PWM_DUTY_2(PWM15, LED_DUTY(col[3][2]));
    SET_PWM_DUTY_2(PWM03, LED_DUTY(col[4][0]));
    SET_PWM_DUTY_2(PWM04, LED_DUTY(col[4][1]));
    SET_PWM_DUTY_2(PWM05, LED_DUTY(col[4][2]));
    SET_PWM_DUTY_2(PWM00, LED_DUTY(col[5][0]));
    SET_PWM_DUTY_2(PWM01, LED_DUTY(col[5][1]));
    SET_PWM_DUTY_2(PWM02, LED_DUTY(col[5][2]));
}

void indicators_pwm_enable()
{
    PWM00CON = (uint8_t)(PWM_MODE_ENABLE | PWM_SS | PWM_CLK_DIV_4);
    PWM01CON = PWM_SS;
    PWM02CON = PWM_SS;
    PWM03CON = PWM_SS;
    PWM04CON = PWM_SS;
    PWM05CON = PWM_SS;

    PWM10CON = (uint8_t)(PWM_MODE_ENABLE | PWM_SS | PWM_CLK_DIV_4);
    PWM11CON = PWM_SS;
    PWM12CON = PWM_SS;
    PWM13CON = PWM_SS;
    PWM14CON = PWM_SS;
    PWM15CON = PWM_SS;

    PWM20CON = (uint8_t)(PWM_MODE_ENABLE | PWM_SS | PWM_CLK_DIV_4);
    PWM21CON = PWM_SS;
    PWM22CON = PWM_SS;
    PWM23CON = PWM_SS;
    PWM24CON = PWM_SS;
    PWM25CON = PWM_SS;
}

// Parked, the anodes fall back to their GPIO latches, which user_init leaves LOW.
void indicators_pwm_disable()
{
    PWM00CON = PWM_CON_PARKED;
    PWM01CON = PWM_CON_OFF;
    PWM02CON = PWM_CON_OFF;
    PWM03CON = PWM_CON_OFF;
    PWM04CON = PWM_CON_OFF;
    PWM05CON = PWM_CON_OFF;

    PWM10CON = PWM_CON_PARKED;
    PWM11CON = PWM_CON_OFF;
    PWM12CON = PWM_CON_OFF;
    PWM13CON = PWM_CON_OFF;
    PWM14CON = PWM_CON_OFF;
    PWM15CON = PWM_CON_OFF;

    PWM20CON = PWM_CON_PARKED;
    PWM21CON = PWM_CON_OFF;
    PWM22CON = PWM_CON_OFF;
    PWM23CON = PWM_CON_OFF;
    PWM24CON = PWM_CON_OFF;
    PWM25CON = PWM_CON_OFF;
}

// The ~5 ms flash erase runs with interrupts off: stop the scan and leave every LED dark
// rather than one column stuck on.
void settings_save_pre(void)
{
    tick_pause();
    user_matrix_sinks_off();
    indicators_pwm_disable();
}

void settings_save_post(void)
{
    indicators_pwm_enable();
    tick_resume();
}

// ---------------------------------------------------------------- ISR side

void indicators_pre_update()
{
    user_matrix_sinks_off();
    indicators_pwm_disable();
}

bool indicators_update_step(keyboard_state_t *keyboard, uint8_t current_step)
{
    (void)keyboard;
    (void)current_step;

    kb_subframe_tick(); // knob sampling and the radio time base

    if (led_col < LED_COLS) {
        load_anodes(led_fb[led_col]);
        user_matrix_col_select(led_col);
    } else {
        const uint8_t b = (uint8_t)(led_col - LED_COLS);
        load_anodes(boost_fb[b & 1]);
        user_matrix_col_select(boost_col[b]);
    }

    if (anim_subframes != 0xFF) {
        anim_subframes++;
    }

    if (++led_col >= LED_COLS + LED_BOOST_SUBFRAMES) {
        led_col = 0;
        return true;
    }
    return false;
}

void indicators_post_update()
{
    indicators_pwm_enable();
}

// ---------------------------------------------------------------- settings

void indicators_apply_defaults()
{
    user_settings.led_effect     = HI_FX_RADIAL;
    user_settings.led_brightness = LED_BRIGHTNESS_DEFAULT;
    user_settings.led_speed      = LED_SPEED_DEFAULT;
    user_settings.led_color      = 0;
}

void indicators_validate_settings()
{
    if (user_settings.led_effect >= HI_FX_COUNT) {
        user_settings.led_effect = HI_FX_RADIAL;
    }
    if (user_settings.led_speed < LED_SPEED_MIN || user_settings.led_speed > LED_SPEED_MAX) {
        user_settings.led_speed = LED_SPEED_DEFAULT;
    }
    if (user_settings.led_color > HI_COLOR_WHITE) {
        user_settings.led_color = 0;
    }
}

static void changed(uint8_t flash)
{
    flash_mask   = flash;
    flash_steps  = FLASH_STEPS;
    render_dirty = true;
    settings_mark_dirty();
}

void indicators_factory_reset(void)
{
    indicators_apply_defaults();
    changed(FLASH_ALL);
    flash_steps = 3 * FLASH_STEPS; // longer than a knob change
}

void rgb_next_effect(void)
{
    if (++user_settings.led_effect >= HI_FX_COUNT) {
        user_settings.led_effect = 0;
    }
    memset(heat, 0, sizeof(heat));
    changed(FLASH_BLUE);
}

void rgb_brightness_up(void)
{
    if (user_settings.led_brightness > (uint8_t)(255 - LED_BRIGHTNESS_STEP)) {
        user_settings.led_brightness = 255;
    } else {
        user_settings.led_brightness = (uint8_t)(user_settings.led_brightness + LED_BRIGHTNESS_STEP);
    }
    changed(FLASH_GREEN);
}

void rgb_brightness_down(void)
{
    if (user_settings.led_brightness < LED_BRIGHTNESS_STEP) {
        user_settings.led_brightness = 0;
    } else {
        user_settings.led_brightness = (uint8_t)(user_settings.led_brightness - LED_BRIGHTNESS_STEP);
    }
    changed(FLASH_GREEN);
}

void rgb_speed_up(void)
{
    if (user_settings.led_speed < LED_SPEED_MAX) {
        user_settings.led_speed++;
    }
    changed(FLASH_RED);
}

void rgb_speed_down(void)
{
    if (user_settings.led_speed > LED_SPEED_MIN) {
        user_settings.led_speed--;
    }
    changed(FLASH_RED);
}

void rgb_next_color(void)
{
    if (++user_settings.led_color > HI_COLOR_WHITE) {
        user_settings.led_color = 0;
    }
    changed(FLASH_ALL);
}

// ---------------------------------------------------------------- main-loop side

void indicators_init()
{
    memset(led_fb, 0, sizeof(led_fb));
    memset(heat, 0, sizeof(heat));
    led_col        = 0;
    anim_subframes = 0;
    anim_acc       = 0;
    led_phase      = 0;
    flash_steps    = 0;
    last_led_state = 0;
    render_dirty   = true;

    PWM0PERDH = (uint8_t)(PWM_PERD >> 8);
    PWM0PERDL = (uint8_t)PWM_PERD;
    PWM1PERDH = (uint8_t)(PWM_PERD >> 8);
    PWM1PERDL = (uint8_t)PWM_PERD;
    PWM2PERDH = (uint8_t)(PWM_PERD >> 8);
    PWM2PERDL = (uint8_t)PWM_PERD;

    // DUTY1 = period on every channel; DUTY2 = period is dark.
    SET_PWM_DUTY(PWM00, PWM_PERD, PWM_PERD);
    SET_PWM_DUTY(PWM01, PWM_PERD, PWM_PERD);
    SET_PWM_DUTY(PWM02, PWM_PERD, PWM_PERD);
    SET_PWM_DUTY(PWM03, PWM_PERD, PWM_PERD);
    SET_PWM_DUTY(PWM04, PWM_PERD, PWM_PERD);
    SET_PWM_DUTY(PWM05, PWM_PERD, PWM_PERD);
    SET_PWM_DUTY(PWM10, PWM_PERD, PWM_PERD);
    SET_PWM_DUTY(PWM11, PWM_PERD, PWM_PERD);
    SET_PWM_DUTY(PWM12, PWM_PERD, PWM_PERD);
    SET_PWM_DUTY(PWM13, PWM_PERD, PWM_PERD);
    SET_PWM_DUTY(PWM14, PWM_PERD, PWM_PERD);
    SET_PWM_DUTY(PWM15, PWM_PERD, PWM_PERD);
    SET_PWM_DUTY(PWM20, PWM_PERD, PWM_PERD);
    SET_PWM_DUTY(PWM21, PWM_PERD, PWM_PERD);
    SET_PWM_DUTY(PWM22, PWM_PERD, PWM_PERD);
    SET_PWM_DUTY(PWM23, PWM_PERD, PWM_PERD);
    SET_PWM_DUTY(PWM24, PWM_PERD, PWM_PERD);
    SET_PWM_DUTY(PWM25, PWM_PERD, PWM_PERD);
}

void indicators_start()
{
    indicators_pwm_enable();
}

static uint8_t scale(uint8_t v, uint8_t by)
{
    return (uint8_t)(((uint16_t)v * by) >> 8);
}

// The solid/reactive colour at full scale, then scaled by brightness.
static void base_color(uint8_t out[3])
{
    if (user_settings.led_color >= HI_COLOR_WHITE) {
        out[0] = out[1] = out[2] = 255;
    } else {
        led_color_wheel((uint8_t)(user_settings.led_color * (256 / HI_COLOR_STEPS)), out);
    }
    out[0] = scale(out[0], user_settings.led_brightness);
    out[1] = scale(out[1], user_settings.led_brightness);
    out[2] = scale(out[2], user_settings.led_brightness);
}

static void anim_step(void)
{
    led_phase = (uint8_t)(led_phase + user_settings.led_speed);

    if (user_settings.led_effect == HI_FX_REACTIVE) {
        const uint8_t fade = (uint8_t)(user_settings.led_speed << 2);
        for (uint8_t c = 0; c < LED_COLS; c++) {
            for (uint8_t r = 0; r < LED_ROWS; r++) {
                heat[c][r] = (heat[c][r] > fade) ? (uint8_t)(heat[c][r] - fade) : 0;
            }
        }
    }

    if (flash_steps && --flash_steps == 0) {
        render_dirty = true; // the confirm flash just ended
    }
    blink_steps++;
}

// Link key: fast blink while pairing, slow while reconnecting, solid for a moment once
// connected. The battery LED uses the same patterns. Steps are ~38 ms.
static bool link_key_on(uint8_t ind)
{
    switch (LINK_IND_PATTERN(ind)) {
        case LINK_IND_FAST:
            return (blink_steps & 0x04) != 0; // ~150 ms on, ~150 ms off
        case LINK_IND_SLOW:
            return (blink_steps & 0x10) != 0; // ~0.6 s on, ~0.6 s off
        case LINK_IND_SOLID:
            return true;
        default:
            return false;
    }
}

// Each LED's final value is computed first and stored once: the ISR reads led_fb at any
// moment, so a slot must never pass through an intermediate value on its way there (an
// indicator slot briefly holding an effect colour shows up as flicker).
static void render_frame(void)
{
    const uint8_t fx  = user_settings.led_effect;
    const uint8_t bri = user_settings.led_brightness;

    uint8_t base[3];
    base_color(base);

    // The keyless slots on row 5 carry single-colour LEDs that no effect touches.
    const bool    flash_on = flash_steps != 0;
    const uint8_t ind_r    = (last_led_state & (1 << 1)) ? INDICATOR_LEVEL : 0; // Caps Lock
    const uint8_t ind_g    = (last_led_state & (1 << 2)) ? INDICATOR_LEVEL : 0; // Scroll Lock
    const uint8_t flash_r  = (flash_on && (flash_mask & FLASH_BLUE)) ? INDICATOR_LEVEL : 0;
    const uint8_t flash_g  = (flash_on && (flash_mask & FLASH_GREEN)) ? INDICATOR_LEVEL : 0;
    const uint8_t flash_b  = (flash_on && (flash_mask & FLASH_RED)) ? INDICATOR_LEVEL : 0;
    const uint8_t knob_r   = (fx == HI_FX_OFF) ? 0 : bri; // purple, follows the backlight
    const uint8_t link_col = LINK_IND_PATTERN(link_ind) ? LINK_IND_COL(link_ind) : 0xFF;
    const bool    link_bt  = (link_ind & LINK_IND_BT) != 0;

    for (uint8_t c = 0; c < LED_COLS; c++) {
        for (uint8_t r = 0; r < LED_ROWS; r++) {
            uint8_t v[3];

            if (r == LED_IND_ROW && c == LED_IND_COL) {
                v[0] = ind_r;
                v[1] = ind_g;
                v[2] = bat_lit ? INDICATOR_LEVEL : 0; // battery
            } else if (r == LED_IND_ROW && c == LED_KNOB_FLASH_COL) {
                v[0] = flash_r;
                v[1] = flash_g;
                v[2] = flash_b;
            } else if (r == LED_IND_ROW && c == LED_KNOB_MAIN_COL) {
                v[0] = knob_r;
                v[1] = 0;
                v[2] = 0;
            } else if (r == WINLOCK_ROW && c == WINLOCK_COL && win_locked) {
                // Win lock: the LWin key red
                v[0] = INDICATOR_LEVEL;
                v[1] = 0;
                v[2] = 0;
            } else if (r == LINK_IND_ROW && c == link_col) {
                // blue for a Bluetooth slot, green for 2.4G; dark between blinks
                v[0] = 0;
                v[1] = (link_lit && !link_bt) ? INDICATOR_LEVEL : 0;
                v[2] = (link_lit && link_bt) ? INDICATOR_LEVEL : 0;
            } else {
                switch (fx) {
                    case HI_FX_RADIAL:
                    case HI_FX_HORIZONTAL:
                    case HI_FX_VERTICAL:
                        led_effect_rgb((led_effect_t)fx, r, c, led_phase, bri, v);
                        break;
                    case HI_FX_SOLID:
                        v[0] = base[0];
                        v[1] = base[1];
                        v[2] = base[2];
                        break;
                    case HI_FX_REACTIVE: {
                        const uint8_t h = heat[c][r];
                        v[0]            = scale(base[0], h);
                        v[1]            = scale(base[1], h);
                        v[2]            = scale(base[2], h);
                        break;
                    }
                    default:
                        v[0] = v[1] = v[2] = 0;
                        break;
                }
            }

            __xdata uint8_t *px = led_fb[c][r];
            px[0]               = v[0];
            px[1]               = v[1];
            px[2]               = v[2];

            if (r == LED_IND_ROW && (c == LED_IND_COL || c == LED_KNOB_FLASH_COL)) {
                px    = boost_fb[c == LED_IND_COL ? 0 : 1][r];
                px[0] = v[0];
                px[1] = v[1];
                px[2] = v[2];
            }
        }
    }
}

void indicators_render()
{
    uint8_t subframes;
    __critical
    {
        subframes      = anim_subframes;
        anim_subframes = 0;
    }

    anim_acc += subframes;
    while (anim_acc >= ANIM_SUBFRAMES) {
        anim_acc -= ANIM_SUBFRAMES;
        anim_step();
        if (user_settings.led_effect != HI_FX_SOLID && user_settings.led_effect != HI_FX_OFF) {
            render_dirty = true;
        }
    }

    if (user_settings.led_effect == HI_FX_REACTIVE) {
        for (uint8_t c = 0; c < LED_COLS; c++) {
            const uint8_t pressed = matrix[c];
            if (!pressed) {
                continue;
            }
            for (uint8_t r = 0; r < LED_ROWS; r++) {
                if (pressed & (uint8_t)(1u << r)) {
                    heat[c][r]   = 255;
                    render_dirty = true;
                }
            }
        }
    }

    const uint8_t ind = kb_link_indicator();
    const bool    lit = link_key_on(ind);
    if (ind != link_ind || lit != link_lit) {
        link_ind     = ind;
        link_lit     = lit;
        render_dirty = true;
    }

    if (kb_win_locked() != win_locked) {
        win_locked   = !win_locked;
        render_dirty = true;
    }

    const uint8_t bind = kb_battery_indicator();
    const bool    blit = link_key_on(bind);
    if (bind != bat_ind || blit != bat_lit) {
        bat_ind      = bind;
        bat_lit      = blit;
        render_dirty = true;
    }

    const uint8_t led_state = keyboard_state.led_state;
    if (led_state != last_led_state) {
        last_led_state = led_state;
        render_dirty   = true;
    }

    if (!render_dirty) {
        return;
    }
    render_dirty = false;
    render_frame();
}
