#include "encoder.h"
#include "kbdef.h"
#include "host.h"
#include "report.h"
#include "sleep.h"
#include <stdint.h>
#include <stdbool.h>

// Decoding follows the stock firmware (0x87F4). The detents sit at states 00 and 11, so
// one click is half a quadrature cycle. The last three distinct states are kept, and a
// detent counts only when they form a whole half-cycle. Contact bounce between two
// neighbouring states never completes one, so it is ignored.
//
// State = B << 1 | A. Clockwise, B moves first: 00 -> 10 -> 11 or 11 -> 01 -> 00
// (history 0x0B / 0x34). Counter-clockwise, A moves first: 00 -> 01 -> 11 or
// 11 -> 10 -> 00 (0x07 / 0x38). The stock firmware counts the first pair up.

#define ENC_READ() ((uint8_t)((P0 >> 5) & 0x03)) // bit 0 = A (P0.5), bit 1 = B (P0.6)

#define ENC_MAX_PENDING 16

static uint8_t         enc_state;
static uint8_t         enc_hist;
static bool            enc_ready;
static volatile int8_t enc_steps; // > 0 clockwise, < 0 counter-clockwise

void encoder_resync(void)
{
    enc_ready = false;
}

void encoder_sample(void)
{
    const uint8_t s = ENC_READ();

    if (!enc_ready) {
        enc_state = s;
        enc_hist  = s;
        enc_ready = true;
        return;
    }
    if (s == enc_state) {
        return;
    }
    enc_state = s;
    enc_hist  = (uint8_t)(((uint8_t)(enc_hist << 2) | s) & 0x3F);

    switch (enc_hist) {
        case 0x0B:
        case 0x34:
            if (enc_steps < ENC_MAX_PENDING) {
                enc_steps++;
            }
            break;
        case 0x07:
        case 0x38:
            if (enc_steps > -ENC_MAX_PENDING) {
                enc_steps--;
            }
            break;
        default:
            break;
    }
}

// One tap per call: a press and its release. The second report waits for the first
// to leave the endpoint (usb_hw_ep2_in_send drains it), so neither is lost.
void encoder_task(void)
{
    int8_t dir = 0;
    __critical
    {
        if (enc_steps > 0) {
            enc_steps--;
            dir = 1;
        } else if (enc_steps < 0) {
            enc_steps++;
            dir = -1;
        }
    }
    if (!dir) {
        return;
    }

    sleep_note_activity();
    host_consumer_send(dir > 0 ? AUDIO_VOL_UP : AUDIO_VOL_DOWN);
    host_consumer_send(0);
}
