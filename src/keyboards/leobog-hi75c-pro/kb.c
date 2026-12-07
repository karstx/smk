#include "kb.h"
#include "kbdef.h"
#include "report.h"
#include "usb.h"
#include "keyboard.h"
#include "settings.h"
#include "debug.h"
#include "encoder.h"
#include "rf_uart.h"

// Connection follows the stock firmware: the three-position switch picks wired, 2.4G or
// Bluetooth. Fn+1..3 picks the Bluetooth slot, and holding it (or Fn+` on 2.4G) for three
// seconds pairs. USB stays up in every position, so reflashing and the debug console
// work whichever way the switch is set; reports go only where the switch points.

#define SWITCH_DEBOUNCE_ITERS 256
#define PAIR_HOLD_TICKS       (3u * RF_UART_TICKS_PER_SEC)

static rf_uart_mode_t conn_mode;

static uint16_t hold_keycode;
static uint16_t hold_since;

#define PAIR_SHOW_TICKS      (2u * RF_UART_TICKS_PER_SEC) // pairing shown before the module confirms it
#define CONNECTED_SHOW_TICKS (1u * RF_UART_TICKS_PER_SEC)

static uint16_t pair_requested_at;
static bool     pair_requested;
static uint16_t connected_at;
static bool     connected_shown;
static uint8_t  last_state;

static rf_uart_mode_t read_switch(void)
{
    if (!MODE_SW_A) {
        return RF_UART_24G;
    }
    if (!MODE_SW_B) {
        return RF_UART_BT;
    }
    return RF_UART_OFF;
}

static uint8_t saved_bt_slot(void)
{
    const uint8_t slot = user_settings.rf_link;
    return (slot >= 1 && slot <= 3) ? slot : 1;
}

static void apply_conn_mode(rf_uart_mode_t mode)
{
    conn_mode      = mode;
    hold_keycode   = 0;
    pair_requested = false;
    last_state     = RF_STATE_IDLE;
    rf_uart_set_mode(mode, saved_bt_slot());
}

void kb_init()
{
    rf_uart_init();
    // settings are not loaded yet; the first kb_update_switches pass applies the mode
    conn_mode = (rf_uart_mode_t)0xFF;
}

void kb_update_switches()
{
    static uint16_t debounce;

    const rf_uart_mode_t raw = read_switch();
    if (conn_mode == (rf_uart_mode_t)0xFF) {
        apply_conn_mode(raw);
        return;
    }
    if (raw == conn_mode) {
        debounce = 0;
    } else if (++debounce >= SWITCH_DEBOUNCE_ITERS) {
        debounce = 0;
        apply_conn_mode(raw);
    }
}

// Called from the LED subframe (ISR side), about RF_UART_TICKS_PER_SEC times a second.
void kb_subframe_tick(void)
{
    encoder_sample();
    rf_uart_tick();
}

static bool link_key_applies(uint16_t keycode)
{
    return keycode == LNK_24G ? conn_mode == RF_UART_24G : conn_mode == RF_UART_BT;
}

bool kb_process_record(uint16_t keycode, bool key_pressed)
{
    if (keycode < LNK_24G || keycode > LNK_BT3) {
        return true;
    }
    if (!link_key_applies(keycode)) {
        return false;
    }

    if (key_pressed) {
        hold_keycode = keycode;
        hold_since   = rf_uart_now();
        return false;
    }

    // Released before the pairing hold ran out: a Bluetooth key switches to its slot.
    if (hold_keycode == keycode && keycode != LNK_24G) {
        const uint8_t slot = (uint8_t)(keycode - LNK_BT1 + 1);
        if (user_settings.rf_link != slot) {
            user_settings.rf_link = slot;
            settings_mark_dirty();
        }
        rf_uart_set_mode(RF_UART_BT, slot);
        last_state = RF_STATE_IDLE;
    }
    hold_keycode = 0;
    return false;
}

static void pairing_hold_task(void)
{
    if (!hold_keycode || (uint16_t)(rf_uart_now() - hold_since) < PAIR_HOLD_TICKS) {
        return;
    }
    uint8_t slot = 0;
    if (hold_keycode != LNK_24G) {
        slot = (uint8_t)(hold_keycode - LNK_BT1 + 1);
        if (user_settings.rf_link != slot) {
            user_settings.rf_link = slot;
            settings_mark_dirty();
        }
    }
    dprintf("rf: pairing\r\n");
    rf_uart_pair(slot); // straight to pairing, as stock: no plain link command first
    last_state = RF_STATE_IDLE;
    pair_requested    = true;
    pair_requested_at = rf_uart_now();
    hold_keycode = 0; // the release that follows does nothing
}

// In a radio position the module's status carries the host's LED state.
static void status_task(void)
{
    if (conn_mode == RF_UART_OFF || !rf_uart_status.fresh) {
        return;
    }
    rf_uart_status.fresh = false;

    // A status still showing the previous slot says nothing about the selected one.
    const uint8_t link = conn_mode == RF_UART_BT ? saved_bt_slot() : RF_LINK_24G;
    if (rf_uart_status.link != link) {
        return;
    }
    if (rf_uart_status.state == RF_STATE_CONNECTED && last_state != RF_STATE_CONNECTED) {
        connected_at    = rf_uart_now();
        connected_shown = false;
    }
    last_state = rf_uart_status.state;

    keyboard_state.rf_link   = rf_uart_status.link;
    keyboard_state.connected = rf_uart_status.state == RF_STATE_CONNECTED;
    keyboard_state.paired    = rf_uart_status.state != RF_STATE_IDLE;
    keyboard_set_led_state(rf_uart_status.led);
}

uint8_t kb_link_indicator(void)
{
    if (conn_mode != RF_UART_24G && conn_mode != RF_UART_BT) {
        return 0;
    }
    const uint8_t  key = conn_mode == RF_UART_BT ? (uint8_t)(saved_bt_slot() | LINK_IND_BT) : 0;
    const uint16_t now = rf_uart_now();

    if (pair_requested) {
        if ((uint16_t)(now - pair_requested_at) < PAIR_SHOW_TICKS) {
            return key | LINK_IND_FAST;
        }
        pair_requested = false;
    }
    switch (last_state) {
        case RF_STATE_PAIRING:
            return key | LINK_IND_FAST;
        case RF_STATE_CONNECTED:
            if (!connected_shown) {
                if ((uint16_t)(now - connected_at) < CONNECTED_SHOW_TICKS) {
                    return key | LINK_IND_SOLID;
                }
                connected_shown = true;
            }
            return 0;
        default:
            return key | LINK_IND_SLOW;
    }
}

void kb_send_report(__xdata report_keyboard_t *report)
{
    if (conn_mode == RF_UART_24G || conn_mode == RF_UART_BT) {
        rf_uart_send_report(report);
    } else {
        usb_send_report(report);
    }
}

void kb_send_nkro(__xdata report_nkro_t *report)
{
    if (conn_mode == RF_UART_24G || conn_mode == RF_UART_BT) {
        rf_uart_send_nkro(report);
    } else {
        usb_send_nkro(report);
    }
}

void kb_send_extra(__xdata report_extra_t *report)
{
    if (conn_mode == RF_UART_24G || conn_mode == RF_UART_BT) {
        rf_uart_send_extra(report);
    } else {
        usb_send_extra(report);
    }
}

void kb_update()
{
    encoder_task();
    pairing_hold_task();
    status_task();
    rf_uart_task();
}
