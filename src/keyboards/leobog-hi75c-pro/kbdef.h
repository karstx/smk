#pragma once

#include "sh68f90.h"
#include "keycodes.h"
#include <stdint.h>

// Pin map recovered from the stock firmware, see docs/keyboards/leobog-hi75c-pro.md.

#define MATRIX_ROWS 6
#define MATRIX_COLS 15

// Row Pin Bits (inputs, pulled up, active-low)
#define KB_R0_P7_0 _P7_0
#define KB_R1_P7_1 _P7_1
#define KB_R2_P7_2 _P7_2
#define KB_R3_P7_3 _P7_3
#define KB_R4_P5_3 _P5_3
#define KB_R5_P5_4 _P5_4

// Column Pin Bits (outputs, driven LOW to select). They double as the LED cathode commons.
#define KB_C0_P6_0  _P6_0
#define KB_C1_P6_1  _P6_1
#define KB_C2_P6_2  _P6_2
#define KB_C3_P6_3  _P6_3
#define KB_C4_P6_4  _P6_4
#define KB_C5_P6_5  _P6_5
#define KB_C6_P6_6  _P6_6
#define KB_C7_P6_7  _P6_7
#define KB_C8_P5_0  _P5_0
#define KB_C9_P5_1  _P5_1
#define KB_C10_P5_2 _P5_2
#define KB_C11_P5_7 _P5_7
#define KB_C12_P4_0 _P4_0
#define KB_C13_P4_2 _P4_2
#define KB_C14_P4_3 _P4_3

// Column Pins
#define KB_C0  P6_0
#define KB_C1  P6_1
#define KB_C2  P6_2
#define KB_C3  P6_3
#define KB_C4  P6_4
#define KB_C5  P6_5
#define KB_C6  P6_6
#define KB_C7  P6_7
#define KB_C8  P5_0
#define KB_C9  P5_1
#define KB_C10 P5_2
#define KB_C11 P5_7
#define KB_C12 P4_0
#define KB_C13 P4_2
#define KB_C14 P4_3

// LED-only cathode column (the stock scan's phase 16): no keys on it.
#define LED_C15_P4_6 _P4_6

#define LED_C15 P4_6

// RGB anodes: one PWM channel per LED row and colour, on P1.0-5, P2.0-5 and P3.0-5.
#define LED_ANODE_MASK (uint8_t)0x3F

// LED matrix: 6 rows on the 15 key columns, one column lit per subframe. Nothing is wired
// to P4.6 (the stock scan's phase 16), so only the ledtest layout drives it.
#define LED_ROWS 6
#define LED_COLS MATRIX_COLS

// Single-colour LEDs on the RGB rails of keyless slots (row, col):
// (5, 4): R = Caps Lock, G = Scroll Lock, B = battery (all blue LEDs)
// (5, 6): R = knob blue, G = knob green, B = knob red
// (5, 7): R = knob purple
#define LED_IND_ROW       5
#define LED_IND_COL       4
#define LED_KNOB_FLASH_COL 6
#define LED_KNOB_MAIN_COL  7

// One whole LED frame between matrix scans (the stock firmware likewise samples each
// column once per 20-phase LED cycle).
#define LED_SUBFRAMES_PER_SCAN LED_COLS

// Three-position mode switch, read by the stock firmware in 0x84CF. These are inputs with
// pull-ups that the switch grounds, so they must never be driven: P7.4 low and P4.5 low are
// the two radio positions, and both high is presumably wired.
#define MODE_SW_A_P7_4 _P7_4
#define MODE_SW_B_P4_5 _P4_5
#define MODE_SW_A      P7_4
#define MODE_SW_B      P4_5

// Rotary encoder (quadrature, decoded by the stock firmware in 0x87F4)
#define ENC_A_P0_5 _P0_5
#define ENC_B_P0_6 _P0_6
