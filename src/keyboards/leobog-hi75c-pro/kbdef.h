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
#define LED_IND_ROW        5
#define LED_IND_COL        4
#define LED_KNOB_FLASH_COL 6
#define LED_KNOB_MAIN_COL  7

// Extra subframes per frame that light only the single-colour LEDs on row 5 (Caps/Scroll/
// battery, the knob flash), which are dim at one column's share of the time.
#define LED_BOOST_SUBFRAMES 4

// One whole LED frame between matrix scans (the stock firmware likewise samples each
// column once per 20-phase LED cycle).
#define LED_SUBFRAMES_PER_SCAN (LED_COLS + LED_BOOST_SUBFRAMES)

// Three-position mode switch, read by the stock firmware in 0x84CF. These are inputs with
// pull-ups that the switch grounds, so they must never be driven: P7.4 low is 2.4G, P4.5
// low is Bluetooth, and both high is wired.
#define MODE_SW_A_P7_4 _P7_4
#define MODE_SW_B_P4_5 _P4_5
#define MODE_SW_A      P7_4
#define MODE_SW_B      P4_5

// Rotary encoder (quadrature, decoded by the stock firmware in 0x87F4)
#define ENC_A_P0_5 _P0_5
#define ENC_B_P0_6 _P0_6

// Radio module on the EUART (TXD P5.5, RXD P5.6), see src/peripherals/rf_uart.
// P0.2 goes low while a frame goes out; P4.7 is high while the module can take one.
#define RF_UART_WAKE       P0_2
#define RF_UART_WAKE_CR    P0CR
#define RF_UART_WAKE_BIT   _P0_2
#define RF_UART_READY      P4_7
#define RF_UART_READY_P4_7 _P4_7

// The board's time base for the radio: one tick per LED subframe, 19 of 400 us plus a
// ~420 us matrix slot per scan, so about 2370 a second.
#define RF_UART_TICKS_PER_SEC 2370u

// Sleep (src/smk/sleep.c, its default timeout: ~2 min 50 s here): only on battery in a radio
// position, and like stock, never while connected.
bool kb_sleep_allowed(void);
bool kb_rf_connected(void);
void kb_wake_resume(void); // after waking: select the mode again

// kb.c: the layouts' indicators_update_step calls it once per LED subframe.
void kb_subframe_tick(void);

// kb.c: which link key to light and how, for the layout to draw over the effect.
// Bits 0-1: column on row 1 (0 = `, the 2.4G key; 1-3 = the Bluetooth slots).
// Bit 2: Bluetooth (else 2.4G). Bits 4-5: LINK_IND_* (0 = nothing to show).
#define LINK_IND_ROW        1
#define LINK_IND_SLOW       0x10 // reconnecting
#define LINK_IND_FAST       0x20 // pairing
#define LINK_IND_SOLID      0x30 // just connected
#define LINK_IND_BT         0x04
#define LINK_IND_PATTERN(v) ((v) & 0x30)
#define LINK_IND_COL(v)     ((v) & 0x03)
uint8_t kb_link_indicator(void);

// Power, as the stock firmware reads it (0x9417): P4.4 is high while USB powers the board,
// P7.7 is low while the charger charges (its CHRG output), and P7.6 is driven low on USB
// power and high on battery.
#define USB_POWER       P4_4
#define USB_POWER_P4_4  _P4_4
#define CHARGING_N      P7_7
#define CHARGING_N_P7_7 _P7_7
#define POWER_CTL       P7_6
#define POWER_CTL_P7_6  _P7_6

// kb.c: the battery LED's pattern (LINK_IND_* patterns), and the level in percent
// (0xFF until the radio has reported one).
uint8_t kb_battery_indicator(void);
uint8_t kb_battery_percent(void);

// Board keycodes. Layouts number theirs from KB_SAFE_RANGE.
enum kb_keycodes {
    LNK_24G = SAFE_RANGE, // Fn+`: hold 3 s to pair the 2.4G dongle (switch on 2.4G)
    LNK_BT1,              // Fn+1..3: Bluetooth slot; hold 3 s to pair it (switch on BT)
    LNK_BT2,
    LNK_BT3,
    KB_WINLOCK, // Fn+LWin: toggles Win lock (the Win keys do nothing while on)
    KB_RESET,   // Fn+Esc: hold 3 s for a factory reset
    KB_SAFE_RANGE,
};

// kb.c: Win lock state, for the layout to show on the LWin key.
#define WINLOCK_ROW 5
#define WINLOCK_COL 1
bool kb_win_locked(void);

// The layout: restore its lighting defaults and show that a factory reset happened.
void indicators_factory_reset(void);
