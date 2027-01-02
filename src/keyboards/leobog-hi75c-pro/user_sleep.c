#include "kbdef.h"
#include "user_sleep.h"
#include "user_init.h"
#include "gpio.h"
#include "extint.h"
#include "rf_uart.h"

#ifdef SLEEP_ENABLE

// Transcribed from the stock firmware's radio sleep (0x7D51) and its parking routine
// (0x006E). Every key column is driven low and the six rows stay pulled-up inputs, so a
// keypress pulls a row low, and INT4 is armed on the rows with the stock IENC/EXF0
// values (extint_wake_arm). Pins with a pull-up to something that can sit low (the
// encoder, the mode switch, the charger's CHRG) are driven low with the pull-up off, so
// no current flows through them while asleep. user_gpio_init() restores everything.
//
// Only on battery in a radio position, and never while connected, like stock
// (kb_sleep_allowed): on USB power there is nothing
// to save, and USB stays up for flashing and the debug console.

user_sleep_mode_t user_sleep_supported(void)
{
    return kb_sleep_allowed() ? USER_SLEEP_RF : USER_SLEEP_NONE;
}

static void park_pins(void)
{
    // rows P7.0-P7.3, P5.3, P5.4: inputs with pull-ups
    P7CR &= (uint8_t)~(KB_R0_P7_0 | KB_R1_P7_1 | KB_R2_P7_2 | KB_R3_P7_3);
    P7PCR |= (uint8_t)(KB_R0_P7_0 | KB_R1_P7_1 | KB_R2_P7_2 | KB_R3_P7_3);
    P5CR &= (uint8_t)~(KB_R4_P5_3 | KB_R5_P5_4);
    P5PCR |= (uint8_t)(KB_R4_P5_3 | KB_R5_P5_4);

    // columns (P6, P5.0-P5.2, P5.7, P4.0, P4.2, P4.3) and the LED phase on P4.6: low outputs
    P6 = 0;
    P5 &= (uint8_t)~(_P5_0 | _P5_1 | _P5_2 | _P5_7);
    P4 &= (uint8_t)~(_P4_0 | _P4_2 | _P4_3 | _P4_6);
    P6CR = 0xFF;
    P5CR |= (uint8_t)(_P5_0 | _P5_1 | _P5_2 | _P5_7);
    P4CR |= (uint8_t)(_P4_0 | _P4_2 | _P4_3 | _P4_6);

    // P0.0/P0.1, the encoder (P0.5/P0.6), the mode switch (P7.4, P4.5) and CHRG (P7.7):
    // low outputs without pull-ups
    P0PCR &= (uint8_t)~(_P0_0 | _P0_1 | _P0_5 | _P0_6);
    P0 &= (uint8_t)~(_P0_0 | _P0_1 | _P0_5 | _P0_6);
    P0CR |= (uint8_t)(_P0_0 | _P0_1 | _P0_5 | _P0_6);

    P7PCR &= (uint8_t)~(_P7_4 | _P7_7);
    P7 &= (uint8_t)~(_P7_4 | _P7_7);
    P7CR |= (uint8_t)(_P7_4 | _P7_7);

    P4PCR &= (uint8_t)~_P4_5;
    P4 &= (uint8_t)~_P4_5;
    P4CR |= (uint8_t)_P4_5;

    P0_7      = 1;
    POWER_CTL = 0;
}

void user_sleep_prepare(void)
{
    rf_uart_sleep(kb_rf_connected());
    park_pins();
    extint_wake_arm();
}

void user_sleep_wake(void)
{
    extint_wake_disable();
    user_gpio_init();
    rf_uart_wake();
    kb_wake_resume();
}

#endif // SLEEP_ENABLE
