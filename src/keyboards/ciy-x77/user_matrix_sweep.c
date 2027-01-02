#include "kbdef.h"
#include "user_matrix.h"
#include "delay.h"

// called on page 0, where the columns are; only the row read needs page 1, and delay_us() must not run there
#define SAMPLE_ROWS(pressed)                            \
    do {                                                \
        uint8_t rows;                                   \
        delay_us(MATRIX_SETTLE_US);                     \
        sfr_page_1();                                   \
        rows = P5;                                      \
        if (rows == P5) {                               \
            *(pressed) = (uint8_t)~rows & KB_R_P5_MASK; \
        }                                               \
        sfr_page_0();                                   \
    } while (0)

void user_matrix_sweep(__xdata uint8_t *pressed)
{
    uint8_t saved_page = INSCON;
    sfr_page_0();

    uint8_t mask = 1;
    do {
        P0 = (uint8_t)~mask;
        SAMPLE_ROWS(pressed);
        P0 = KB_C_P0_MASK;
        pressed++;
        mask <<= 1;
    } while (mask);

    mask = 1;
    do {
        P1 = (uint8_t)~mask;
        SAMPLE_ROWS(pressed);
        P1 = KB_C_P1_MASK;
        pressed++;
        mask <<= 1;
    } while (mask);

    P4 = kb_p4_shadow & (uint8_t)~KB_C16_P4_6;
    SAMPLE_ROWS(pressed);
    P4 = kb_p4_shadow;
    pressed++;

    P4 = kb_p4_shadow & (uint8_t)~KB_C17_P4_7;
    SAMPLE_ROWS(pressed);
    P4 = kb_p4_shadow;

    INSCON = saved_page;
}
