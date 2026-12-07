// LED bring-up driver: fixed test patterns, no effects, no settings.
//
// Topology (docs/keyboards/leobog-hi75c-pro.md): one cathode column is driven LOW per
// subframe (the 15 key columns, then the LED-only P4.6), and 18 PWM channels on P1/P2/P3
// drive the anodes, one per LED row and colour. That is the eyooso-z11's arrangement
// (PWM anodes on P1-P3, GPIO sinks), so its PWM scheme is reused: channels in PWM_SS
// mode, DUTY1 = period, on-time = period - DUTY2.

#include "indicators.h"
#include "kbdef.h"
#include "gpio.h"
#include "pwm.h"
#include "user_matrix.h"
#include "encoder.h"
#include "debug.h"
#include "ledtest.h"
#include <string.h>

// The LED-only P4.6 column is probed here as a 16th column.
#define LEDTEST_COLS (LED_COLS + 1)

#define PWM_PERD    0x0400u
#define LED_DUTY(v) (uint16_t)(PWM_PERD - ((uint16_t)(uint8_t)(v) << 2))

// Kept at half brightness for bring-up: no thermal or supply margin is known yet.
#define TEST_LEVEL 128

extern uint8_t matrix[MATRIX_COLS]; // matrix.c: bit r of matrix[c] set while (r, c) is pressed

static uint8_t led_fb[LEDTEST_COLS][LED_ROWS][3];

static uint8_t          led_col;
static uint8_t          slot_idx;

// The matrix positions with no key (row, col): the knob and indicator LEDs must hang off these.
static const __code uint8_t free_slots[LEDTEST_SLOT_COUNT][2] = {
    {0, 1}, {3, 12}, {4, 12}, {5, 3}, {5, 4}, {5, 6}, {5, 7}, {5, 11},
};
static uint8_t          test_mode;
static volatile uint8_t render_dirty;

static void set_pwm_periods(void)
{
    PWM0PERDH = (uint8_t)(PWM_PERD >> 8);
    PWM0PERDL = (uint8_t)PWM_PERD;
    PWM1PERDH = (uint8_t)(PWM_PERD >> 8);
    PWM1PERDL = (uint8_t)PWM_PERD;
    PWM2PERDH = (uint8_t)(PWM_PERD >> 8);
    PWM2PERDL = (uint8_t)PWM_PERD;
}

// Colour index 0/1/2 per row, in the stock frame buffer's order (0x7108).
static void load_anodes(__xdata uint8_t (*col)[3])
{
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

void indicators_init()
{
    memset(led_fb, 0, sizeof(led_fb));
    led_col      = 0;
    test_mode    = LEDTEST_CH0;
    render_dirty = 1;

    set_pwm_periods();
    // DUTY1 = period for every channel; DUTY2 = period means dark.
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

void ledtest_set_mode(uint8_t mode)
{
    test_mode    = mode;
    slot_idx     = 0;
    render_dirty = 1;
    dprintf("ledtest mode %d\r\n", mode);
}

void ledtest_slot_step(int8_t delta)
{
    if (test_mode != LEDTEST_SLOT) {
        return;
    }
    slot_idx     = (uint8_t)((slot_idx + LEDTEST_SLOT_COUNT + delta) % LEDTEST_SLOT_COUNT);
    render_dirty = 1;
    dprintf("ledtest slot %d: row %d col %d\r\n", slot_idx + 1, free_slots[slot_idx][0], free_slots[slot_idx][1]);
}

void indicators_render()
{
    if (!render_dirty && test_mode != LEDTEST_REACTIVE) {
        return;
    }
    render_dirty = 0;

    for (uint8_t c = 0; c < LEDTEST_COLS; c++) {
        const uint8_t pressed = (c < MATRIX_COLS) ? matrix[c] : 0;
        for (uint8_t r = 0; r < LED_ROWS; r++) {
            uint8_t v0 = 0, v1 = 0, v2 = 0;
            switch (test_mode) {
                case LEDTEST_CH0:
                    v0 = TEST_LEVEL;
                    break;
                case LEDTEST_CH1:
                    v1 = TEST_LEVEL;
                    break;
                case LEDTEST_CH2:
                    v2 = TEST_LEVEL;
                    break;
                case LEDTEST_WHITE:
                    v0 = v1 = v2 = TEST_LEVEL;
                    break;
                case LEDTEST_REACTIVE:
                    if (pressed & (uint8_t)(1u << r)) {
                        v0 = v1 = v2 = TEST_LEVEL;
                    }
                    break;
                case LEDTEST_SLOT:
                    if (r == free_slots[slot_idx][0] && c == free_slots[slot_idx][1]) {
                        v0 = v1 = v2 = TEST_LEVEL;
                    }
                    break;
                case LEDTEST_COL15:
                    if (c == LEDTEST_COLS - 1) {
                        v0 = v1 = v2 = TEST_LEVEL;
                    }
                    break;
                default:
                    break;
            }
            led_fb[c][r][0] = v0;
            led_fb[c][r][1] = v1;
            led_fb[c][r][2] = v2;
        }
    }
}

// The previous subframe's column goes dark and the PWM parks (anodes fall to their LOW
// GPIO latches) before the next column's duties are loaded.
void indicators_pre_update()
{
    user_matrix_sinks_off();
    indicators_pwm_disable();
}

bool indicators_update_step(keyboard_state_t *keyboard, uint8_t current_step)
{
    (void)keyboard;
    (void)current_step;

    encoder_sample(); // the knob needs a faster poll than the main loop gives while it repaints

    load_anodes(led_fb[led_col]);

    if (led_col < MATRIX_COLS) {
        user_matrix_col_select(led_col);
    } else {
        LED_C15 = 0;
    }

    if (++led_col >= LEDTEST_COLS) {
        led_col = 0;
        return true;
    }
    return false;
}

void indicators_post_update()
{
    indicators_pwm_enable();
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
