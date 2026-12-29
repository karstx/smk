# Leobog Hi75C Pro

## Specs

- MCU: BYK916 ([SH68F90A](../platforms/sh68f90.md)), stock ISP bootloader MD5 `3e0ebd0c440af5236d7ff8872343f85d`
- USB: `258a:010c` (wired); the 2.4G dongle enumerates as `3554:fa09`
- Backlight: per-key RGB, multiplexed over the 15 key columns plus one LED-only column (P4.6)
- Knob: rotary encoder with push switch (switch is in the matrix)
- Wireless: tri-mode, through a separate radio module on the EUART

## Pin map

Recovered from a USB dump of the stock application (`sinowisp read -d leobog-hi75c-pro -s full`),
by disassembly. Function addresses refer to that image.

### Key matrix / LED columns

The PWM0 interrupt (`0x6E45`) multiplexes 20 phases (`XDATA 0x0307`). Phases 0-17 drive one
line LOW each; phases 18-19 are blanking. The same line is the key column being scanned
and the LED cathode common for that column.

| col | pin  | col | pin  | col | pin  |
| --- | ---- | --- | ---- | --- | ---- |
| 0   | P6.0 | 6   | P6.6 | 12  | P4.0 |
| 1   | P6.1 | 7   | P6.7 | 13  | P4.2 |
| 2   | P6.2 | 8   | P5.0 | 14  | P4.3 |
| 3   | P6.3 | 9   | P5.1 | 15  | (P4.5, see below) |
| 4   | P6.4 | 10  | P5.2 | 16  | P4.6 (LED only) |
| 5   | P6.5 | 11  | P5.7 | 17  | (P7.4, see below) |

Idle (deselected) is HIGH. Phases 15 and 17 write the latches of P4.5 and P7.4, but those pins are
inputs (`P4CR = 0x4D`, `P7CR = 0x60`): they are the mode switch, so only phase 16 (P4.6) lights anything. Rows are inputs with pull-ups, read active-low as
`(P7 & 0x0F) | ((P5 << 1) & 0x30)`:

| row | pin  |
| --- | ---- |
| 0   | P7.0 |
| 1   | P7.1 |
| 2   | P7.2 |
| 3   | P7.3 |
| 4   | P5.3 |
| 5   | P5.4 |

Matrix positions (from the vendor driver's `KB.ini`, index = col * 6 + row):

```
       0      1    2    3    4    5     6    7    8    9    10   11    12   13     14
row 0  Esc    --   F1   F2   F3   F4    F5   F6   F7   F8   F9   F10   F11  F12    Knob
row 1  `      1    2    3    4    5     6    7    8    9    0    -     =    Bksp   Del
row 2  Tab    Q    W    E    R    T     Y    U    I    O    P    [     ]    \      End
row 3  Caps   A    S    D    F    G     H    J    K    L    ;    '     --   Enter  PgUp
row 4  LShift Z    X    C    V    B     N    M    ,    .    /    RShft --   Up     PgDn
row 5  LCtrl  LWin LAlt --   --   Space --   --   RAlt Fn   RCtl --    Left Down   Right
```

### RGB anodes (PWM)

18 PWM channels, one per LED row and colour. The frame copy (`0x7108`) loads 36 bytes per phase
from `XDATA 0x059E + col * 36 + row * 6 + colour * 2` into DUTY2H/L. The per-key colour array is
`XDATA 0x0153 + col * 18 + row * 3 + colour`.

| LED row | colour 0      | colour 1      | colour 2      |
| ------- | ------------- | ------------- | ------------- |
| 0       | PWM20 / P1.0  | PWM21 / P1.1  | PWM22 / P1.2  |
| 1       | PWM23 / P1.3  | PWM24 / P1.4  | PWM25 / P1.5  |
| 2       | PWM10 / P2.0  | PWM11 / P2.1  | PWM12 / P2.2  |
| 3       | PWM13 / P2.3  | PWM14 / P2.4  | PWM15 / P2.5  |
| 4       | PWM03 / P3.3  | PWM04 / P3.4  | PWM05 / P3.5  |
| 5       | PWM00 / P3.0  | PWM01 / P3.1  | PWM02 / P3.2  |

Colours 0/1/2 are R/G/B (confirmed on the board with the `ledtest` layout). Each key's LED sits at
the key's own matrix position.

The indicator and knob LEDs are single-colour LEDs on the RGB rails of keyless matrix slots:

| slot (row, col) | R rail (colour 0)  | G rail (colour 1) | B rail (colour 2) |
| --------------- | ------------------ | ----------------- | ----------------- |
| 5, 4            | Caps Lock (blue)   | Scroll Lock (blue)| Battery (blue)    |
| 5, 6            | knob blue LED      | knob green LED    | knob red LED      |
| 5, 7            | knob purple LED    | -                 | -                 |

Slots (0,1), (3,12), (4,12), (5,3) and (5,11) have nothing on them, and neither does P4.6 (the stock
scan's phase 16).

Stock PWM setup: period `0x04B0` for groups 0-2, small staggered DUTY1 offsets (`0xC3`, `0xC4`, ...),
channel CON `0x01`, group CON `0x89`, PWM0 interrupt enabled (`IEN1 |= 0x02`). Anodes idle LOW
(`P1 = P2 = P3 = 0`).

### Other pins

| pin       | direction        | use (from the code)                                           |
| --------- | ---------------- | ------------------------------------------------------------- |
| P0.5/P0.6 | in, pull-up      | encoder A/B, quadrature-decoded in `0x87F4` as `(P0 >> 5) & 3` |
| P5.5/P5.6 | EUART TXD/RXD    | radio module link: `SCON = 0x50`, `SBRT = 0xFFFB`, `SFINE = 0x0C`, `MAPPING` untouched |
| P0.2      | out while sending | driven low for the whole of each frame to the radio, then released (input, latch high) |
| P4.4      | in, no pull-up   | high on USB power (debounced x3, as stock). Drives P7.6 |
| P7.4/P4.5 | in, pull-up      | 3-position mode switch, debounced x10 in `0x84CF`: P7.4 low = 2.4G, P4.5 low = Bluetooth, both high = wired. **Never drive these.** |
| P4.7      | in, no pull-up   | radio ready: frames go out only while it is high, and the module holds it low while it answers |
| P7.6      | out              | low on USB power, high on battery (as stock)                  |
| P7.7      | in, pull-up      | charger CHRG: low while charging (20 samples on, 200 off, as stock) |
| P0.3/P0.4/P0.7, P7.5 | out   | not identified yet                                            |

The stock reset init is at `0xA81B` (`PxCR`/`PxPCR`/`Px` values) and the sleep parking routine is at `0x006E`.

### Sleep

Stock radio sleep (`0x7D51`), which SMK follows (`user_sleep.c`):
1. Radio sleep frames (`01 0C 08 07`, then `01 0B 00` while connected, `01 0B 01` otherwise), with 200 ms before and 20 ms around them.
2. UART off.
3. Park (`0x006E`): the 15 key columns and P4.6 are driven low; the rows (P7.0-P7.3, P5.3, P5.4) stay inputs with pull-ups. P0.0, P0.1, the encoder (P0.5/P0.6), the mode switch (P7.4, P4.5) and CHRG (P7.7) are driven low with their pull-ups off; P0.7 high, P7.6 low.
4. INT4 armed on the rows: `IENC = 0xF3`, `EXF0 = 0x40`. Then power-down.

On wake, stock drives P0.2 low for 20 ms to rouse the module. While connected, stock sleeps after `0x0321` x 30 s, and only when that is non-zero. Nothing in the firmware writes it directly, so by default it never sleeps while connected; presumably the vendor app sets it. When not connected, stock sleeps after 10-60 s (`0x0C30` x 10 s), depending on the state. SMK sleeps only on battery in a radio position and never while connected, after SMK's default timeout (21000 LED frames, ~2 min 50 s here).

### Battery level

The radio module reports a raw reading in its status frames: about 972 for a full battery at rest,
and 20-25 more while charging. Stock turns it into percent with a straight line,
`(raw - 715) * 10 / 22`, which stays at 100 % down to 935. SMK follows a lithium discharge curve
instead (`battery_curve_raw` in `kb.c`), scaled from the full reading; its lower part has not been
measured on the board.

### Interrupt vectors in use

Timer2 `0xA49E`, INT4 `0xEF69`, INT3 `0xEF6F`, INT2 `0xEF75`, USB `0xAC83`, PWM0 `0x6E45` (LED + matrix
multiplex), PWM1 `0xEDF8`, PWM2 `0xEE0C`, PWM4 `0x83A3`, EUART0 `0xA50B`.

## Radio module protocol

Recovered from the stock firmware; `src/peripherals/rf_uart` implements it.

### Link

EUART mode 1 on P5.5 (TXD) / P5.6 (RXD): `SCON = 0x50`, `SBRTH:SBRTL = 0xFFFB` (SBRT 5),
`SFINE = 0x0C`, which is Fsys / 92, about 261 kbaud at 24 MHz. `PCON.SSTAT` is set afterwards, so
SCON[7:5] read as the error flags, which the interrupt (`0xA50B`) clears.

The keyboard starts a frame only while P4.7 is high and no frame is in flight, and drives P0.2
low until the last byte has left (`0xAB32`). The module holds P4.7 low while it sends, and the
timer interrupt (`0x6FDA`) treats P4.7 going high as the end of the frame it received.

Every frame ends in a checksum, `0x55 - sum(other bytes)`.

### Keyboard to module

Frames start with `01`; then the command.

| Frame | Length | Meaning |
| --- | --- | --- |
| `01 01 pair link 00 ck` | 6 | select link: 0 = 2.4G, 1-3 = Bluetooth slot; `pair = 1` starts pairing on it |
| `01 02 mods k0..k4 00 bitmap[16] 00x4 ck` | 30 | keyboard: bit *n* of the bitmap is usage *n* (0-127) |
| `01 03 consL consH sys mouse[7] ck` | 13 | consumer usage, system bits (Power Down / Sleep / Wake Up), mouse report |
| `01 06 00 00 00 ck` | 6 | status request; sent about once a second |
| `01 08 13 0A 01 00 04 05/07 v ... ck` | 23 | vendor-driver data (battery report and similar); not needed |
| `01 09 type len name[17] 00.. ck` | 32 | Bluetooth name: type 0 = the BT 5.0 name, 1 = the BT 3.0 name (stock `LB Hi75C Pro 5.0 `). At most 17 characters: longer names come out cut. Each slot advertises twice, as Bluetooth LE (the 5.0 name) and classic (the 3.0 name), with separate addresses. The module keeps one name of each for all slots, so SMK resends both (`Hi75C Pro BTn 5.0` / `3.0`) before selecting or pairing a slot. Names sent while the module idles (after `0E`) are ignored |
| `01 0B arg 00 00 ck` | 6 | sleep: 0 while connected (after `01 0C 08 07`), 1 otherwise |
| `01 0C lo hi 00 ck` | 6 | sent as `08 07` before sleeping while connected |
| `01 0D level 00 00 ck` | 6 | battery level 0-100 for the host, when it changes. Stock derives it from the status reading: `(raw - 715) * 10 / 22`, clamped, moved 1 % at a time towards it (up only on USB, down only on battery), 99 % while charging |
| `01 0E 00 00 00 ck` | 6 | the keyboard went wired: the module idles (reports link `0A`) |
| `01 F0 00 00 00 ck` | 6 | acknowledges a type-03 frame from the module |

Stock follows every key release with three `k0 = 01` (ErrorRollOver) / empty report pairs, as
SMK's BK3632 driver does.

### Module to keyboard

| Frame | Meaning |
| --- | --- |
| `02 06 00 led link state batL batH x ck` (ck over bytes 0-8) | status: host LEDs (bit 0 Num, 1 Caps, 2 Scroll), current link, link state (0 idle, 1 pairing, 2 reconnecting, 3 connected, as observed on the hardware), 16-bit battery reading |
| `03 ...` | request, answered with `01 F0` |
| `08 ...` (ck at byte 21) | vendor-driver configuration relayed by the dongle |

Whenever a status frame shows another link than the selected one, or state 0, stock sends the
link command again.

### Stock key functions (Fn layer, `KB.ini` and the switch at `0x4183`)

| Key | Function |
| --- | --- |
| Fn+1 / 2 / 3 | Bluetooth slot (switch on Bluetooth): tap selects, hold 3 s pairs |
| Fn+` | 2.4G (switch on 2.4G): hold 3 s pairs the dongle |
| Fn+Esc | hold 3 s: factory reset (SMK: lighting defaults, Bluetooth slot 1, Win lock off; pairings are kept) |
| Fn+LWin | Win lock (SMK: the LWin key shows red; not saved) |
| Fn+G | hold 8 s: sends `01 04 03` (purpose unknown) |
| Fn+knob press | SMK only: knob lighting on/off (the purple glow and the confirm flashes; saved) |
