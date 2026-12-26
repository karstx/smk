#include "kbdef.h"
#include "layout.h"
#include "user_layout.h"
#include "report.h"
#include "rgb.h"
#include <stdint.h>

// clang-format off

// Matrix positions from the vendor driver's KB.ini (index = col * 6 + row).
// K<col>_<row>; the knob's push switch is K14_0.
#define LAYOUT_75( \
    K00_0,        K02_0, K03_0, K04_0, K05_0, K06_0, K07_0, K08_0, K09_0, K10_0, K11_0, K12_0, K13_0, K14_0, \
    K00_1, K01_1, K02_1, K03_1, K04_1, K05_1, K06_1, K07_1, K08_1, K09_1, K10_1, K11_1, K12_1, K13_1, K14_1, \
    K00_2, K01_2, K02_2, K03_2, K04_2, K05_2, K06_2, K07_2, K08_2, K09_2, K10_2, K11_2, K12_2, K13_2, K14_2, \
    K00_3, K01_3, K02_3, K03_3, K04_3, K05_3, K06_3, K07_3, K08_3, K09_3, K10_3, K11_3,        K13_3, K14_3, \
    K00_4, K01_4, K02_4, K03_4, K04_4, K05_4, K06_4, K07_4, K08_4, K09_4, K10_4, K11_4,        K13_4, K14_4, \
    K00_5, K01_5, K02_5,               K05_5,               K08_5, K09_5, K10_5,        K12_5, K13_5, K14_5  \
) { \
    { K00_0, KC_NO, K02_0, K03_0, K04_0, K05_0, K06_0, K07_0, K08_0, K09_0, K10_0, K11_0, K12_0, K13_0, K14_0 }, \
    { K00_1, K01_1, K02_1, K03_1, K04_1, K05_1, K06_1, K07_1, K08_1, K09_1, K10_1, K11_1, K12_1, K13_1, K14_1 }, \
    { K00_2, K01_2, K02_2, K03_2, K04_2, K05_2, K06_2, K07_2, K08_2, K09_2, K10_2, K11_2, K12_2, K13_2, K14_2 }, \
    { K00_3, K01_3, K02_3, K03_3, K04_3, K05_3, K06_3, K07_3, K08_3, K09_3, K10_3, K11_3, KC_NO, K13_3, K14_3 }, \
    { K00_4, K01_4, K02_4, K03_4, K04_4, K05_4, K06_4, K07_4, K08_4, K09_4, K10_4, K11_4, KC_NO, K13_4, K14_4 }, \
    { K00_5, K01_5, K02_5, KC_NO, KC_NO, K05_5, KC_NO, KC_NO, K08_5, K09_5, K10_5, KC_NO, K12_5, K13_5, K14_5 }  \
}

#define _BL 0
#define _FL 1

#define FN MO(_FL)

enum rgb_keycodes {
    HI_FX = KB_SAFE_RANGE, // next backlight effect
    HI_BRU,             // brightness up
    HI_BRD,             // brightness down
    HI_SPU,             // effect speed up
    HI_SPD,             // effect speed down
    HI_COL,             // next colour (solid and reactive)
    HI_KNB,             // knob lighting on/off
};

const uint16_t keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
    /* Keymap _BL: Base Layer
     * ,---------------------------------------------------------------.
     * |Esc|  |F1 |F2 |F3 |F4 |F5 |F6 |F7 |F8 |F9 |F10|F11|F12|   |Knob|
     * |---------------------------------------------------------------|
     * | ` | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | 0 | - | = |Backsp |Del |
     * |---------------------------------------------------------------|
     * |Tab  | Q | W | E | R | T | Y | U | I | O | P | [ | ] |  \  |End |
     * |---------------------------------------------------------------|
     * |Caps  | A | S | D | F | G | H | J | K | L | ; | ' |  Enter |PgUp|
     * |---------------------------------------------------------------|
     * |Shift   | Z | X | C | V | B | N | M | , | . | / |Shift| Up |PgDn|
     * |---------------------------------------------------------------|
     * |Ctrl|Win |Alt |        Space         |Alt|Fn |Ctl|Lft|Dwn|Rght|
     * `---------------------------------------------------------------'
     */
    [_BL] = LAYOUT_75(
        KC_ESC,           KC_F1,   KC_F2,   KC_F3,   KC_F4,   KC_F5,   KC_F6,   KC_F7,   KC_F8,   KC_F9,   KC_F10,  KC_F11,  KC_F12,  KC_MUTE,
        KC_GRV,  KC_1,    KC_2,    KC_3,    KC_4,    KC_5,    KC_6,    KC_7,    KC_8,    KC_9,    KC_0,    KC_MINS, KC_EQL,  KC_BSPC, KC_DEL,
        KC_TAB,  KC_Q,    KC_W,    KC_E,    KC_R,    KC_T,    KC_Y,    KC_U,    KC_I,    KC_O,    KC_P,    KC_LBRC, KC_RBRC, KC_BSLS, KC_END,
        KC_CAPS, KC_A,    KC_S,    KC_D,    KC_F,    KC_G,    KC_H,    KC_J,    KC_K,    KC_L,    KC_SCLN, KC_QUOT,          KC_ENT,  KC_PGUP,
        KC_LSFT, KC_Z,    KC_X,    KC_C,    KC_V,    KC_B,    KC_N,    KC_M,    KC_COMM, KC_DOT,  KC_SLSH, KC_RSFT,          KC_UP,   KC_PGDN,
        KC_LCTL, KC_LGUI, KC_LALT,                   KC_SPC,                    KC_RALT, FN,      KC_RCTL,          KC_LEFT, KC_DOWN, KC_RGHT
    ),

    /* Keymap _FL: Function Layer (hold Fn), following the stock Fn layer:
     * F1/F2 screen brightness, F5/F6 backlight brightness, F7-F9 media, F10-F12 mute/volume,
     * Del = Insert, End = Home, U/I/O = PrintScreen/ScrollLock/Pause,
     * \\ = next effect, Tab = next colour, Up/Down = backlight brightness, Left/Right = speed.
     * ` = 2.4G and 1-3 = Bluetooth slots: tap to switch slot, hold 3 s to pair (kb.c).
     * LWin = Win lock (the LWin key shows red), Esc held 3 s = factory reset,
 * knob press = knob lighting on/off (saved).
     */
    [_FL] = LAYOUT_75(
        KB_RESET,         KC_BRID, KC_BRIU, _______, _______, HI_BRD, HI_BRU, KC_MPRV, KC_MPLY, KC_MNXT, KC_MUTE, KC_VOLD, KC_VOLU, HI_KNB,
        LNK_24G, LNK_BT1, LNK_BT2, LNK_BT3, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, KC_INS,
        HI_COL, _______, _______, _______, _______, _______, _______, KC_PSCR, KC_SCRL, KC_PAUS, _______, _______, _______, HI_FX,  KC_HOME,
        _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______,          _______, _______,
        _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______, _______,          HI_BRU, _______,
        _______, KB_WINLOCK, _______,                _______,                   _______, _______, _______,          HI_SPD, HI_BRD, HI_SPU
    ),
};

// clang-format on

bool layout_process_record(uint16_t keycode, bool key_pressed)
{
    if (keycode < HI_FX || keycode > HI_KNB) {
        return true;
    }
    if (!key_pressed) {
        return false;
    }
    switch (keycode) {
        case HI_FX:
            rgb_next_effect();
            break;
        case HI_BRU:
            rgb_brightness_up();
            break;
        case HI_BRD:
            rgb_brightness_down();
            break;
        case HI_SPU:
            rgb_speed_up();
            break;
        case HI_SPD:
            rgb_speed_down();
            break;
        case HI_COL:
            rgb_next_color();
            break;
        case HI_KNB:
            rgb_toggle_knob_light();
            break;
    }
    return false;
}
