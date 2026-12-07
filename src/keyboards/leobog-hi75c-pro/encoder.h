#pragma once

// Rotary encoder on the knob: A = P0.5, B = P0.6 (inputs, pulled up).

// ISR side: called every LED subframe (400 us) to sample the two lines.
void encoder_sample(void);

// Main-loop side: turns queued detents into Volume Up / Volume Down taps.
void encoder_task(void);
