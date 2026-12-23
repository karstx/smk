#include "clock.h"
#include "sh68f90.h"
#include "delay.h"
#include "watchdog.h"

void clock_init()
{
    CLKCON = _HFON;
    PLLCON = _PLLON;

    while (!(PLLCON & _PLLSTA)) {
        watchdog_kick();
    }

    PLLCON |= _PLLFS;
    CLKCON |= _FS;
}

// back to what the stock bootloader hands its firmware: the HF oscillator, with the PLL off
void clock_deinit()
{
    PLLCON &= (uint8_t)~_PLLFS;
    PLLCON &= (uint8_t)~_PLLON;
}

static void hf_oscillator_settle(void)
{
    for (uint8_t i = 0; i < 200; i++) {
        // clang-format off
        __asm
            nop
        __endasm;
        // clang-format on
    }
}

void clock_wake_restart()
{
    // PLLSTA trips before a cold-started oscillator is USB-stable; settle by delay instead.
    __critical
    {
        CLKCON |= _HFON;
        PLLCON |= _PLLON;
        watchdog_kick();

        hf_oscillator_settle();

        PLLCON = _PLLFS | _PLLON;
        CLKCON = _FS | _HFON;
        watchdog_kick();
    }
}
