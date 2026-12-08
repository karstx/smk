#pragma once

// Driver for a tri-mode radio module on the EUART, as wired on the Leobog Hi75C Pro.
// Protocol recovered from the stock firmware, see docs/keyboards/leobog-hi75c-pro.md.
//
// Frames to the module are `01 cmd payload... cksum`, with cksum = 0x55 - sum of the
// other bytes. Frames from it start with a type byte instead of 01. The board's
// kbdef.h provides the two handshake lines:
//   RF_UART_WAKE / RF_UART_WAKE_BIT  (P0.x) held low while a frame goes out
//   RF_UART_READY                    high while the module can take a frame
// and RF_UART_TICKS_PER_SEC, the rate it calls rf_uart_tick() at.

#include "report.h"
#include "keyboard.h"
#include <stdint.h>
#include <stdbool.h>

#define RF_LINK_24G 0 // links 1..3 are the Bluetooth slots

typedef enum {
    RF_UART_OFF = 0, // wired: the module is told to idle
    RF_UART_24G,
    RF_UART_BT,
} rf_uart_mode_t;

// Link state the module reports in its status frame.
// Seen on the hardware: a plain link command gives 2, a pairing one 1, then 3 on connect.
#define RF_STATE_IDLE      0
#define RF_STATE_PAIRING   1
#define RF_STATE_RECONNECT 2
#define RF_STATE_CONNECTED 3

void rf_uart_init(void);

// ISR side: the board's time base, RF_UART_TICKS_PER_SEC calls a second.
void rf_uart_tick(void);

// Main loop: send queued frames, read the module's replies, poll its status.
void rf_uart_task(void);

// Selects wired / 2.4G / Bluetooth and, for Bluetooth, the slot (1..3).
void rf_uart_set_mode(rf_uart_mode_t mode, uint8_t bt_slot);

// Starts pairing: the 2.4G dongle, or Bluetooth slot `slot` (1..3, which also becomes
// the selected one).
void rf_uart_pair(uint8_t slot);

// Sleep: tell the module (with the scan tick already paused) and stop the UART; after
// waking, restart the UART and rouse the module. Then select the mode again.
void rf_uart_sleep(bool connected);
void rf_uart_wake(void);

// Battery level (0-100) the module reports to the host.
void rf_uart_set_battery(uint8_t percent);

void rf_uart_send_report(__xdata report_keyboard_t *report);
void rf_uart_send_nkro(__xdata report_nkro_t *report);
void rf_uart_send_extra(__xdata report_extra_t *report);

// What the last status frame said, for indicators.
typedef struct {
    uint8_t  link;     // link the module is on (RF_LINK_24G, 1..3, or 0x0A when idle)
    uint8_t  state;    // RF_STATE_*
    uint8_t  led;      // host LED state: bit 0 Num, 1 Caps, 2 Scroll
    uint16_t battery;  // raw battery reading from the module
    bool     fresh;    // set on every status frame, cleared by the reader
} rf_uart_status_t;

extern volatile rf_uart_status_t rf_uart_status;

uint16_t rf_uart_now(void); // ticks, wraps
