#include "kbdef.h"
#include "layout.h"
#include "report.h"
#include <stdint.h>

// clang-format off

#define _BL 0
#define _FL 1

#define LAYOUT_75_ansi( \
    K0_0,        K2_0, K3_0, K4_0, K5_0, K6_0, K7_0, K8_0, K9_0, K10_0, K11_0, K12_0, K13_0, K14_0, \
    K0_1, K1_1,  K2_1, K3_1, K4_1, K5_1, K6_1, K7_1, K8_1, K9_1, K10_1, K11_1, K12_1, K13_1, K14_1, \
    K0_2, K1_2,  K2_2, K3_2, K4_2, K5_2, K6_2, K7_2, K8_2, K9_2, K10_2, K11_2, K12_2, K13_2, K14_2, \
    K0_3, K1_3,  K2_3, K3_3, K4_3, K5_3, K6_3, K7_3, K8_3, K9_3, K10_3, K11_3,        K13_3, K14_3, \
    K0_4, K1_4,  K2_4, K3_4, K4_4, K5_4, K6_4, K7_4, K8_4, K9_4, K10_4, K11_4,        K13_4, K14_4, \
    K0_5, K1_5,  K2_5,             K5_5,             K8_5, K9_5, K10_5,        K12_5, K13_5, K14_5  \
) { \
    { K0_0,  KC_NO, K2_0,  K3_0,  K4_0,  K5_0,  K6_0,  K7_0,  K8_0,  K9_0,  K10_0, K11_0, K12_0, K13_0, K14_0 }, \
    { K0_1,  K1_1,  K2_1,  K3_1,  K4_1,  K5_1,  K6_1,  K7_1,  K8_1,  K9_1,  K10_1, K11_1, K12_1, K13_1, K14_1 }, \
    { K0_2,  K1_2,  K2_2,  K3_2,  K4_2,  K5_2,  K6_2,  K7_2,  K8_2,  K9_2,  K10_2, K11_2, K12_2, K13_2, K14_2 }, \
    { K0_3,  K1_3,  K2_3,  K3_3,  K4_3,  K5_3,  K6_3,  K7_3,  K8_3,  K9_3,  K10_3, K11_3, KC_NO, K13_3, K14_3 }, \
    { K0_4,  K1_4,  K2_4,  K3_4,  K4_4,  K5_4,  K6_4,  K7_4,  K8_4,  K9_4,  K10_4, K11_4, KC_NO, K13_4, K14_4 }, \
    { K0_5,  K1_5,  K2_5,  KC_NO, KC_NO, K5_5,  KC_NO, KC_NO, K8_5,  K9_5,  K10_5, KC_NO, K12_5, K13_5, K14_5 }, \
}

const uint16_t keymaps[][MATRIX_ROWS][MATRIX_COLS] = {
    [_BL] = LAYOUT_75_ansi(
        KC_ESC,           KC_F1,   KC_F2,   KC_F3,   KC_F4,   KC_F5,   KC_F6,   KC_F7,   KC_F8,   KC_F9,   KC_F10,  KC_F11,  KC_F12,  KC_MUTE,
        KC_GRV,  KC_1,    KC_2,    KC_3,    KC_4,    KC_5,    KC_6,    KC_7,    KC_8,    KC_9,    KC_0,    KC_MINS, KC_EQL,  KC_BSPC, KC_DEL,
        KC_TAB,  KC_Q,    KC_W,    KC_E,    KC_R,    KC_T,    KC_Y,    KC_U,    KC_I,    KC_O,    KC_P,    KC_LBRC, KC_RBRC, KC_BSLS, KC_END,
        KC_CAPS, KC_A,    KC_S,    KC_D,    KC_F,    KC_G,    KC_H,    KC_J,    KC_K,    KC_L,    KC_SCLN, KC_QUOT,          KC_ENT,  KC_PGUP,
        KC_LSFT, KC_Z,    KC_X,    KC_C,    KC_V,    KC_B,    KC_N,    KC_M,    KC_COMM, KC_DOT,  KC_SLSH, KC_RSFT,          KC_UP,   KC_PGDN,
        KC_LCTL, KC_LGUI, KC_LALT,                   KC_SPC,                    KC_RALT, MO(1),   KC_RCTL,          KC_LEFT, KC_DOWN, KC_RGHT
    ),
    [_FL] = LAYOUT_75_ansi(
        KC_TRNS,          KC_BRID, KC_BRIU, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_MPRV, KC_MPLY, KC_MNXT, KC_MUTE, KC_VOLD, KC_VOLU, KC_MPLY,
        KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_DEL,  KC_INS,
        KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_PSCR, KC_TRNS, KC_TRNS, KC_TRNS, KC_HOME,
        KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,          KC_TRNS, KC_TRNS,
        KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS, KC_TRNS,          KC_TRNS, KC_TRNS,
        KC_TRNS, KC_TRNS, KC_TRNS,                   KC_TRNS,                   KC_TRNS, KC_TRNS, KC_TRNS,          KC_TRNS, KC_TRNS, KC_TRNS
    ),
};

// clang-format on
