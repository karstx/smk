#pragma once

#include <stdint.h>

enum ledtest_mode {
    LEDTEST_OFF = 0,
    LEDTEST_CH0,      // colour index 0 only, every LED
    LEDTEST_CH1,      // colour index 1 only
    LEDTEST_CH2,      // colour index 2 only
    LEDTEST_WHITE,    // all three
    LEDTEST_REACTIVE, // white under each pressed key: maps key positions to LEDs
    LEDTEST_COL15,    // only the LED-only column on P4.6
    LEDTEST_SLOT,     // one keyless matrix slot at a time, all three channels
};

#define LEDTEST_SLOT_COUNT 8

void ledtest_slot_step(int8_t delta);

void ledtest_set_mode(uint8_t mode);
