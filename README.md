# T-Keyboard

[![License](https://img.shields.io/github/license/steitec/t-keyboard)](LICENSE)
[![Hardware](https://img.shields.io/badge/hardware-LilyGO%20T--Deck-blue)](https://lilygo.cc/products/t-deck)
[![ESP32-C3](https://img.shields.io/badge/chip-ESP32--C3-orange)](https://www.espressif.com/en/products/socs/esp32-c3)
[![PlatformIO](https://img.shields.io/badge/build-PlatformIO-ff7f00)](https://platformio.org)
[![Status](https://img.shields.io/badge/status-tested%20on%20device-brightgreen)](CHANGELOG.md)
[![Wiki](https://img.shields.io/badge/docs-wiki-informational)](https://github.com/steitec/t-keyboard/wiki)

Backward-compatible firmware for the ESP32-C3 that drives the keyboard of the LilyGO T-Deck.
For Meshtastic and other programs it behaves like LilyGO's original firmware. On top of that
it offers:

- **sleep/wake** for the keyboard backlight (`0x05`/`0x06`), so apps can switch it off and on
  together with the screen,
- an **event mode** (`0x07`) with press and release of every key, also several at once,
- a **version query** (`0x08`),
- debouncing and a queue, so nothing is lost when typing fast.

Protocol for app developers: [docs/PROTOCOL.md](docs/PROTOCOL.md). A driver for your app that also
works with the original firmware: [examples/app-integration](examples/app-integration) (explained in the
[wiki](https://github.com/steitec/t-keyboard/wiki/Using-it-in-your-app)). Changes: [CHANGELOG.md](CHANGELOG.md).
Guides in the [wiki](https://github.com/steitec/t-keyboard/wiki).

## T-Keyboard vs. the original firmware

| | LilyGO original firmware | T-Keyboard |
|---|---|---|
| Meshtastic and existing apps | ✅ | ✅ same characters, same commands `0x01`–`0x04` |
| Raw mode, ALT+B, ALT+C | ✅ | ✅ unchanged |
| Typing fast | ❌ buffer for **one** character: the next key press overwrites a character the S3 has not fetched yet | ✅ queue of 32 characters, nothing is lost |
| Several keys in the same scan | ❌ only the last one arrives | ✅ each arrives exactly once |
| Debouncing | ❌ none: a bouncing contact can type a character twice | ✅ 5 ms per key |
| Scan rate | ⚠️ about 35 ms per pass (1 ms wait per key) | ✅ every 1 ms |
| Raw mode values | ⚠️ not debounced | ✅ debounced |
| Brightness command `0x01` | ❌ bug: it also swallows the next byte, so in `0x01 0x80 0x05` the `0x05` is lost | ✅ fixed |
| Backlight off/on with the screen | ❌ the app must remember the brightness and set it again | ✅ sleep `0x05` / wake `0x06`, the keyboard remembers it |
| Press **and** release of every key (games, Shift/SYM/ALT alone) | ❌ only by polling raw mode and comparing yourself; a short tap between two polls is lost | ✅ event mode `0x07`, also several keys at once, overflow marker |
| Detect the firmware | ❌ not possible | ✅ version query `0x08` → `0xC3 0x01` |
| Automated tests | ❌ none | ✅ unit tests for all logic (`pio test -e native`) |

✅ works · ⚠️ works with limits · ❌ missing or faulty

What speaks for the original: it is pre-installed, and changing it means opening the T-Deck and
flashing over serial (mind the antenna warning below). An app written for T-Keyboard still runs
with the original firmware: it detects it with `0x08` and falls back to characters
([examples/app-integration](examples/app-integration)).

## Build and test

```
pio test -e native     # all logic, no hardware
pio run -e c3          # firmware for the ESP32-C3 -> .pio/build/c3/firmware.bin
```

## Wiring (USB-TTL adapter, e.g. CP2102)

> **⚠ Antenna: plug the LoRa antenna back in before flashing.** To open the T-Deck you have to
> unplug the antenna – but flashing needs the T-Deck **switched on**, and while the C3 is flashed
> the S3 keeps running its own firmware. If that firmware transmits over LoRa (e.g. Meshtastic),
> the SX1262 is damaged. So the antenna (or a 50 Ω dummy load) must be connected **whenever the
> T-Deck has power: while flashing, testing and every power-cycle** – also with the case open.
> This happened to us: our T-Deck was flashed with the antenna unplugged, and its LoRa radio is
> defective since then. A test next to a second Meshtastic device does not show it, because a
> damaged receiver still hears a node a few centimetres away. The wiki page
> [Flashing step by step](https://github.com/steitec/t-keyboard/wiki/Flashing-step-by-step)
> describes exactly how the first flash went.

The C3's USB pins (GPIO18/19) are keyboard rows, so it is flashed over serial. The
connections for this have **no labels** on the board. They are on the right-hand side, below the
microphone, in this order from top to bottom: TX(21), RX(20), IO09(Boot), RST, GND, VCC.

| Adapter | Keyboard header |
|---|---|
| TXD | RX (GPIO20) |
| RXD | TX (GPIO21) |
| GND | GND |
| 3V3 | leave open (see below) |
| +5V | **never connect** |

The adapter must use 3.3 V logic levels (a CP210x always does; check a CH340 with a multimeter
on TXD).

**Power:** VCC on the header is the T-Deck's 3.3 V rail. Feeding it from the adapter powers the
whole T-Deck (S3, display), which is more than a typical adapter's 3V3 pin can supply. Instead,
power the T-Deck from its own USB-C, **switched on**, with the battery disconnected, and connect
only TXD, RXD and GND. Never power from both sides at once. While the T-Deck is switched off,
the C3 is partly powered through the adapter's TXD line and keeps resetting (a flood of
`ESP-ROM:` banners on the console); this is harmless, but do not leave it like that for long.

**Boot mode:** the adapter has no DTR/RTS, so enter the bootloader by hand. Holding loose wire
ends together is not reliable enough; it worked like this:

1. T-Deck off.
2. Twist the wires from IO09 and GND firmly together (or use a clip).
3. T-Deck on. The C3 now waits in the bootloader.
4. Untwist IO09 only after flashing. Then switch the T-Deck off and on again to start the firmware.

At 115200 baud the ROM confirms the mode:
`rst:0x1 (POWERON),boot:0x5 (DOWNLOAD(USB/UART0/1))` followed by `waiting for download`.
`boot:0xc`/`0xd`/`0xf (SPI_FAST_FLASH_BOOT)` means GPIO9 was not low during power-up. While the
original firmware runs, it prints `onRequest` for every I2C poll; esptool then fails with
`Invalid head of packet (0x6F)`.

Tapping RST to GND does reset the C3, but loose wires bounce and give several resets in a row,
so the power-cycle method above is easier.

## esptool

The commands below use the esptool that ships with PlatformIO (v4.5.1; it does not know
`read_flash ... ALL`). Because there is no DTR/RTS, every call needs
`--before no_reset --after no_reset`:

```
ESPTOOL="$HOME/.platformio/penv/bin/python $HOME/.platformio/packages/tool-esptoolpy/esptool.py \
  --chip esp32c3 --port /dev/ttyUSB0 --baud 460800 --before no_reset --after no_reset"
```

## Back up the original firmware (before the first flash!)

The keyboard C3 has 4 MB of flash (Winbond, ID ef/4016):

```
$ESPTOOL flash_id
$ESPTOOL read_flash 0 0x400000 original-backup.bin
$ESPTOOL read_flash 0 0x400000 verify-read.bin
cmp original-backup.bin verify-read.bin && echo OK
```

The first byte of a good backup is `0xE9`. Do not put the backup into the repository.

## Flash

With the C3 in the bootloader, either the single image from the
[latest release](https://github.com/steitec/t-keyboard/releases):

```
$ESPTOOL write_flash 0x0 t-keyboard-0.1.0-full.bin
```

or your own build:

```
pio run -e c3
$ESPTOOL write_flash -z --flash_mode dio --flash_freq 80m --flash_size 4MB \
  0x0     .pio/build/c3/bootloader.bin \
  0x8000  .pio/build/c3/partitions.bin \
  0xe000  $HOME/.platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin \
  0x10000 .pio/build/c3/firmware.bin
```

Then untwist IO09, switch the T-Deck off and on, and watch the log:

```
pio device monitor -e c3 --port /dev/ttyUSB0      # log: start, mode, brightness
```

A good start prints `T-Keyboard start`, then `mode <n> asleep <n>` once the S3 talks to it.

Back to the original firmware (bootloader mode as above):

```
$ESPTOOL write_flash 0 original-backup.bin
```

## Testing on the device

`tools/s3-tester/` is a small program for the T-Deck (ESP32-S3). It checks the keyboard's
answers at 100 and 400 kHz, switches the backlight for a visual check and then shows events and
characters for 20 s each. Output on the USB console (115200).

```
cd tools/s3-tester && pio run      # .pio/build/s3-tester/firmware.bin
```

Install it like the other apps, e.g. in T-Boot via **SD** → file → slot, or with
`esptool.py --chip esp32s3 write_flash 0x1A0000 .pio/build/s3-tester/firmware.bin` (slot 1).

## Layout

```
src/core/   logic without hardware: debouncing, original characters, backlight, protocol
src/hw/     matrix scanning, I2C slave
src/main.cpp
test/       Unity tests (pio test -e native)
tools/s3-tester/   test program for the T-Deck
examples/app-integration/   driver + example app for your own T-Deck app
docs/reference/    LilyGO's original firmware (MIT), the reference for compatibility
```

## License

MIT, see [LICENSE](LICENSE). The file `docs/reference/Keyboard_ESP32C3_original.ino` is under the
MIT license (© Shenzhen Xin Yuan Electronic Technology Co., Ltd).
