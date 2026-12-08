#include "rf_uart.h"
#include "kbdef.h"
#include "debug.h"
#include "delay.h"
#include <string.h>

// Recovered from the stock firmware (docs/keyboards/leobog-hi75c-pro.md has the details):
//
//   EUART mode 1, SBRT 0x7FFB, SFINE 12: Fsys / (16 * 5 + 12), about 261 kbaud at 24 MHz.
//   A frame goes out only while READY is high, with WAKE held low until its last byte
//   has left. The stock firmware takes READY going high as the end of a frame from the
//   module, but on the hardware the replies came out cut short that way, so a pause on
//   the line ends them here.
//
//   to the module (01 cmd ..., last byte 0x55 - sum of the others):
//     01 01 pair link 00 ck     select link (0 = 2.4G, 1-3 = BT slot), pair = 1 to pair
//     01 02 <27 bytes> ck       keyboard: mods, keys[5], 0, bitmap[16] (bit n = usage n), 0 x4
//     01 03 <10 bytes> ck       consumer usage (LE16), system bits, mouse[7]
//     01 06 00 00 00 ck         status request
//     01 09 type len name.. ck  Bluetooth name (32 bytes; type 0 = BT 5.0, 1 = BT 3.0)
//     01 0B arg 00 00 ck        sleep (0 while connected, 1 otherwise)
//     01 0C 08 07 00 ck         sent before 0B 00 when sleeping while connected
//     01 0D pct 00 00 ck        battery level for the host, 0-100
//     01 0E 00 00 00 ck         idle: the keyboard went wired
//     01 F0 00 00 00 ck         acknowledges a type-03 frame from the module
//
//   from the module:
//     02 06 00 led link state batL batH x ck   status (ck covers bytes 0-8)
//     03 ...                                   request, answered with 01 F0

#define FRAME_START 0x01
#define CK_BASE     0x55

#define CMD_LINK   0x01
#define CMD_KBD    0x02
#define CMD_EXTRA  0x03
#define CMD_STATUS 0x06
#define CMD_NAME   0x09
#define CMD_BATTERY 0x0D
#define CMD_SLEEP  0x0B
#define CMD_PRESLEEP 0x0C
#define CMD_IDLE   0x0E
#define CMD_ACK03  0xF0

#define LEN_SHORT 6
#define LEN_KBD   30
#define LEN_EXTRA 13
#define LEN_NAME  32
#define FRAME_MAX 32

#define RX_MAX       23
#define RX_GAP       2 // ticks (~0.9 ms) of silence end a frame; bytes come every ~38 us
#define RX_STATUS    0x02
#define RX_REQUEST   0x03
#define LINK_IDLE    0x0A // what the module reports as its link once told CMD_IDLE

#define TXQ_LEN 8

#define TICKS_MS(ms)    ((uint16_t)((uint32_t)(ms) * RF_UART_TICKS_PER_SEC / 1000u) + 1u)
#define POLL_INTERVAL   TICKS_MS(1000)
#define TX_TIMEOUT      TICKS_MS(50)
#define LINK_SETTLE     TICKS_MS(2000) // status still showing the old link is ignored this long
#define GAP_DEFAULT     TICKS_MS(1)  // after every frame, as the stock loop spaces them
#define GAP_COMMAND     TICKS_MS(20) // after a link/name/idle command, as stock waits
#define BLANK_PAIRS     3

// The module advertises each slot twice, as a Bluetooth LE device (the "5.0" name) and a
// classic one (the "3.0" name), each with its own address. It keeps one name of each,
// not one per slot, so both are resent with the slot number before a slot is selected
// or paired. It takes 17 characters at most (stock always sends 17) and cuts the rest:
// "Hi75C Pro BT1 5.0" is exactly 17.
static const __code char name_prefix[] = "Hi75C Pro BT";

typedef struct {
    uint8_t len;
    uint8_t gap; // ticks to wait after it has gone out
    uint8_t data[FRAME_MAX];
} rf_frame_t;

volatile rf_uart_status_t rf_uart_status;

// ---- ISR-shared state

static volatile uint16_t ticks;

static __xdata uint8_t   tx_buf[FRAME_MAX];
static volatile uint8_t  tx_len;
static volatile uint8_t  tx_idx;
static volatile __bit    tx_busy;
static volatile uint8_t  tx_quiet; // ticks since the last frame left, saturating

static __xdata volatile uint8_t rx_buf[RX_MAX];
static volatile uint8_t         rx_idx;
static volatile __bit           rx_seen;
static volatile uint8_t         rx_quiet; // ticks since the last byte came in, saturating

// ---- main-loop state

static __xdata rf_frame_t txq[TXQ_LEN];
static uint8_t            txq_head;
static uint8_t            txq_tail;
static uint8_t            tx_gap;
static uint16_t           tx_started_at;

static rf_uart_mode_t mode;
static uint8_t        bt_slot = 1;
static uint8_t        named_slot; // slot the module's name was last set for, 0 = none
static uint16_t       last_poll;
static uint16_t       link_sent_at;

static __xdata uint8_t kbd_mods;
static __xdata uint8_t kbd_keys[5];
static __xdata uint8_t kbd_bits[16];
static bool            kbd_active;
static uint8_t         blank_pending;

static uint16_t consumer_usage;
static uint8_t  system_bits;

#define WAKE_ASSERT()                              \
    do {                                           \
        RF_UART_WAKE = 0;                          \
        RF_UART_WAKE_CR |= RF_UART_WAKE_BIT;       \
        RF_UART_WAKE = 0;                          \
    } while (0)

#define WAKE_RELEASE()                             \
    do {                                           \
        RF_UART_WAKE_CR &= (uint8_t)~RF_UART_WAKE_BIT; \
        RF_UART_WAKE = 1;                          \
    } while (0)

// Self-contained, so nothing it touches shares SDCC's overlay with the main loop. It runs
// at high priority (rf_uart_init) and so can preempt the LED/matrix tick: a byte arrives
// every ~38 us and the EUART holds one, while a tick can run for hundreds. Hence it only
// writes single bytes the tick reads, never the 16-bit tick count.
void rf_uart_interrupt_handler(void) __interrupt(_INT_EUART0)
{
    if (RI) {
        RI = 0;
        const uint8_t c = SBUF;
        if (rx_idx < RX_MAX) {
            rx_buf[rx_idx++] = c;
        }
        rx_seen  = 1;
        rx_quiet = 0;
    }
    if (TI) {
        TI = 0;
        if (++tx_idx < tx_len) {
            SBUF = tx_buf[tx_idx];
        } else {
            tx_busy  = 0;
            tx_quiet = 0;
            WAKE_RELEASE();
        }
    }
    // With PCON.SSTAT set these read as FE / RXOV / TXCOL.
    if (SCON & 0xE0) {
        SCON &= 0x1F;
    }
}

void rf_uart_tick(void)
{
    ticks++;
    if (rx_quiet != 0xFF) {
        rx_quiet++;
    }
    if (tx_quiet != 0xFF) {
        tx_quiet++;
    }
}

uint16_t rf_uart_now(void)
{
    uint16_t t;
    __critical
    {
        t = ticks;
    }
    return t;
}

// ---- framing

static uint8_t checksum(const __xdata uint8_t *data, uint8_t len)
{
    uint8_t sum = 0;
    for (uint8_t i = 0; i < len; i++) {
        sum += data[i];
    }
    return (uint8_t)(CK_BASE - sum);
}

// A zeroed frame at the head of the queue, or NULL when the queue is full.
static __xdata rf_frame_t *frame_begin(uint8_t cmd, uint8_t len, uint8_t gap)
{
    const uint8_t next = (uint8_t)((txq_head + 1) % TXQ_LEN);
    if (next == txq_tail) {
        dprintf("rf: queue full, cmd %02x dropped\r\n", cmd);
        return NULL;
    }
    __xdata rf_frame_t *f = &txq[txq_head];
    memset(f->data, 0, sizeof(f->data));
    f->len     = len;
    f->gap     = gap;
    f->data[0] = FRAME_START;
    f->data[1] = cmd;
    return f;
}

static void frame_commit(__xdata rf_frame_t *f)
{
    f->data[f->len - 1] = checksum(f->data, (uint8_t)(f->len - 1));
    txq_head            = (uint8_t)((txq_head + 1) % TXQ_LEN);
}

static void send_short(uint8_t cmd, uint8_t a, uint8_t b, uint8_t gap)
{
    __xdata rf_frame_t *f = frame_begin(cmd, LEN_SHORT, gap);
    if (!f) {
        return;
    }
    f->data[2] = a;
    f->data[3] = b;
    frame_commit(f);
}

static void send_name(uint8_t type, uint8_t slot, char major)
{
    __xdata rf_frame_t *f = frame_begin(CMD_NAME, LEN_NAME, GAP_COMMAND);
    if (!f) {
        return;
    }
    uint8_t n = 0;
    while (name_prefix[n]) {
        f->data[4 + n] = (uint8_t)name_prefix[n];
        n++;
    }
    f->data[4 + n++] = (uint8_t)('0' + slot);
    f->data[4 + n++] = ' ';
    f->data[4 + n++] = (uint8_t)major;
    f->data[4 + n++] = '.';
    f->data[4 + n++] = '0';
    f->data[2]       = type;
    f->data[3]       = n;
    frame_commit(f);
}

static void send_names(uint8_t slot)
{
    if (named_slot == slot) {
        return;
    }
    // Not while idle: the module ignores names then (tried, every slot kept the first one).
    dprintf("rf: name slot %d\r\n", slot);
    send_name(0, slot, '5'); // Bluetooth LE
    send_name(1, slot, '3'); // classic
    named_slot = slot;
}

static uint8_t expected_link(void)
{
    return mode == RF_UART_BT ? bt_slot : RF_LINK_24G;
}

static void send_link(uint8_t pair)
{
    if (mode == RF_UART_BT) {
        send_names(bt_slot);
    }
    dprintf("rf: link %d%s\r\n", expected_link(), pair ? " pair" : "");
    link_sent_at = rf_uart_now();
    send_short(CMD_LINK, pair, expected_link(), GAP_COMMAND);
}

// ---- transmit

static void tx_kick(void)
{
    const uint16_t now = rf_uart_now();

    if (tx_busy) {
        if ((uint16_t)(now - tx_started_at) > TX_TIMEOUT) {
            __critical
            {
                tx_busy = 0;
                WAKE_RELEASE();
            }
            dprintf("rf: tx timeout\r\n");
        }
        return;
    }
    if (txq_tail == txq_head || !RF_UART_READY) {
        return;
    }

    if (tx_quiet < tx_gap) {
        return;
    }

    __xdata rf_frame_t *f = &txq[txq_tail];
    memcpy(tx_buf, f->data, f->len);
    tx_gap   = f->gap;
    txq_tail = (uint8_t)((txq_tail + 1) % TXQ_LEN);

    tx_started_at = now;
    __critical
    {
        tx_len  = f->len;
        tx_idx  = 0;
        tx_busy = 1;
        WAKE_ASSERT();
        SBUF = tx_buf[0];
    }
}

// ---- receive

static void handle_status(const __xdata uint8_t *rx)
{
    const uint8_t prev_link  = rf_uart_status.link;
    const uint8_t prev_state = rf_uart_status.state;
    const uint8_t prev_led   = rf_uart_status.led;

    rf_uart_status.led     = rx[3];
    rf_uart_status.link    = rx[4];
    rf_uart_status.state   = rx[5];
    rf_uart_status.battery = (uint16_t)rx[6] | ((uint16_t)rx[7] << 8);
    rf_uart_status.fresh   = true;

    dprintf_if(prev_link != rx[4] || prev_state != rx[5] || prev_led != rx[3],
               "rf: status link %02x state %d led %02x bat %u\r\n", rx[4], rx[5], rx[3],
               rf_uart_status.battery);

    // As the stock firmware does: whenever the module is on another link, or idle, it is
    // sent back to the one the switch and the last link key chose.
    if (mode == RF_UART_OFF) {
        if (rx[4] != LINK_IDLE) {
            send_short(CMD_IDLE, 0, 0, GAP_COMMAND);
        }
    } else if ((uint16_t)(rf_uart_now() - link_sent_at) < LINK_SETTLE) {
        // a link command is still taking effect
    } else if (rx[4] != expected_link() || rx[5] == RF_STATE_IDLE) {
        send_link(0);
    }
}

static void rx_task(void)
{
    static __xdata uint8_t rx[RX_MAX];
    uint8_t                len = 0;

    __critical
    {
        if (rx_seen && rx_quiet >= RX_GAP) {
            len = rx_idx;
            for (uint8_t i = 0; i < len; i++) {
                rx[i] = rx_buf[i];
            }
            rx_idx  = 0;
            rx_seen = 0;
        }
    }
    if (len == 0) {
        return;
    }

    // Replies can arrive back to back: `02 06 ...` status frames are 10 bytes, the other
    // `02 cmd ...` frames are 6-byte acknowledgements of what was sent.
    uint8_t i = 0;
    while (i < len) {
        const __xdata uint8_t *f    = &rx[i];
        const uint8_t          left = (uint8_t)(len - i);

        if (f[0] == RX_STATUS) {
            const uint8_t flen = (left >= 2 && f[1] == CMD_STATUS) ? 10 : 6;
            if (left >= flen && f[flen - 1] == checksum(f, (uint8_t)(flen - 1))) {
                if (flen == 10) {
                    handle_status(f);
                } else {
                    dprintf_if(f[2] | f[3] | f[4], "rf: ack %02x: %02x %02x %02x\r\n", f[1], f[2], f[3], f[4]);
                }
                i += flen;
                continue;
            }
        } else if (f[0] == RX_REQUEST) {
            send_short(CMD_ACK03, 0, 0, GAP_DEFAULT);
            return;
        }
        break;
    }
    if (i < len) {
        dprintf("rf: rx bad %d of %d:", len - i, len);
        for (; i < len; i++) {
            dprintf(" %02x", rx[i]);
        }
        dprintf("\r\n");
    }
}

// ---- reports

static void push_keyboard(uint8_t key0)
{
    __xdata rf_frame_t *f = frame_begin(CMD_KBD, LEN_KBD, GAP_DEFAULT);
    if (!f) {
        return;
    }
    if (key0) {
        f->data[3] = key0; // phantom: mods, the other keys and the bitmap stay empty
    } else {
        f->data[2] = kbd_mods;
        memcpy(&f->data[3], kbd_keys, sizeof(kbd_keys));
        memcpy(&f->data[9], kbd_bits, sizeof(kbd_bits));
    }
    frame_commit(f);
}

static void keyboard_changed(void)
{
    bool active = kbd_mods != 0;
    for (uint8_t i = 0; i < sizeof(kbd_keys); i++) {
        active |= kbd_keys[i] != 0;
    }
    for (uint8_t i = 0; i < sizeof(kbd_bits); i++) {
        active |= kbd_bits[i] != 0;
    }

    push_keyboard(0);

    // The stock firmware follows each release with three ErrorRollOver / empty pairs,
    // so a release the radio drops can't leave a key stuck.
    if (active) {
        blank_pending = 0;
    } else if (kbd_active) {
        blank_pending = BLANK_PAIRS * 2;
    }
    kbd_active = active;
}

static void blank_task(void)
{
    if (!blank_pending || txq_tail != txq_head || tx_busy) {
        return;
    }
    blank_pending--;
    push_keyboard((blank_pending & 1) ? 0x01 : 0);
}

void rf_uart_send_report(__xdata report_keyboard_t *report)
{
    kbd_mods = report->mods;
    memcpy(kbd_keys, report->keys, sizeof(kbd_keys));
    memset(kbd_bits, 0, sizeof(kbd_bits));
    keyboard_changed();
}

void rf_uart_send_nkro(__xdata report_nkro_t *report)
{
    kbd_mods = report->mods;
    memset(kbd_keys, 0, sizeof(kbd_keys));
    memcpy(kbd_bits, report->bits, sizeof(kbd_bits)); // usages 128+ have no room
    keyboard_changed();
}

void rf_uart_send_extra(__xdata report_extra_t *report)
{
    switch (report->report_id) {
        case REPORT_ID_CONSUMER:
            consumer_usage = report->usage;
            break;
        case REPORT_ID_SYSTEM:
            // The module's system report has one bit each for Power Down, Sleep, Wake Up.
            system_bits = (report->usage >= 0x81 && report->usage <= 0x83) ? (uint8_t)(1u << (report->usage - 0x81)) : 0;
            break;
        default:
            return;
    }

    __xdata rf_frame_t *f = frame_begin(CMD_EXTRA, LEN_EXTRA, GAP_DEFAULT);
    if (!f) {
        return;
    }
    f->data[2] = (uint8_t)consumer_usage;
    f->data[3] = (uint8_t)(consumer_usage >> 8);
    f->data[4] = system_bits;
    frame_commit(f);
}

// ---- control

// ---- sleep: with the scan tick paused, so frames go out polled, timed by delays

#define READY_WAIT_STEPS 500 // x 100 us

static void send_polled(uint8_t cmd, uint8_t a, uint8_t b)
{
    uint8_t f[6];
    f[0] = 0x01;
    f[1] = cmd;
    f[2] = a;
    f[3] = b;
    f[4] = 0;
    f[5] = (uint8_t)(0x55 - (uint8_t)(f[0] + f[1] + f[2] + f[3] + f[4]));

    for (uint16_t i = 0; !RF_UART_READY && i < READY_WAIT_STEPS; i++) {
        delay_us(100);
    }
    WAKE_ASSERT();
    for (uint8_t i = 0; i < sizeof(f); i++) {
        TI   = 0;
        SBUF = f[i];
        for (uint16_t t = 0; !TI && t < 1000; t++) {
        }
    }
    TI = 0;
    WAKE_RELEASE();
}

void rf_uart_sleep(bool connected)
{
    IEN1 &= (uint8_t)~_ES0; // the ISR must not take TI from under send_polled
    txq_head = txq_tail = 0;
    tx_busy             = 0;
    WAKE_RELEASE();

    // As stock (0x7D51): 200 ms, then the sleep command with 20 ms around each frame.
    delay_ms(200);
    if (connected) {
        send_polled(CMD_PRESLEEP, 0x08, 0x07);
        delay_ms(20);
    }
    send_polled(CMD_SLEEP, connected ? 0 : 1, 0);
    delay_ms(20);

    SCON &= (uint8_t)~_REN;
}

void rf_uart_wake(void)
{
    rf_uart_init();

    // As stock after wake: WAKE low for 20 ms rouses the module.
    WAKE_ASSERT();
    delay_ms(20);
    WAKE_RELEASE();
}

void rf_uart_init(void)
{
    txq_head = txq_tail = 0;
    tx_busy             = 0;
    rx_idx              = 0;
    rx_seen             = 0;
    rf_uart_status.link = 0xFF;

    IEN1 &= (uint8_t)~_ES0;
    SBRTH = 0;
    SBRTL = 0;
    SFINE = 0;
    SCON  = 0;
    SCON  = _SM1 | _REN; // mode 1, receiver on
    SBRTH = 0xFF;        // SBRTEN | SBRT[14:8]
    SBRTL = 0xFB;
    SFINE = 0x0C;
    TI    = 0;
    RI    = 0;
    PCON |= _SSTAT; // SCON[7:5] become the error flags
    IPL1 |= _ES0;   // highest priority, as stock (IPH1/IPL1 bit 6 both set)
    IPH1 |= _ES0;
    IEN1 |= _ES0;

    named_slot = 0;
}

void rf_uart_set_mode(rf_uart_mode_t new_mode, uint8_t slot)
{
    if (slot >= 1 && slot <= 3) {
        bt_slot = slot;
    }
    mode = new_mode;

    blank_pending = 0;
    kbd_active    = false;

    if (mode == RF_UART_OFF) {
        dprintf("rf: off\r\n");
        send_short(CMD_IDLE, 0, 0, GAP_COMMAND);
        send_short(CMD_SLEEP, 0, 0, GAP_COMMAND);
    } else {
        send_link(0);
        last_poll = (uint16_t)(rf_uart_now() - POLL_INTERVAL); // ask for status right away
    }
}

void rf_uart_set_battery(uint8_t percent)
{
    send_short(CMD_BATTERY, percent, 0, GAP_DEFAULT);
}

void rf_uart_pair(uint8_t slot)
{
    if (mode == RF_UART_OFF) {
        return;
    }
    if (mode == RF_UART_BT && slot >= 1 && slot <= 3) {
        bt_slot = slot;
    }
    blank_pending = 0;
    send_link(1);
}

void rf_uart_task(void)
{
    rx_task();

    if (mode != RF_UART_OFF) {
        const uint16_t now = rf_uart_now();
        if ((uint16_t)(now - last_poll) >= POLL_INTERVAL && txq_tail == txq_head) {
            last_poll = now;
            send_short(CMD_STATUS, 0, 0, GAP_DEFAULT);
        }
        blank_task();
    }

    tx_kick();
}
