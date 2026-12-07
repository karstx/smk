#include "report.h"
#include "usb.h"
#include "encoder.h"

// Wired only for now: the radio module on the EUART is not driven yet.

void kb_send_report(__xdata report_keyboard_t *report)
{
    usb_send_report(report);
}

void kb_send_nkro(__xdata report_nkro_t *report)
{
    usb_send_nkro(report);
}

void kb_send_extra(__xdata report_extra_t *report)
{
    usb_send_extra(report);
}

void kb_update()
{
    encoder_task();
}
