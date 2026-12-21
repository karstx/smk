<div align="center">
  <img src="https://github.com/karstx/smk/assets/498906/30535a69-47a5-4229-8e08-fe2a840d8355" alt="SMK" />
</div>

# SMK - Small (device) Mechanical Keyboard Firmware

[![Build](https://github.com/karstx/smk/actions/workflows/build.yml/badge.svg)](https://github.com/karstx/smk/actions/workflows/build.yml) [![](https://img.shields.io/badge/discord-SMK-blue)](https://discord.gg/SZFBDBuxrK)

This is a keyboard firmware targeting SinoWealth 8051-based devices.

The S (Small) in SMK comes from this firmware using [SDCC](https://sdcc.sourceforge.net/) to build itself.

## ⚠️ WARNING ⚠️

You can very easily end up with a bricked device if the written firmware can't jump back into ISP mode, so before testing or modifying it, it's best to have a full dump of your stock firmware and a [programming tool](#programming-tools) that can write it back.

SMK ships [its own ISP bootloader](docs/bootloader.md), which takes that failure mode away: holding **S + M + K** while plugging the board in gets you into ISP mode whatever the firmware above it does. It has to go in over the programming interface once, and from then on the device is recoverable without opening the case.

## Supported Devices

| Keyboard | MCU | Wireless | Extra | Details |
| -------- | --- | -------- | ----- | ------- |
| NuPhy Air60 v1 | SH68F90A / BYK916 | 2.4G, BT (BDR+BLE) | | [Details](docs/keyboards/nuphy-air60.md) |
| E-YOOSO Z11 | SH68F90A / BYK901 | N/A | | [Details](docs/keyboards/eyooso-z11.md) |
| Genesis Thor 300 | SH68F881 / BYK801 | N/A | | [Details](docs/keyboards/genesis-thor-300.md) |
| CIY X77 | SH68F89 / BYK816 | N/A | External 24Cxx EEPROM | [Details](docs/keyboards/ciy-x77.md) |

## Programming Tools

| Tool | Hardware | Interface | Notes |
| ---- | -------- | --------- | ----- |
| [sinowisp](https://github.com/karstx/sinowisp) | None, just USB | ISP | Writes the application through the board's ISP bootloader (stock or SMK's). Cannot write to the bootloader region, so it can't recover a board whose bootloader is gone or unreachable. |
| [sinodude](https://github.com/karstx/sinodude) + [sinodude-serial](https://github.com/karstx/sinodude/tree/main/firmware) | Arduino Nano (ATmega328P/PB) | ICP | Open source. Reads and writes the whole flash, including the bootloader. Used by the `*_full_flash` targets by default. |
| [sinodude](https://github.com/karstx/sinodude) + SinoLink | SinoWealth SinoLink dongle | ICP | Same as above, through the vendor's dongle. Select it with `-Dicp_programmer=sinolink`. |
| ProWriter + SinoLink | SinoWealth SinoLink dongle | ICP | SinoWealth's own Windows tool. Write `<board>_<layout>_full.hex` with it. |

Also: [ISP bootloader](docs/bootloader.md). Platform notes: [SH68F90 / SH68F90A](docs/platforms/sh68f90.md), [SH68F881](docs/platforms/sh68f881.md), [SH68F89](docs/platforms/sh68f89.md).

## Developing

### Prerequisites

#### Nix

Currently, this project is primarily developed with the help of [Nix](https://nixos.org/) and Nix flakes. Please consider using Nix and the provided [flake](https://github.com/karstx/smk/blob/master/flake.nix) to automatically set up a reproducible development environment.

With Nix installed and flakes enabled, use `nix develop` or [direnv](https://direnv.net/) to enter a shell with all prerequisites installed.

### Building & Flashing

Each keyboard layout has a cross-file under [`cross-file/`](cross-file), named `<keyboard>_<layout>.ini`, that configures a build directory for just that keyboard and layout:

```sh
meson setup build --cross-file cross-file/nuphy-air60_default.ini # configure for nuphy-air60, default layout
meson compile -C build                                            # build its firmware
meson compile -C build nuphy-air60_default_flash                  # write it to the device via sinowisp
```

The same build produces `nuphy-air60_boot.hex` (SMK's ISP bootloader) and
`nuphy-air60_default_full.hex` (bootloader plus firmware), and
`nuphy-air60_default_full_flash` writes that over ICP with
[sinodude](https://github.com/karstx/sinodude). See
[docs/bootloader.md](docs/bootloader.md).

To build every keyboard and layout at once, as CI does, use the toolchain-only cross-file instead:

```sh
meson setup build --cross-file cross-file/sdcc-mcs51.ini
```

With that file, `-Dkeyboard=<name>` and `-Dkeyboard_layout=<name>` narrow the build the same way the presets do. Give
each configuration its own build directory if you work on several boards.

The build needs meson 1.13 or newer, the first release that drives SDCC as a C
compiler; the flake provides it. The cross-files expect `sdcc`, `sdar` and
`packihx` on `PATH`.

### Debug Console

Debug builds ship their log output as HID reports. `smk-console` ([tools/smk-console](tools/smk-console)) prints them, and runs on Linux, macOS and Windows:

```sh
cargo run --release --manifest-path tools/smk-console/Cargo.toml               # defaults to 05ac:024f (nuphy-air60)
cargo run --release --manifest-path tools/smk-console/Cargo.toml -- 258a:002a  # eyooso-z11
cargo run --release --manifest-path tools/smk-console/Cargo.toml -- 258a:001f  # genesis-thor-300
cargo run --release --manifest-path tools/smk-console/Cargo.toml -- 258a:0016  # ciy-x77
```

It picks devices up and drops them as they are plugged and unplugged, so it can be left running across a reflash. On Linux the `/dev/hidraw*` node needs a udev rule, or `sudo`.
