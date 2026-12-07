# Changelog

Änderungen von T-Keyboard, der Firmware für den Tastatur-Controller (ESP32-C3) des LilyGO T-Deck.
Releases sind Git-Tags `vMAJOR.MINOR.PATCH`. Die Protokollversion (Antwort auf `0x08`) steigt nur,
wenn sich das I2C-Protokoll ändert.

## 0.1.0 – unveröffentlicht

Noch nicht auf dem Gerät getestet (Programmierkabel fehlt noch).

- Erste Version, abwärtskompatibel zur Original-Firmware von LilyGO (Stand Juni 2025): gleiche Zeichen,
  Befehle `0x01`–`0x04`, Raw-Modus, ALT+B / ALT+C. Meshtastic erkennt die Tastatur wie bisher.
- Neu: `0x05` Schlafen / `0x06` Aufwachen für die Tastaturbeleuchtung, damit Apps sie zusammen mit
  dem Bildschirm schalten können. ALT+B beendet den Schlaf.
- Neu: Ereignismodus `0x07` mit Drücken und Loslassen jeder Taste, auch bei mehreren gleichzeitig,
  Überlaufmarke `0x7F`.
- Neu: Versionsabfrage `0x08` (Antwort `0xC3 0x01`, Protokollversion 1).
- Entprellung und Warteschlange: Beim schnellen Tippen gehen keine Zeichen mehr verloren.
- Behoben gegenüber dem Original: `0x01` verschluckte das folgende Byte.
- S3-Testprogramm (`tools/s3-tester/`) und Protokollbeschreibung (`docs/PROTOCOL.md`).
