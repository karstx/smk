#include "matrix.h"
#include "report.h"
#include "debug.h"
#include "layout.h"
#include "user_layout.h"
#include "kb.h"
#include "user_matrix.h"
#include "kbdef.h"
#include "host.h"
#include "delay.h"
#include "indicators.h"
#include "sleep.h"
#include <stdlib.h>
#include <stdbool.h>

#ifndef MATRIX_SETTLE_US
#    define MATRIX_SETTLE_US 10
#endif

#ifndef MATRIX_RESAMPLE_US
#    define MATRIX_RESAMPLE_US 10
#endif

#ifndef MATRIX_DEBOUNCE_SCANS
#    define MATRIX_DEBOUNCE_SCANS 0
#endif

typedef uint8_t matrix_col_t;

matrix_col_t matrix[MATRIX_COLS];
matrix_col_t matrix_previous[MATRIX_COLS];

volatile bool matrix_updated;

#if MATRIX_DEBOUNCE_SCANS > 0
static matrix_col_t debounce_locked[MATRIX_COLS];
static uint8_t      debounce_left[MATRIX_COLS];
#endif

#ifdef MATRIX_BOARD_SWEEP
// what the board last sampled, 1 for a pressed key; the main loop debounces it so the sweep stays short
static matrix_col_t swept[MATRIX_COLS];
#endif

static volatile bool hold_presses;

uint8_t action_layer;

uint8_t default_layer;

void matrix_init()
{
    action_layer   = 0;
    default_layer  = 0;
    matrix_updated = false;

    for (int i = 0; i < MATRIX_COLS; i++) {
        matrix[i]          = 0;
        matrix_previous[i] = 0;
    }
}

void set_default_layer(uint8_t layer)
{
    default_layer = layer;
}

static uint16_t resolve_keycode(uint16_t base, uint8_t row, uint8_t col)
{
    if (!action_layer) {
        return base;
    }

    const uint16_t overlay = keymaps[action_layer][row][col];
    return (overlay == KC_TRANSPARENT) ? base : overlay;
}

static void send_keycode(uint16_t qcode, bool pressed)
{
    if (IS_MODIFIER_KEYCODE(qcode)) {
        if (pressed) {
            add_mods(MOD_BIT((uint8_t)(qcode & 0xFF)));
        } else {
            del_mods(MOD_BIT((uint8_t)(qcode & 0xFF)));
        }
        send_keyboard_report();
        return;
    }

    if (IS_BASIC_KEYCODE(qcode)) {
        if (pressed) {
            add_key((uint8_t)(qcode & 0xFF));
        } else {
            del_key((uint8_t)(qcode & 0xFF));
        }
        send_keyboard_report();
        return;
    }

    if (IS_SYSTEM_KEYCODE(qcode)) {
        host_system_send(pressed ? keycode_to_system(qcode) : 0);
        return;
    }

    if (IS_CONSUMER_KEYCODE(qcode)) {
        host_consumer_send(pressed ? keycode_to_consumer(qcode) : 0);
        return;
    }
}

static void process_key_state(uint8_t row, uint8_t col, bool pressed)
{
    const uint16_t base = keymaps[default_layer][row][col];

    if (IS_QK_MOMENTARY(base)) {
        if (pressed) {
            action_layer = QK_MOMENTARY_GET_LAYER(base);
        } else {
            clear_keys();
            action_layer = 0;
        }
        return;
    }

    const uint16_t qcode = resolve_keycode(base, row, col);

    if (!kb_process_record(qcode, pressed)) {
        return;
    }

    if (!layout_process_record(qcode, pressed)) {
        return;
    }

    send_keycode(qcode, pressed);
}

#if MATRIX_DEBOUNCE_SCANS > 0
// a change is taken at once, then that key is ignored until its contacts have settled
static matrix_col_t debounce_col(uint8_t col, matrix_col_t sample)
{
    const matrix_col_t current = matrix[col];
    const matrix_col_t changes = (uint8_t)((sample ^ current) & (uint8_t)~debounce_locked[col]);

    if (changes) {
        debounce_locked[col] |= changes;
        debounce_left[col] = MATRIX_DEBOUNCE_SCANS;
    } else if (debounce_left[col] && --debounce_left[col] == 0) {
        debounce_locked[col] = 0;
    }

    return current ^ changes;
}
#endif

void matrix_scan_full(void)
{
    indicators_pwm_disable();

    user_matrix_sinks_off();

    user_matrix_scan_pre();
    user_matrix_cols_deselect_all();

#ifdef MATRIX_BOARD_SWEEP
    user_matrix_sweep(swept);
#else
    for (uint8_t col = 0; col < MATRIX_COLS; col++) {
        user_matrix_col_select(col);

        delay_us(MATRIX_SETTLE_US); // let the row lines settle before sampling
        const uint8_t sample1 = user_matrix_read_rows();
#    if MATRIX_RESAMPLE_US > 0
        delay_us(MATRIX_RESAMPLE_US);
#    endif
        const uint8_t sample2 = user_matrix_read_rows();

        if (sample1 == sample2) {
#    if MATRIX_DEBOUNCE_SCANS > 0
            matrix_col_t pressed = (uint8_t)~sample1;
            if (debounce_left[col] || pressed != matrix[col]) {
                pressed = debounce_col(col, pressed);
            }
            matrix[col] = hold_presses ? (matrix[col] | pressed) : pressed;
#    else
            matrix[col] = hold_presses ? (matrix[col] | (uint8_t)~sample1) : (uint8_t)~sample1;
#    endif
        }

        user_matrix_col_deselect(col);
    }
#endif

    user_matrix_scan_post();

    indicators_pwm_enable();

    matrix_updated = true;
}

void matrix_hold_presses(bool hold)
{
    hold_presses = hold;
}

uint8_t matrix_task()
{
    if (!matrix_updated) {
        return false;
    }

    // Snapshot the scan-written matrix[], then diff it against
    // matrix_previous[]. No lock needed: each column byte reads atomically, so a
    // concurrent scan lands cleanly on one side of the read - at worst a
    // transition is split across two main-loop iterations, never lost.
    matrix_col_t snapshot[MATRIX_COLS];
    matrix_updated = false;
    for (uint8_t i = 0; i < MATRIX_COLS; i++) {
#ifdef MATRIX_BOARD_SWEEP
        const matrix_col_t pressed = swept[i];
        if (debounce_left[i] || pressed != matrix[i]) {
            matrix[i] = debounce_col(i, pressed);
        }
#endif
        snapshot[i] = matrix[i];
    }

    bool matrix_changed = false;

    for (uint8_t col = 0; col < MATRIX_COLS; col++) {
        const matrix_col_t current_col = snapshot[col];
        const matrix_col_t col_changes = current_col ^ matrix_previous[col];
        if (!col_changes) {
            continue;
        }
        matrix_changed = true;
        sleep_note_activity(); // a key changed state; reset the inactivity timer

        matrix_col_t row_mask = 1;
        for (uint8_t row = 0; row < MATRIX_ROWS; row++, row_mask <<= 1) {
            if (col_changes & row_mask) {
                const bool key_pressed = current_col & row_mask;
                process_key_state(row, col, key_pressed);
            }
        }

        matrix_previous[col] = current_col;
    }

    return matrix_changed;
}
