#pragma once

#include <stdint.h>

// Backlight effects, stored in user_settings.led_effect. The first three share the
// numbering of SMK's led_effect_t, so they go straight to led_effect_rgb().
enum hi75c_effect {
    HI_FX_RADIAL = 0, // rainbow rings from the centre
    HI_FX_HORIZONTAL, // rainbow wave across the columns
    HI_FX_VERTICAL,   // rainbow wave across the rows
    HI_FX_SOLID,      // one colour (Fn+Tab picks it)
    HI_FX_REACTIVE,   // keys light in that colour when pressed, then fade
    HI_FX_OFF,
    HI_FX_COUNT
};

// user_settings.led_color: 0..7 are hues 45 degrees apart starting at red; 8 is white.
#define HI_COLOR_STEPS 8
#define HI_COLOR_WHITE HI_COLOR_STEPS

void rgb_next_effect(void);
void rgb_brightness_up(void);
void rgb_brightness_down(void);
void rgb_speed_up(void);
void rgb_speed_down(void);
void rgb_next_color(void);
