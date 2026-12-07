# T-Deck Tastatur-Firmware (ESP32-C3) – Design

Stand: 2026-12-07

## Zweck und Hintergrund

Die Tastatur des LilyGO T-Deck wird von einem eigenen ESP32-C3 gesteuert, der als
I2C-Slave (Adresse 0x55) am Bus des ESP32-S3 hängt. Die Original-Firmware von LilyGO
(`examples/Keyboard_ESP32C3/Keyboard_ESP32C3.ino` im Repo Xinyuan-LilyGO/T-Deck) liefert
pro Lesezugriff nur ein Zeichen und kennt weder Halten/Loslassen noch einen
Schlafzustand der Beleuchtung.

Ziel ist eine neue Firmware, die

1. **voll abwärtskompatibel** ist: Meshtastic und alle anderen Programme, die die
   Original-Firmware nutzen, laufen unverändert weiter;
2. **neue Befehle** anbietet, mit denen eigene Apps (t-64, t-SSH) die
   Tastaturbeleuchtung zusammen mit dem Bildschirm schlafen legen und wecken können;
3. einen **Ereignismodus** anbietet, in dem Apps Drücken und Loslassen jeder Taste
   einzeln erfahren, auch bei mehreren Tasten gleichzeitig.

Hauptnutzen: t-64 (C64-Emulator) simuliert heute gehaltene Tasten künstlich über eine
feste Anzahl Abfragen. Mit echten Drück-/Loslass-Ereignissen funktionieren Spiele,
Modifier-Kombinationen und Dauerfeuer richtig. t-SSH profitiert von
Modifier-Kombinationen. Die Synchronisierung von Bildschirm und Tastaturlicht
programmiert der Nutzer später selbst in seinen Apps. Diese Firmware muss nur die
Befehle dafür bereitstellen.

## Ziele

- Bitgenau gleiches Verhalten wie die Original-Firmware für alle bestehenden Befehle und
  für das Lesen von Zeichen im Standardmodus.
- Neue Befehle: Schlafen, Aufwachen, Ereignismodus, Versionsabfrage.
- Keine verlorenen Tastendrücke mehr, auch bei schnellem Tippen (Warteschlange statt
  einzelner Variable).
- Saubere Entprellung.
- Logik ohne Hardware auf dem PC testbar (das Programmierkabel ist noch unterwegs).

## Nicht-Ziele

- Keine automatische Erkennung, ob der Bildschirm aus ist. Der C3 sieht den
  Bildschirm nicht. Die App sagt es ihm per Befehl.
- Die Tastatur schaltet ihr Licht bei einem Tastendruck im Schlafzustand **nicht**
  selbst ein. Das Aufwachen kommt immer von der App (Entscheidung des Nutzers:
  Tastatur und Bildschirm sollen synchron laufen).
- Keine Änderungen an Meshtastic, t-64 oder t-SSH in diesem Projekt.
- Kein neues Tastaturlayout, keine Änderung der gelieferten Zeichen im Standardmodus.

## Anti-Ziele (wäre ein Fehlschlag, auch wenn es „funktioniert“)

- Meshtastic erkennt die Tastatur nicht mehr oder hält sie für den Akku-Chip BQ27220
  (siehe Kompatibilität unten).
- Ein Programm mit der Original-Ansteuerung bekommt andere Zeichen als vorher.
- Die Tastatur blockiert oder streckt den I2C-Bus (Clock-Stretching) so, dass
  Touch-Controller oder andere Geräte am Bus gestört werden.

## Rahmenbedingungen

### Hardware (aus der Original-Firmware übernommen)

| Funktion | GPIO |
|---|---|
| I2C SDA / SCL | 2 / 10 (Slave, Adresse 0x55, Original: 100 kHz) |
| Zeilen (Eingang, Pull-up) | 0, 3, 19, 12, 18, 6, 7 (7 Zeilen) |
| Spalten (nacheinander LOW getrieben) | 1, 4, 5, 11, 13 (5 Spalten) |
| Hintergrundbeleuchtung (PWM) | 9 (LEDC, 1 kHz, 8 Bit) |

Keine Interrupt-Leitung zum S3: Der Master muss abfragen. Die Tastatur wird über
`BOARD_POWERON` (GPIO10 des S3) mit Strom versorgt. Beim Deep Sleep des S3 kann sie
also stromlos werden und startet danach neu.

Hinweis: Der S3-Master (t-SSH) betreibt den Bus mit 400 kHz, die Original-Firmware
initialisiert den Slave mit 100 kHz. Beim ESP32-Slave ist der Frequenzparameter
unkritisch. Die Firmware muss bei beiden Takten funktionieren.

### Tastenbelegung (Original, `keyboard[spalte][zeile]`)

```
Spalte 0: q  w  SYM a  ALT ' '  MIC
Spalte 1: e  s  d   p  x   z    LSHIFT
Spalte 2: r  g  t   RSHIFT v c  f
Spalte 3: u  h  y   ENTER  b n  j
Spalte 4: o  l  i   BACKSP $ m  k
```

Symbolebene (solange SYM (0,2) gehalten wird):

```
Spalte 0: #  1  –  *  –  –  0
Spalte 1: 2  4  5  @  8  7  –
Spalte 2: 3  /  (  –  ?  9  6
Spalte 3: _  :  )  –  !  ,  ;
Spalte 4: +  "  -  –  –  .  '
```

### Verhalten der Original-Firmware, das erhalten bleiben muss

- **Lesen im Standardmodus:** 1 Byte. Das nächste Zeichen oder `0x00`, wenn keines
  vorliegt.
- **Zeichenbildung:** Shift (LSHIFT (1,6) oder RSHIFT (2,3) gehalten) zieht 32 vom
  Zeichen ab, auch auf der Symbolebene (Original-Eigenheit, bleibt bestehen).
  ENTER → `0x0D`, BACKSP → `0x08`, ALT+C → `0x0C`. ALT+B schaltet die Beleuchtung um
  und liefert kein Zeichen. Zeichen entstehen nur an der Druckflanke.
- **Befehle (Schreiben):**
  - `0x01 <duty>`: Helligkeit setzen (0–255). `duty > 0` heißt Licht an, `0` heißt aus.
  - `0x02 <duty>`: Standardhelligkeit für ALT+B setzen, nur wenn `duty > 30`.
  - `0x03`: Raw-Modus. Lesen liefert 5 Bytes, eines je Spalte, Bit r = Zeile r gedrückt.
  - `0x04`: Standardmodus (Zeichen).
- **Start:** Licht aus (Duty 0), ALT+B-Standardhelligkeit 127, Standardmodus.
- **ALT+B:** Ist das Licht an, wird es ausgeschaltet. Sonst wird die zuletzt per `0x01`
  gesetzte Helligkeit benutzt oder, wenn die 0 ist, die ALT+B-Standardhelligkeit.

### Referenz für „bitgenau gleich“

Maßstab ist die Upstream-Datei `examples/Keyboard_ESP32C3/Keyboard_ESP32C3.ino`,
Stand Commit `12f12f8` (2025-06-20), abgelegt unter
`docs/reference/Keyboard_ESP32C3_original.ino`. Bei Abweichungen zwischen den Tabellen
in diesem Dokument und dieser Datei gilt die Datei. Randfälle wie SYM + Taste mit
`NULL`-Eintrag, Shift+Leertaste oder ob ALT/MIC allein Zeichen erzeugen, werden aus
dem Code abgeleitet und als Tests festgeschrieben. Nach der Sicherung der
Gerätefirmware wird geprüft, ob auf dem Gerät tatsächlich dieser Stand läuft
(Festlegung des Designers).

### Kompatibilität mit Meshtastic (geprüft im Quellcode)

- Beim Bus-Scan schreibt Meshtastic auf 0x55 das Byte `0x04` und liest 1 Byte. **Nur
  wenn das Ergebnis 0 ist**, gilt das Gerät als T-Deck-Tastatur, sonst als Akku-Chip
  BQ27220. Die neue Firmware muss also nach `0x04` beim ersten Lesen `0x00` liefern,
  solange keine Taste gedrückt wurde. Das ist beim Start immer der Fall.
- Danach liest Meshtastic im Takt einzelne Bytes (`requestFrom(0x55, 1)`) und sendet
  **keine** Helligkeitsbefehle.

### Bekannte Fehler der Original-Firmware, die behoben werden

- `0x01` läuft ohne `break` in den Zweig von `0x02` weiter und verbraucht dabei ein
  weiteres Byte. Wird behoben. Bestehende Master senden nur 2 Bytes, sind also nicht
  betroffen.
- Keine Entprellung: wird ergänzt.
- Mehrere Zeichen in einem Abtastdurchgang: nur das letzte bleibt erhalten. Wird durch
  eine Warteschlange ersetzt. Für alte Master ändert sich dadurch nur, dass keine
  Zeichen mehr verloren gehen.

## Gewählter Ansatz: bestehenden Befehlssatz erweitern (Variante A)

### Betrachtete Varianten

| Variante | Kurz | Bewertung |
|---|---|---|
| **A: Befehlssatz erweitern** | `0x01`–`0x04` unverändert, neue Befehle ab `0x05` | **Gewählt.** Kollidiert mit nichts, was bestehende Master tun. Einfache Abfrage. |
| B: Registermodell (wie BBQ10-Tastatur) | erst Register schreiben, dann lesen | Sauberer, aber die Registernummern überschneiden sich mit den alten Befehlen (Meshtastic schreibt `0x04`). Knifflig, fehleranfällig. |
| C: nur Raw-Modus `0x03` nutzen | App erkennt Flanken selbst | Am wenigsten Firmware-Arbeit, aber kurze Tastendrücke zwischen zwei Abfragen gehen verloren, und jede App muss die Logik nachbauen. Schlafbefehle bräuchte es trotzdem. |

Der Nutzer hat **A** gewählt, mit **PlatformIO** (Arduino-Framework), passend zu
seinen anderen Projekten.

### Neue Befehle

| Befehl | Bedeutung |
|---|---|
| `0x05` | **Schlafen:** aktuelle Helligkeit merken, Licht aus. |
| `0x06` | **Aufwachen:** gemerkte Helligkeit wiederherstellen. |
| `0x07` | **Ereignismodus** einschalten (zurück mit `0x04` oder `0x03`). |
| `0x08` | **Versionsabfrage:** Der nächste Lesezugriff liefert 2 Bytes: Kennung `0xC3`, Protokollversion `0x01`. |

#### Schlafen / Aufwachen – Einzelheiten (Festlegungen des Designers)

- Der Schlafzustand ist ein eigenes Flag und unabhängig vom Modus.
- `0x05` im Schlaf: keine Wirkung (merkt sich nicht „0“ als Helligkeit).
- `0x06` ohne vorheriges Schlafen: keine Wirkung.
- `0x01 <duty>` im Schlaf: Der Wert wird als Wiederherstellungswert gespeichert, das
  Licht bleibt aus. So kann eine App die Helligkeit ändern, ohne den Schlaf zu brechen.
- ALT+B im Schlaf: beendet den Schlaf und schaltet das Licht ein (geändert nach dem Review: sonst wäre ALT+B tot, wenn der S3 nach `0x05` in ein Programm wie Meshtastic neu startet, das nie `0x06` sendet).
- Tasten werden im Schlaf normal abgetastet und gemeldet. So kann die App einen
  Tastendruck als Weckgrund nutzen.
- War das Licht vor `0x05` aus (Duty 0), bleibt es nach `0x06` aus.

#### Ereignismodus – Einzelheiten

- Jeder Lesezugriff liefert genau 1 Byte: das älteste Ereignis aus der Warteschlange
  oder `0x00`, wenn keine Ereignisse vorliegen. Abholen in Blöcken gibt es nicht, weil
  der Arduino-I2C-Slave die vom Master angeforderte Länge nicht kennt: Vorab
  bereitgestellte, aber nicht gelesene Ereignisse gingen sonst verloren
  (Korrektur nach Durchsicht der Original-Firmware).
- **Kodierung eines Ereignisbytes:** Bits 0–5 = Tastennummer + 1 (1–35), Bit 7 = 1
  bei Loslassen, 0 bei Drücken, Bit 6 = 0. Tastennummer = `spalte * 7 + zeile`.
  `0x00` heißt also nie „Taste“.
- **Überlauf:** Läuft die Warteschlange über, gehen neue Ereignisse verloren und das
  Sonderbyte `0x7F` wird einmalig in die Warteschlange gestellt. Die App weiß dann, dass
  sie den Zustand neu holen sollte, zum Beispiel per Raw-Modus.
- Im Ereignismodus gibt es **keine** Zeichenübersetzung und **keine** Tastenkürzel der
  Firmware (ALT+B, ALT+C). Die App hat die volle Kontrolle. Modifier sind gewöhnliche
  Tasten mit eigenen Ereignissen.
- Beim Wechsel in den Ereignismodus wird die Warteschlange geleert und mit Drück-Ereignissen für gehaltene Tasten gefüllt (siehe „Moduswechsel und Warteschlangen“).

#### Versionsabfrage – Einzelheiten

- Nach `0x08` liefert der **nächste** Lesezugriff `0xC3 0x01`. Danach geht es im
  vorherigen Modus weiter. Ein wartendes Zeichen oder Ereignis wird dabei nicht
  verbraucht.
- Erkennung in der App: `0x08` schreiben, 2 Bytes lesen. Steht `0xC3` im ersten Byte,
  ist die neue Firmware vorhanden. Die Original-Firmware ignoriert `0x08` und liefert
  ein Zeichen oder `0x00`.
  Restrisiko: Bei der Original-Firmware könnte ein wartendes Zeichen zufällig `0xC3`
  sein. Das ist ausgeschlossen: Die Original-Firmware erzeugt nur Werte < 0x80 und, als
  einzigen Wert darüber, `0xE0` (Shift auf einen `NULL`-Eintrag der Symbolebene,
  Original-Eigenheit).

### Moduswechsel und Warteschlangen (Festlegungen des Designers)

- Jeder Moduswechsel (`0x03`, `0x04`, `0x07`) leert die Zeichen- und die
  Ereigniswarteschlange, **auch `0x04`, wenn schon Standardmodus aktiv ist**. Damit
  liefert das erste Lesen nach `0x04` sicher `0x00`, auch wenn nur der S3 neu startet
  und die Tastatur Strom behält. Das ist wichtig für die Meshtastic-Erkennung.
- Zeichen werden nur im Standardmodus erzeugt, Ereignisse nur im Ereignismodus.
- ALT+B funktioniert im Standard- und im Raw-Modus (wie im Original), nicht im
  Ereignismodus.
- **Antwortlänge je Modus fest:** Standardmodus 1 Byte, Raw-Modus 5 Bytes,
  Ereignismodus 1 Byte, Versionsantwort 2 Bytes (wie im Original stellt die Firmware
  genau diese Bytes bereit; was ein Master darüber hinaus liest, ist undefiniert).
  t-64, t-SSH und Meshtastic lesen im Standardmodus nur 1 Byte.
- **Beim Einschalten des Ereignismodus** werden die Warteschlangen geleert und für
  jede in diesem Moment gehaltene Taste ein Drück-Ereignis eingereiht. So kennt die
  App den Ausgangszustand, und ein späteres Loslassen ist nie „verwaist“.

### Tastatur-Abtastung und Entprellung

- Abtastung wie im Original (Spalte LOW, Zeilen lesen), aber mit kürzeren
  Wartezeiten, damit ein Durchgang deutlich unter den ~35 ms des Originals liegt
  (Ziel: ≤ 5 ms).
- Entprellung je Taste: Eine Zustandsänderung gilt erst, wenn sie über mehrere
  aufeinanderfolgende Abtastungen stabil ist (Zeitfenster etwa 5–10 ms, Feinwert
  legt der Builder fest).
- Zeichen im Standardmodus, Ereignisse im Ereignismodus und das Raw-Abbild basieren
  alle auf dem **entprellten** Zustand.

### I2C-Slave-Antworten

Der ESP32-Slave muss die Antwort bereithalten, bevor der Master liest (Arduino-Core:
`onRequest` bzw. vorab befüllter Sendepuffer). Die Firmware muss sicherstellen, dass
die nach Befehl `0x04` bzw. `0x08` erwartete Antwort beim unmittelbar folgenden Lesen
korrekt ist. Mit Repeated Start beantwortet der Slave des Cores 2.0.17 den Lesezugriff vor dem Verarbeiten des Befehls; Master müssen deshalb STOP senden (dokumentiert in `docs/PROTOCOL.md`, wird mit dem S3-Tester am Gerät geprüft). Das ist für die Meshtastic-Erkennung kritisch
und muss auf der Hardware geprüft werden.

## Aufbau und Tests

- PlatformIO-Projekt, Board ESP32-C3, Arduino-Framework.
- Die Logik (Entprellung, Zeichenbildung, Warteschlangen, Befehlsverarbeitung,
  Beleuchtungszustand) liegt in hardwareunabhängigen Modulen. Hardwarezugriffe (GPIO,
  LEDC, Wire) liegen hinter einer dünnen Schicht.
- PlatformIO-Umgebung `native` mit Unity-Tests für die gesamte Logik, lauffähig ohne
  Hardware. Wichtige Testfälle:
  - Original-Zeichenausgabe für alle Tasten mit und ohne Shift/SYM, ALT+B, ALT+C.
  - Meshtastic-Sequenz: Start → `0x04` → Lesen ergibt `0x00`.
  - `0x01`-Fehler behoben, `0x02` mit Schwelle 30.
  - Schlafen/Aufwachen inklusive der Sonderfälle oben.
  - Ereigniskodierung, mehrere Tasten gleichzeitig, Überlauf.
  - Versionsabfrage verbraucht kein wartendes Zeichen.
- Eine zweite Umgebung für den C3 (Hardware-Build).
- Eine kleine Protokollbeschreibung für App-Entwickler (`docs/PROTOCOL.md`) und ein
  Beispiel für die Master-Seite (S3) zum Testen auf dem Gerät.
- Vor dem ersten Flashen: Sicherung der Original-Firmware mit
  `esptool.py read_flash`, damit man zurück kann.

## Flashen und Debuggen

- GPIO18/19 (USB des C3) sind Tastenzeilen, daher **kein USB-CDC und kein USB-JTAG**.
  Im Build: `ARDUINO_USB_CDC_ON_BOOT=0`, Logausgabe über UART0.
- Werkzeug des Nutzers: USB-TTL-Adapter mit CP2102, herausgeführt sind 3V3, TXD, RXD,
  GND und +5V. **Kein DTR/RTS**, also kein automatischer Reset in den Bootloader:
  - Adapter-TXD → C3 GPIO20 (RX), Adapter-RXD → C3 GPIO21 (TX), GND → GND.
  - Bootmodus von Hand: GPIO9 auf GND halten, EN kurz auf GND (Reset), GPIO9 loslassen.
    GPIO9 ist zugleich der Beleuchtungs-Pin. Er darf beim Start nicht von der
    Firmware gestört werden, was im Betrieb kein Problem ist.
  - Versorgung über den T-Deck selbst oder über **3V3**, niemals über +5V an den
    3,3-V-Pin.
  - Wo GPIO20/21, GPIO9 und EN auf der Tastaturplatine erreichbar sind, klärt der
    Builder am Gerät oder aus dem Schaltplan.
- Logs: Debug-Ausgabe über UART0 mit 115200 Baud, per Compile-Schalter abschaltbar.
  Die I2C-Callbacks loggen nicht direkt (Zeitkritik), sondern über einen Puffer.
- Hardware-Prüfung der kritischen Punkte (Antwort auf `0x04`/`0x08` beim direkt
  folgenden Lesen, mit und ohne Repeated Start, bei 100 und 400 kHz) mit einem
  S3-Testsketch (Arduino, `Wire`, wie in t-SSH) plus serieller Ausgabe des C3.
- Erster Schritt am Gerät: Sicherung mit
  `esptool.py --chip esp32c3 read_flash 0 ALL original.bin`.

## Was der Builder festlegt

- Genaue Entprellzeit und Abtastrate.
- Größe der Warteschlangen (Vorschlag: 32 Einträge).
- Projektstruktur und Namen der Module.
- Wie die I2C-Antwortpuffer konkret mit dem Arduino-ESP32-Core vorbereitet werden.

## Vom Designer getroffene Festlegungen (vom Nutzer nicht ausdrücklich entschieden)

- Befehlsnummern `0x05`–`0x08` und Versionskennung `0xC3 0x01`.
- Kodierung der Ereignisbytes und Überlaufmarke `0x7F`.
- Verhalten von `0x01`, ALT+B, doppeltem `0x05`/`0x06` im Schlafzustand.
- Keine Firmware-Kürzel im Ereignismodus.
- Original-Eigenheit „Shift zieht 32 ab, auch bei Symbolen“ bleibt erhalten.
- Warteschlange auch im Standardmodus.
