# T-Keyboard

[![License](https://img.shields.io/github/license/steitec/t-keyboard)](LICENSE)
[![Hardware](https://img.shields.io/badge/hardware-LilyGO%20T--Deck-blue)](https://lilygo.cc/products/t-deck)
[![ESP32-C3](https://img.shields.io/badge/chip-ESP32--C3-orange)](https://www.espressif.com/en/products/socs/esp32-c3)
[![PlatformIO](https://img.shields.io/badge/build-PlatformIO-ff7f00)](https://platformio.org)
[![Status](https://img.shields.io/badge/status-not%20yet%20tested%20on%20device-yellow)](CHANGELOG.md)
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

## Build and test

```
pio test -e native     # all logic, no hardware
pio run -e c3          # firmware for the ESP32-C3 -> .pio/build/c3/firmware.bin
```

## Wiring (USB-TTL adapter, e.g. CP2102)

The C3's USB pins (GPIO18/19) are keyboard rows, so it is flashed over serial:

| Adapter | Keyboard C3 |
|---|---|
| TXD | GPIO20 (RX) |
| RXD | GPIO21 (TX) |
| GND | GND |
| 3V3 | 3V3 (only when the T-Deck is switched off) |

**Never connect +5V to the board.** The adapter has no DTR/RTS, so enter boot mode by hand:
hold GPIO9 to GND, briefly tap EN to GND, release GPIO9.

## Back up the original firmware (before the first flash!)

```
esptool.py --chip esp32c3 --port /dev/ttyUSB0 flash_id
esptool.py --chip esp32c3 --port /dev/ttyUSB0 read_flash 0 ALL original-backup.bin
```

Do not put the backup into the repository.

## Flash

```
pio run -e c3 -t upload --upload-port /dev/ttyUSB0
pio device monitor -e c3 --port /dev/ttyUSB0      # log: start, mode, brightness
```

Back to the original firmware:

```
esptool.py --chip esp32c3 --port /dev/ttyUSB0 write_flash 0 original-backup.bin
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
