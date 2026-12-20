#pragma once

#include <stdint.h>

// Backlight effects, stored in user_settings.led_effect. The first three share the
// numbering of SMK's led_effect_t, so they go straight to led_effect_rgb().
enum hi75c_effect {
    HI_FX_RADIAL = 0,       // rainbow rings from the centre
    HI_FX_HORIZONTAL,       // rainbow wave across the columns
    HI_FX_VERTICAL,         // rainbow wave across the rows
    HI_FX_SOLID,            // one colour (Fn+Tab picks it)
    HI_FX_REACTIVE,         // keys light in that colour when pressed, then fade
    HI_FX_BREATHING,        // the whole board fades in and out, in that colour
    HI_FX_CYCLE,            // the whole board moves through the rainbow
    HI_FX_RIPPLE,           // each press sends a ring of that colour out from the key
    HI_FX_TWINKLE,          // random keys rise and fade in that colour
    HI_FX_CROSS,            // a press lights its row and column in that colour, then fades
    HI_FX_RAIN,             // drops of that colour fall down the columns
    HI_FX_GRADIENT,         // a still rainbow across the board
    HI_FX_HEATMAP,          // keys warm from blue to red the more they are typed, then cool
    HI_FX_REACTIVE_RAINBOW, // like reactive, each press in the next colour of the rainbow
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
void rgb_toggle_knob_light(void);
