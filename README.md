# T-Keyboard

[![License](https://img.shields.io/github/license/steitec/t-keyboard)](LICENSE)
[![Hardware](https://img.shields.io/badge/hardware-LilyGO%20T--Deck-blue)](https://lilygo.cc/products/t-deck)
[![ESP32-C3](https://img.shields.io/badge/chip-ESP32--C3-orange)](https://www.espressif.com/en/products/socs/esp32-c3)
[![PlatformIO](https://img.shields.io/badge/build-PlatformIO-ff7f00)](https://platformio.org)
[![Status](https://img.shields.io/badge/status-noch%20nicht%20am%20Ger%C3%A4t%20getestet-yellow)](CHANGELOG.md)
[![Wiki](https://img.shields.io/badge/docs-wiki-informational)](https://github.com/steitec/t-keyboard/wiki)

Abwärtskompatible Firmware für den ESP32-C3, der die Tastatur des LilyGO T-Deck steuert.
Für Meshtastic und andere Programme verhält sie sich wie die Original-Firmware von LilyGO.
Zusätzlich bietet sie:

- **Schlafen/Aufwachen** der Tastaturbeleuchtung (`0x05`/`0x06`), damit Apps sie zusammen
  mit dem Bildschirm aus- und einschalten können,
- einen **Ereignismodus** (`0x07`) mit Drücken und Loslassen jeder Taste, auch bei
  mehreren gleichzeitig,
- eine **Versionsabfrage** (`0x08`),
- Entprellung und eine Warteschlange, damit beim schnellen Tippen nichts verloren geht.

Protokoll für App-Entwickler: [docs/PROTOCOL.md](docs/PROTOCOL.md). Änderungen: [CHANGELOG.md](CHANGELOG.md).
Anleitungen im [Wiki](https://github.com/steitec/t-keyboard/wiki).

## Bauen und Testen

```
pio test -e native     # gesamte Logik, ohne Hardware
pio run -e c3          # Firmware für den ESP32-C3 -> .pio/build/c3/firmware.bin
```

## Verkabelung (USB-TTL-Adapter, z. B. CP2102)

Die USB-Pins des C3 (GPIO18/19) sind Tastenzeilen, daher wird seriell geflasht:

| Adapter | Tastatur-C3 |
|---|---|
| TXD | GPIO20 (RX) |
| RXD | GPIO21 (TX) |
| GND | GND |
| 3V3 | 3V3 (nur wenn der T-Deck nicht eingeschaltet ist) |

**Niemals +5V an die Platine.** Der Adapter hat kein DTR/RTS, daher den Bootmodus von Hand:
GPIO9 auf GND halten, EN kurz auf GND tippen, GPIO9 loslassen.

## Original-Firmware sichern (vor dem ersten Flashen!)

```
esptool.py --chip esp32c3 --port /dev/ttyUSB0 flash_id
esptool.py --chip esp32c3 --port /dev/ttyUSB0 read_flash 0 ALL original-backup.bin
```

Die Sicherung nicht ins Repo legen.

## Flashen

```
pio run -e c3 -t upload --upload-port /dev/ttyUSB0
pio device monitor -e c3 --port /dev/ttyUSB0      # Log: Start, Modus, Helligkeit
```

Zurück zur Original-Firmware:

```
esptool.py --chip esp32c3 --port /dev/ttyUSB0 write_flash 0 original-backup.bin
```

## Prüfen am Gerät

`tools/s3-tester/` ist ein kleines Programm für den T-Deck (ESP32-S3). Es prüft die
Antworten der Tastatur bei 100 und 400 kHz, schaltet die Beleuchtung zur Sichtprüfung und
zeigt danach je 20 s lang Ereignisse und Zeichen. Ausgabe über die USB-Konsole (115200).

```
cd tools/s3-tester && pio run      # .pio/build/s3-tester/firmware.bin
```

Installation wie die anderen Apps, z. B. in T-Boot über **SD** → Datei → Slot, oder per
`esptool.py --chip esp32s3 write_flash 0x1A0000 .pio/build/s3-tester/firmware.bin` (Slot 1).

## Aufbau

```
src/core/   Logik ohne Hardware: Entprellung, Original-Zeichen, Beleuchtung, Protokoll
src/hw/     Matrix-Abtastung, I2C-Slave
src/main.cpp
test/       Unity-Tests (pio test -e native)
tools/s3-tester/   Prüfprogramm für den T-Deck
docs/reference/    Original-Firmware von LilyGO (MIT), Maßstab für die Kompatibilität
```

## Lizenz

MIT, siehe [LICENSE](LICENSE). Die Datei `docs/reference/Keyboard_ESP32C3_original.ino` steht unter MIT-Lizenz
(© Shenzhen Xin Yuan Electronic Technology Co., Ltd).
