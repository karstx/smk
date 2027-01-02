#include "boot.h"
#include "clock.h"
#include "sfr.h"
#include <stdint.h>

/*
 * Set by the entry stub at ISP_ENTRY and read here, one startup later. SDCC's
 * runtime clears the relocatable segments but not an absolute one, so this
 * survives the jump; four bytes of magic keep the garbage a cold boot leaves
 * in XRAM from reading as a request.
 */
// clang-format off
static __xdata __at(BOOT_REQUEST_ADDR) uint8_t request[BOOT_REQUEST_LEN];
// clang-format on

static const __code uint8_t request_magic[BOOT_REQUEST_LEN] = BOOT_REQUEST_MAGIC;

#define INTERRUPT_PRIORITY_LEVELS 4

uint8_t boot_flash_byte(uint16_t addr)
{
    return *(__code const uint8_t *)addr;
}

bool boot_app_enabled(void)
{
    return boot_flash_byte(APP_VECTOR_ADDR) == LJMP_OPCODE;
}

bool boot_isp_requested(void)
{
    bool match = true;

    for (uint8_t i = 0; i < BOOT_REQUEST_LEN; i++) {
        match      = match && (request[i] == request_magic[i]);
        request[i] = 0;
    }

    return match;
}

void boot_enter_app(void)
{
#ifdef sfr_page_0
    sfr_page_0();
#endif

    // stock firmware only selects the PLL if it finds it unlocked, and runs at half speed otherwise
    clock_deinit();

    // the application may start on the slow reset clock, so give it the reset period to reach its first kick
    RSTSTAT = 0;

    /*
     * Stock firmware jumps to ISP_ENTRY from inside its USB interrupt handler and
     * so never returns from it. That priority level stays in service across the
     * jump below, and the application would never take a USB interrupt again. One
     * RETI per priority level retires whatever was left; with nothing in service
     * it is a plain return. Every interrupt source is masked by now.
     */
    // clang-format off
    __asm
        mov  r7, #INTERRUPT_PRIORITY_LEVELS
    00001$:
        mov  dptr, #00002$
        push dpl
        push dph
        reti
    00002$:
        djnz r7, 00001$

        ljmp APP_VECTOR_ADDR_ASM
    __endasm;
    // clang-format on
}
