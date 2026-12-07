# T-Keyboard – I2C-Protokoll

Die Tastatur ist ein I2C-Slave an Adresse **0x55** (beim T-Deck: SDA GPIO18, SCL GPIO8 des
ESP32-S3; vorher `BOARD_POWERON` GPIO10 auf HIGH). Es gibt keine Interrupt-Leitung: Der
Master fragt regelmäßig ab (z. B. alle 5–15 ms).

## Befehle (Schreiben)

| Befehl | Argument | Wirkung | seit |
|---|---|---|---|
| `0x01` | Helligkeit 0–255 | Beleuchtung setzen (0 = aus) | Original |
| `0x02` | Helligkeit 31–255 | Helligkeit, die ALT+B verwendet, wenn mit `0x01` 0 gesetzt wurde | Original |
| `0x03` | – | Raw-Modus | Original |
| `0x04` | – | Standardmodus (Zeichen) | Original |
| `0x05` | – | Schlafen: Helligkeit merken, Licht aus | neu (v1) |
| `0x06` | – | Aufwachen: gemerkte Helligkeit wiederherstellen | neu (v1) |
| `0x07` | – | Ereignismodus (Drücken/Loslassen) | neu (v1) |
| `0x08` | – | Versionsabfrage: der nächste Lesezugriff liefert `0xC3 0x01` (ein Moduswechsel verwirft die Antwort) | neu (v1) |

**Zwischen Schreiben und Lesen immer eine STOP-Bedingung senden** (Arduino:
`Wire.endTransmission()` bzw. `endTransmission(true)`, nicht `false`). Bei einem Repeated
Start beantwortet der I2C-Slave des Arduino-ESP32-Cores 2.0.17 den Lesezugriff, bevor er den
geschriebenen Befehl verarbeitet hat. Meshtastic und die Original-Beispiele senden STOP.

Mehrere Befehle dürfen in einer Übertragung stehen (z. B. `0x01 0x80 0x05`). Unbekannte
Bytes werden ignoriert. Jeder Moduswechsel (`0x03`, `0x04`, `0x07`) leert die Warteschlange.

### Schlafen und Aufwachen

- `0x01` im Schlaf speichert nur den Wert für das Aufwachen, das Licht bleibt aus.
- ALT+B (Standard- und Raw-Modus) beendet den Schlaf und schaltet das Licht ein. So bleibt
  die Taste benutzbar, wenn die App, die `0x05` gesendet hat, nicht mehr läuft.
- Tasten werden im Schlaf weiter gemeldet. Die App entscheidet, ob ein Tastendruck weckt.
- Doppeltes `0x05` oder `0x06` ohne vorheriges `0x05` hat keine Wirkung.

## Lesen

| Modus | Bytes je Lesezugriff | Inhalt |
|---|---|---|
| Standard (Start) | 1 | nächstes Zeichen, `0x00` = keines |
| Raw | 5 | je Spalte ein Byte, Bit r = Zeile r gedrückt (entprellt) |
| Ereignis | 1 | nächstes Ereignis, `0x00` = keines |
| nach `0x08` | 2 | `0xC3 0x01` (einmalig, danach wieder wie im Modus) |

Zeichen im Standardmodus sind wie bei der Original-Firmware von LilyGO: Buchstaben, Shift
= Großbuchstabe (−32), SYM = Symbolebene, ENTER `0x0D`, BACKSPACE `0x08`, ALT+C `0x0C`,
ALT+B schaltet die Beleuchtung. Anders als im Original gehen bei schnellem Tippen keine
Zeichen mehr verloren (Warteschlange mit 32 Plätzen).

### Ereignisse

```
Bit 7     : 1 = losgelassen, 0 = gedrückt
Bit 0..6  : Tastennummer + 1 (1..35)
0x7F      : Überlauf – Ereignisse gingen verloren; Zustand ggf. per Raw-Modus neu holen
```

Beim Einschalten des Ereignismodus kommt für jede schon gehaltene Taste zuerst ein
Drück-Ereignis. ALT+B und ALT+C wirken im Ereignismodus nicht; alle Tasten, auch Shift,
SYM und ALT, sind gewöhnliche Tasten.

### Tastennummern

| Nr. | Taste | Nr. | Taste | Nr. | Taste | Nr. | Taste | Nr. | Taste |
|---|---|---|---|---|---|---|---|---|---|
| 0 | Q | 7 | E | 14 | R | 21 | U | 28 | O |
| 1 | W | 8 | S | 15 | G | 22 | H | 29 | L |
| 2 | SYM | 9 | D | 16 | T | 23 | Y | 30 | I |
| 3 | A | 10 | P | 17 | Shift rechts | 24 | Enter | 31 | Backspace |
| 4 | ALT | 11 | X | 18 | V | 25 | B | 32 | $ |
| 5 | Leertaste | 12 | Z | 19 | C | 26 | N | 33 | M |
| 6 | Mikrofon | 13 | Shift links | 20 | F | 27 | J | 34 | K |

## Beispiel (Arduino, Master)

```cpp
#include <Wire.h>
constexpr uint8_t KB = 0x55;

static void kbSend(uint8_t cmd) {
    Wire.beginTransmission(KB);
    Wire.write(cmd);
    Wire.endTransmission();
}

// true, wenn die neue Firmware läuft; sonst nur Zeichen lesen wie bisher
bool kbHasNewFirmware() {
    kbSend(0x08);
    uint8_t b[2] = {};
    if (Wire.requestFrom(KB, (uint8_t)2) != 2) return false;
    b[0] = Wire.read();
    b[1] = Wire.read();
    return b[0] == 0xC3 && b[1] >= 0x01;
}

void kbSleep() { kbSend(0x05); }   // zusammen mit dem Bildschirm abschalten
void kbWake()  { kbSend(0x06); }   // zusammen mit dem Bildschirm einschalten

// Ereignismodus: einmal kbSend(0x07); dann regelmäßig aufrufen
// Rückgabe 0 = nichts, sonst Ereignisbyte (siehe oben)
uint8_t kbReadEvent() {
    if (Wire.requestFrom(KB, (uint8_t)1) != 1) return 0;
    return Wire.read();
}
```

Mit der Original-Firmware liefert die Versionsabfrage ein Zeichen oder `0x00`, nie `0xC3`.
Eine App kann also gefahrlos prüfen und sonst beim Ein-Zeichen-Lesen bleiben.
