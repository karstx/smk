# Leobog Hi75 (Wired)

## Specs

- MCU: SH68F90A ([SH68F90](../platforms/sh68f90.md))
- USB VID:PID: `258a:010c`
- Stock ISP Bootloader MD5: `3e0ebd0c440af5236d7ff8872343f85d`
- Matrix: 6x15 active-low column scan
  - Rows (pulled-up inputs): `P7.0`, `P7.1`, `P7.2`, `P7.3`, `P5.3`, `P5.4`
  - Columns (outputs): `P6.0`–`P6.7`, `P5.0`–`P5.2`, `P5.7`, `P4.0`, `P4.2`, `P4.3`
- Rotary Encoder: `P0.5` / `P0.6` quadrature inputs with pull-ups; push switch at `(0, 14)`
- Wireless: None (wired-only variant)

## SMK Supported Features

- [x] Key Scan (6x15 ANSI, NKRO, `S+M+K` SMK bootloader)
- [x] Rotary Encoder (volume up/down + mute)
- [ ] RGB Backlight (stock uses PWM `P1`/`P2`/`P3` `0x3f` + `P0.2`/`P0.3`/`P0.4` enables; not yet wired to SMK indicator engine)
- [ ] Sleep (`USER_SLEEP_NONE`)

## Verification Notes

Hardware pinout and 6x15 matrix table were verified by disassembling a `sinowisp` stock firmware dump (`61440` bytes, bootloader MD5 `3e0ebd0c440af5236d7ff8872343f85d`) from a wired Leobog Hi75 (`"Hi75 3.0 Hi75 5.0 "`).
