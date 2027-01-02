#include "systick.h"
#include "interrupts.h"
#include "tick.h"
#include <stdint.h>

// Timer2 takes T2MOD.TCLKP2's default 1/12 prescale, so 2 MHz at a 24 MHz FREQ_SYS.
#define RELOAD_LED_SUBFRAME 0xFEDE // 65536 - 290, 145 us
#define RELOAD_MATRIX_SCAN  0xFF38 // 65536 - 200, 100 us; the sweep overruns it

static void timer2_reload(uint16_t reload)
{
    TR2    = 0;
    RCAP2H = (uint8_t)(reload >> 8);
    RCAP2L = (uint8_t)(reload & 0xFF);
    TH2    = (uint8_t)(reload >> 8);
    TL2    = (uint8_t)(reload & 0xFF);
    TF2    = 0; // an overflow since the ISR cleared it would fire this slot right away
    TR2    = 1;
}

void systick_init(void)
{
    TR2   = 0;
    T2CON = 0;
    T2MOD = 0;
    timer2_reload(RELOAD_LED_SUBFRAME);
    TF2 = 0;
    ET2 = 1;
    TR2 = 1;
}

void systick_arm(systick_slot_t slot)
{
    timer2_reload(slot == SYSTICK_SLOT_MATRIX_SCAN ? RELOAD_MATRIX_SCAN : RELOAD_LED_SUBFRAME);
}

void systick_pause(void)
{
    ET2 = 0;
}

void systick_resume(void)
{
    ET2 = 1;
}

volatile uint16_t systick_ticks;

void systick_interrupt_handler(void) __interrupt(_INT_TIMER2)
{
    // TF2 is T2CON.7 on page 0 and PCA1's CF1 on page 1, so pin the page before touching it.
    uint8_t saved_page = INSCON;
    sfr_page_0();

    TF2 = 0;
    systick_ticks++;
    tick_dispatch();

    INSCON = saved_page;
}
