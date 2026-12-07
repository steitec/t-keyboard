# T-Keyboard

Abwärtskompatible Firmware für den ESP32-C3, der die Tastatur des LilyGO T-Deck steuert.
Sie verhält sich für Meshtastic & Co. wie die Original-Firmware und bietet zusätzlich
Schlaf-/Weckbefehle für die Beleuchtung, einen Ereignismodus (Drücken/Loslassen) und eine
Versionsabfrage.

## Bauen und Testen

```
pio test -e native     # gesamte Logik, ohne Hardware
pio run -e c3          # Firmware für den ESP32-C3
```
