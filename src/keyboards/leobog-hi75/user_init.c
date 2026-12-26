#include "kbdef.h"
#include "gpio.h"
#include "user_init.h"

void user_gpio_init(void)
{
    GPIO_WRITE(6, 0xFF);
    GPIO_WRITE(5, 0xFF);
    GPIO_WRITE(4, 0xFF);
    GPIO_WRITE(7, 0xFF);

    GPIO_DIR_WRITE(6, KB_C_P6_MASK);
    GPIO_DIR_WRITE(5, KB_C_P5_MASK);
    GPIO_DIR_WRITE(4, KB_C_P4_MASK);

    GPIO_INPUT(7, KB_R_P7_MASK);
    GPIO_INPUT(5, KB_R_P5_MASK);
    GPIO_PULLUP_WRITE(7, KB_R_P7_MASK);
    GPIO_PULLUP_WRITE(5, KB_R_P5_MASK);

    // Rotary encoder A/B on P0.5/P0.6 with pull-ups.
    GPIO_HIGH(0, _P0_5 | _P0_6);
    GPIO_INPUT(0, _P0_5 | _P0_6);
    GPIO_PULLUP_ON(0, _P0_5 | _P0_6);
}

void user_init(void)
{
    user_gpio_init();
}
