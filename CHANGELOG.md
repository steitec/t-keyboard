# Changelog

Changes of T-Keyboard, the firmware for the keyboard controller (ESP32-C3) of the LilyGO T-Deck.
Releases are git tags `vMAJOR.MINOR.PATCH`. The protocol version (reply to `0x08`) only goes up
when the I2C protocol changes.

## 0.1.0 – unreleased

Not yet tested on the device (the programming cable has not arrived yet).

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
