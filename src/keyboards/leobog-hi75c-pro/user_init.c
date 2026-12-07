#include "kbdef.h"
#include "user_init.h"
#include "gpio.h"

// Port setup copied from the stock firmware's reset init (0xA81B), so the pins this
// port does not use yet (radio module link, mode switch, encoder, charger) see exactly
// what they see under the stock firmware. The only difference is intent: the RGB anodes
// (P1/P2/P3) stay plain GPIO driven LOW, so the backlight stays dark until there is an
// LED driver.
//
// The bootloader runs this too, so it must stay plain GPIO setup.

void user_init()
{
    user_gpio_init();
}

void user_gpio_init(void)
{
    DRVCON = DRVCON_UNLOCK_P1;
    P1DRV  = GPIO_DRIVE_25MA;
    DRVCON = DRVCON_UNLOCK_P2;
    P2DRV  = GPIO_DRIVE_25MA;
    DRVCON = DRVCON_UNLOCK_P3;
    P3DRV  = GPIO_DRIVE_25MA;
    DRVCON = DRVCON_UNLOCK_P5;
    P5DRV  = GPIO_DRIVE_25MA;
    DRVCON = DRVCON_LOCK;

    // Latch levels before directions, so no pin glitches on the way to output.
    GPIO_WRITE(0, 0x1C); // P0.2-P0.4 high, P0.7 low
    GPIO_WRITE(1, 0x00); // anodes off
    GPIO_WRITE(2, 0x00);
    GPIO_WRITE(3, 0x00);
    GPIO_WRITE(4, (uint8_t)(KB_C12_P4_0 | KB_C13_P4_2 | KB_C14_P4_3 | LED_C15_P4_6)); // columns idle high
    GPIO_WRITE(5, (uint8_t)(KB_C8_P5_0 | KB_C9_P5_1 | KB_C10_P5_2 | KB_C11_P5_7));
    GPIO_WRITE(6, 0xFF);
    GPIO_WRITE(7, 0x00);

    GPIO_DIR_WRITE(0, 0x9C); // P0.2, P0.3, P0.4, P0.7 out; P0.5/P0.6 encoder in
    GPIO_DIR_WRITE(1, LED_ANODE_MASK);
    GPIO_DIR_WRITE(2, LED_ANODE_MASK);
    GPIO_DIR_WRITE(3, LED_ANODE_MASK);
    GPIO_DIR_WRITE(4, (uint8_t)(KB_C12_P4_0 | KB_C13_P4_2 | KB_C14_P4_3 | LED_C15_P4_6));
    GPIO_DIR_WRITE(5, (uint8_t)(KB_C8_P5_0 | KB_C9_P5_1 | KB_C10_P5_2 | KB_C11_P5_7));
    GPIO_DIR_WRITE(6, 0xFF);
    GPIO_DIR_WRITE(7, 0x60); // P7.5, P7.6 out; rows P7.0-P7.3, mode switch P7.4, P7.7 in

    GPIO_PULLUP_WRITE(0, 0xF8);
    GPIO_PULLUP_WRITE(1, LED_ANODE_MASK);
    GPIO_PULLUP_WRITE(2, LED_ANODE_MASK);
    GPIO_PULLUP_WRITE(3, LED_ANODE_MASK);
    GPIO_PULLUP_WRITE(4, 0x6F); // includes the mode switch on P4.5; P4.4/P4.7 are driven externally
    GPIO_PULLUP_WRITE(5, 0x9F); // includes rows P5.3/P5.4; P5.5/P5.6 (UART) left alone
    GPIO_PULLUP_WRITE(6, 0xFF);
    GPIO_PULLUP_WRITE(7, 0xDF); // includes rows P7.0-P7.3 and the mode switch on P7.4
}
