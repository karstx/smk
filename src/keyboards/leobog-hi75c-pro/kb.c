#include "kb.h"
#include "kbdef.h"
#include "report.h"
#include "usb.h"
#include "keyboard.h"
#include "settings.h"
#include "debug.h"
#include "encoder.h"
#include "rf_uart.h"
#include <string.h>

// Connection follows the stock firmware: the three-position switch picks wired, 2.4G or
// Bluetooth. Fn+1..3 picks the Bluetooth slot, and holding it (or Fn+` on 2.4G) for three
// seconds pairs. USB stays up in every position, so reflashing and the debug console
// work whichever way the switch is set; reports go only where the switch points.

#define SWITCH_DEBOUNCE_ITERS 256
#define HOLD_TICKS            (3u * RF_UART_TICKS_PER_SEC) // pairing and factory reset

extern uint8_t action_layer; // matrix.c: 0 once Fn is released

static bool win_locked;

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

// ---- power and battery, after the stock firmware (0x9417, 0x7FEF) except for the level

#define POWER_SAMPLE_TICKS (RF_UART_TICKS_PER_SEC / 100u) // ~10 ms
#define USB_POWER_SAMPLES  3
#define CHARGING_ON        20  // CHRG low this many samples: charging
#define CHARGING_OFF       200 // CHRG high this many samples: done (or not charging)

#define BATTERY_LOW          10 // percent
#define BATTERY_UNKNOWN      0xFF
#define BATTERY_CHARGE_RISE  25 // charging lifts the reading by about this much
#define BATTERY_CURVE_POINTS (sizeof(battery_curve_raw) / sizeof(battery_curve_raw[0]))

// The radio module's reading to percent, along a lithium cell's discharge curve. The stock
// firmware uses a straight line, (raw - 715) * 10 / 22: 100 % for the first days (raw 935 is
// about 4.0 V) and still some 70 % with the battery nearly empty. A full battery reads
// about 972 at rest (measured), taken as 4.14 V, so about 235 counts per volt.
static const __code uint16_t battery_curve_raw[] = {768, 848, 867, 877, 886, 893, 902, 909, 928, 945, 960, 972};
static const __code uint8_t  battery_curve_pct[] = {0, 5, 10, 20, 30, 40, 50, 60, 70, 80, 90, 100};

// Status frames between 1 % steps, by tens of percent the reading is away.
static const __code uint8_t battery_step_every[] = {20, 10, 5, 2};

static bool     usb_power;
static bool     charging;
static uint8_t  usb_power_n;
static uint8_t  charging_n;
static uint16_t power_sampled_at;

static uint8_t battery_pct  = BATTERY_UNKNOWN;
static uint8_t battery_sent = BATTERY_UNKNOWN;
static uint8_t battery_wait;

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
    battery_sent   = BATTERY_UNKNOWN; // resent with the next reading
    conn_mode      = mode;
    hold_keycode   = 0;
    pair_requested = false;
    last_state     = RF_STATE_IDLE;
    rf_uart_set_mode(mode, saved_bt_slot());
}

static void power_task(void)
{
    const uint16_t now = rf_uart_now();
    if ((uint16_t)(now - power_sampled_at) < POWER_SAMPLE_TICKS) {
        return;
    }
    power_sampled_at = now;

    if ((bool)USB_POWER != usb_power) {
        if (++usb_power_n >= USB_POWER_SAMPLES) {
            usb_power_n = 0;
            usb_power   = !usb_power;
            dprintf("power: %s\r\n", usb_power ? "usb" : "battery");
        }
    } else {
        usb_power_n = 0;
    }
    POWER_CTL = !usb_power;

    if (!CHARGING_N != charging) {
        if (++charging_n >= (charging ? CHARGING_OFF : CHARGING_ON)) {
            charging_n = 0;
            charging   = !charging;
            dprintf("power: %s\r\n", charging ? "charging" : "not charging");
        }
    } else {
        charging_n = 0;
    }
}

static uint8_t battery_percent_of(uint16_t raw)
{
    if (raw <= battery_curve_raw[0]) {
        return 0;
    }
    for (uint8_t i = 1; i < BATTERY_CURVE_POINTS; i++) {
        if (raw < battery_curve_raw[i]) {
            const uint8_t lo   = battery_curve_pct[i - 1];
            const uint8_t span = (uint8_t)(battery_curve_raw[i] - battery_curve_raw[i - 1]);
            const uint8_t over = (uint8_t)(raw - battery_curve_raw[i - 1]);
            return (uint8_t)(lo + (uint16_t)over * (uint8_t)(battery_curve_pct[i] - lo) / span);
        }
    }
    return 100;
}

// One status frame's battery reading. The level moves 1 % at a time towards it, only up
// while on USB power and only down on battery, so load changes don't make it wander. It
// jumps only when it is far off in that direction, or far too low on battery.
static void battery_update(uint16_t raw)
{
    // Charging has just started or stopped and is not debounced yet: the reading and
    // `charging` may not match, so wait for the next one.
    if (charging_n && battery_pct != BATTERY_UNKNOWN) {
        return;
    }

    const uint8_t target = battery_percent_of(charging ? raw - BATTERY_CHARGE_RISE : raw);

    if (battery_pct == BATTERY_UNKNOWN) {
        battery_pct  = target;
        battery_wait = 0;
    } else if (target != battery_pct) {
        const bool    up   = target > battery_pct;
        const uint8_t diff = up ? (uint8_t)(target - battery_pct) : (uint8_t)(battery_pct - target);
        const uint8_t tens = diff / 10;
        const uint8_t jump = usb_power ? 20 : 30;

        if (diff >= jump && (up || !usb_power)) {
            battery_pct = target;
        } else if (up == usb_power && ++battery_wait >= battery_step_every[tens < 3 ? tens : 3]) {
            battery_wait = 0;
            battery_pct  = up ? (uint8_t)(battery_pct + 1) : (uint8_t)(battery_pct - 1);
        }
    }

    // 100 % only once the charger has finished
    if (charging && battery_pct == 100) {
        battery_pct = 99;
    } else if (usb_power && !charging && battery_pct >= 95) {
        battery_pct = 100;
    }

    keyboard_state.battery_level = (uint8_t)((uint16_t)battery_pct * 7u / 100u);
    keyboard_state.low_power     = !usb_power && battery_pct < BATTERY_LOW;

    if (battery_pct != battery_sent) {
        battery_sent = battery_pct;
        dprintf("battery %d%% (raw %u)\r\n", battery_pct, raw);
        rf_uart_set_battery(battery_pct);
    }
}

uint8_t kb_battery_percent(void)
{
    return battery_pct;
}

// Stock: on while charging; on battery, a warning when low.
uint8_t kb_battery_indicator(void)
{
    if (usb_power) {
        return charging ? LINK_IND_SOLID : 0;
    }
    return (battery_pct != BATTERY_UNKNOWN && battery_pct < BATTERY_LOW) ? LINK_IND_FAST : 0;
}

void kb_init()
{
    usb_power = USB_POWER;
    charging  = !CHARGING_N;
    POWER_CTL = !usb_power;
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

bool kb_sleep_allowed(void)
{
    return (conn_mode == RF_UART_24G || conn_mode == RF_UART_BT) && !usb_power && last_state != RF_STATE_CONNECTED;
}

bool kb_rf_connected(void)
{
    return last_state == RF_STATE_CONNECTED;
}

void kb_wake_resume(void)
{
    encoder_resync();
    usb_power_n = charging_n = 0;
    apply_conn_mode(conn_mode);
    rf_uart_status.fresh = false;
}

bool kb_win_locked(void)
{
    return win_locked;
}

// Back to the stock state: lighting defaults, Bluetooth slot 1, Win lock off. Pairings
// stay in the radio module.
static void factory_reset(void)
{
    dprintf("factory reset\r\n");
    win_locked = false;
    memset(&user_settings, 0, sizeof(user_settings));
    user_settings.rf_link = 1;
    indicators_factory_reset(); // lighting defaults, saves
    if (conn_mode == RF_UART_BT) {
        rf_uart_set_mode(RF_UART_BT, 1);
        last_state = RF_STATE_IDLE;
    }
}

bool kb_process_record(uint16_t keycode, bool key_pressed)
{
    switch (keycode) {
        case KC_LGUI:
        case KC_RGUI:
            // a release always goes through, in case the key went down before the lock
            return !(win_locked && key_pressed);
        case KB_WINLOCK:
            if (key_pressed) {
                win_locked = !win_locked;
                dprintf("win lock %s\r\n", win_locked ? "on" : "off");
            }
            return false;
        case KB_RESET:
            if (key_pressed) {
                hold_keycode = keycode;
                hold_since   = rf_uart_now();
            } else if (hold_keycode == keycode) {
                hold_keycode = 0;
            }
            return false;
    }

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

// Fn+Esc, Fn+` and Fn+1..3 held for HOLD_TICKS.
static void hold_task(void)
{
    if (!hold_keycode) {
        return;
    }
    // Releasing Fn first sends the key's release as its base-layer key, never seen here.
    if (action_layer == 0) {
        hold_keycode = 0;
        return;
    }
    if ((uint16_t)(rf_uart_now() - hold_since) < HOLD_TICKS) {
        return;
    }
    if (hold_keycode == KB_RESET) {
        hold_keycode = 0;
        factory_reset();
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
    last_state        = RF_STATE_IDLE;
    pair_requested    = true;
    pair_requested_at = rf_uart_now();
    hold_keycode      = 0; // the release that follows does nothing
}

// In a radio position the module's status carries the host's LED state.
static void status_task(void)
{
    if (conn_mode == RF_UART_OFF || !rf_uart_status.fresh) {
        return;
    }
    rf_uart_status.fresh = false;

    battery_update(rf_uart_status.battery);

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
    power_task();
    hold_task();
    status_task();
    rf_uart_task();
}
