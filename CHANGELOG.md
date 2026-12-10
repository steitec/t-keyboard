# Changelog

Changes of T-Keyboard, the firmware for the keyboard controller (ESP32-C3) of the LilyGO T-Deck.
Releases are git tags `vMAJOR.MINOR.PATCH`. The protocol version (reply to `0x08`) only goes up
when the I2C protocol changes.

## Unreleased

- Docs: the antenna warning is stricter. Our T-Deck was switched on without its LoRa antenna
  while flashing, and its SX1262 LoRa radio is defective since then. The antenna is unplugged to
  open the T-Deck; plug it back in (or a 50 Ω dummy load) before flashing, because flashing needs
  the T-Deck switched on while the S3 keeps running its firmware.
  A Meshtastic test next to a second Meshtastic device does not show a damaged radio.
- Docs: the keyboard's serial connections have no labels on the board; their position (right-hand
  side, below the microphone, TX(21) at the top to VCC at the bottom) is described instead.

## 0.1.0 – 2026-12-09

Tested on the device (2026-12-09): boots, is switched to event mode by the S3 (T-64), every key
works, ALT+B switches the backlight, ALT+2 gives F2 in T-64, Meshtastic (original protocol) detects
the keyboard and receives the typed characters as before (only the keyboard was tested; the
LoRa radio turned out to be damaged, see Unreleased), fast typing loses no characters, several keys at once each arrive exactly once.

- Docs: flashing procedure as it worked on the device (power from the T-Deck's USB-C, boot mode
  by twisting IO09 to GND and power-cycling, `read_flash 0 0x400000` for PlatformIO's esptool).

- First version, backward compatible with LilyGO's original firmware (as of June 2025): same
  characters, commands `0x01`–`0x04`, raw mode, ALT+B / ALT+C. Meshtastic detects the keyboard
  as before.
- New: `0x05` sleep / `0x06` wake for the keyboard backlight, so apps can switch it together
  with the screen. ALT+B ends the sleep.
- New: event mode `0x07` with press and release of every key, also several at once, overflow
  marker `0x7F`.
- New: version query `0x08` (reply `0xC3 0x01`, protocol version 1).
- Debouncing and a queue: no characters are lost when typing fast.
- Fixed compared with the original: `0x01` swallowed the following byte.
- S3 test program (`tools/s3-tester/`) and protocol description (`docs/PROTOCOL.md`).
- Example driver for apps (`examples/app-integration/`): uses events and sleep/wake with the new
  firmware and falls back to characters with the original firmware.
