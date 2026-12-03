# Musterlösung Übung 001: Rollladensteuerung mit Zustandsautomat

Alle Messwerte stammen aus dem Debug-Build (`cmake --preset debug`) mit
`arm-none-eabi-gcc` und Renode 1.17. Adressen können sich bei anderen
Compiler-Versionen leicht verschieben; die Zusammenhänge bleiben gleich.

Zu den Teilen gibt es Demo-Skripte in [demo/](demo/). Die Renode-Skripte
(`*.resc`) starten Sie aus dem Hauptverzeichnis des Repositorys:

```sh
cmake --build --preset debug --target rollladen
renode --disable-xwt --console excercise-001/demo/teil<N>.resc
```

Sie spielen einen Ablauf automatisch durch und lassen den Monitor danach
offen, sodass Sie von Hand weitermachen können. Beenden mit `quit`.

---

## Teil 1: Verstehen

Demo: [demo/teil1.resc](demo/teil1.resc)

**1.1 Ein kompletter Ablauf in Renode**

Die Demo spielt den Ablauf aus der README durch und fragt nach jedem
Schritt die beiden Relais ab (`True` = Relais zieht an):

```text
usart2: [virt: 0s]      Rollladensteuerung gestartet
usart2: [virt: 0s]      Zustand: Faehrt runter         K1 False  K2 True
usart2: [virt: 50.1ms]  Zustand: Unten                 K1 False  K2 False
usart2: [virt: 0.1s]    Zustand: Faehrt hoch           K1 True   K2 False
usart2: [virt: 0.2s]    Zustand: Oben                  K1 False  K2 False
```

| Schritt | Renode-Befehl | Meldung | K1 (hoch) | K2 (runter) |
| --- | --- | --- | --- | --- |
| Einschalten | `start` | `Faehrt runter` | aus | **an** |
| unten ankommen | `endschalterUnten Press` | `Unten` | aus | aus |
| hochfahren | `tasteHoch Press`, `Release` | `Faehrt hoch` | **an** | aus |
| beim Hochfahren | `endschalterUnten Release` | (keine) | **an** | aus |
| oben ankommen | `endschalterOben Press` | `Oben` | aus | aus |

Zwei Beobachtungen:

- Das **Loslassen** eines Eingangs ist kein Ereignis. Wenn der Rollladen
  den unteren Endschalter verlässt, meldet die Firmware nichts. Das regelt
  die Flankenerkennung in `eingaben.cpp`: Nur „neu betätigt“ zählt.
- Zwischen `Press` und `Release` muss die Emulation laufen. Die Demo nutzt
  dafür `emulation RunFor "0.05"` (50 ms virtuelle Zeit). Im interaktiven
  Betrieb nach `start` läuft die Emulation ohnehin, dann reicht es, die
  beiden Befehle nacheinander einzutippen.

**1.2 Der Automat aus `uebergangstabelle`, und welche Einträge bedeuten
„Ereignis wird ignoriert“?**

Jede Zelle der Tabelle ist ein Pfeil. Steht in der Zelle der **eigene**
Zustand der Zeile, ist das eine Schleife zurück auf sich selbst: Das
Ereignis ändert nichts, es wird ignoriert. `main.cpp` vergleicht deshalb
`neu != zustand` und gibt nur bei einer echten Änderung etwas aus.

![Der Automat, vollständig aus der Tabelle gezeichnet. Graue Schleifen: ignorierte Ereignisse](img/loesung-tabelle.svg)

Die ignorierten Einträge, also 11 der 20 Zellen:

| Zustand (Zeile) | ignoriert (Spalte) | Warum harmlos |
| --- | --- | --- |
| Fährt runter | Taste runter | fährt schon runter |
| Fährt runter | **ES oben** | beim Einschalten möglich, siehe 1.4 |
| Unten | Taste runter | ist schon unten |
| Unten | ES unten | Endschalter bestätigt nur die Lage |
| Fährt hoch | Taste hoch | fährt schon hoch |
| Oben | Taste hoch | ist schon oben |
| Oben | ES oben | Endschalter bestätigt nur die Lage |
| Fehler | alle vier | Fehler ist ein **Endzustand**: nur ein Reset hilft |

Die restlichen 9 Zellen sind echte Übergänge: 4 im normalen Kreislauf
(schwarz), 2 Richtungswechsel (blau) und 3 in den Fehlerzustand (rot
gestrichelt). Der Pfeil „Einschalten“ steht nicht in der Tabelle, er ist
`START_ZUSTAND` in `rollladen.h`.

> **Unten** und **Oben** reagieren nicht auf den Endschalter, der zu
> ihrer Lage passt, wohl aber auf den der **Gegenseite**: Wer unten steht,
> kann nicht gleichzeitig oben anschlagen. Fährt der Motor dagegen, ist
> nur der Endschalter am Ziel plausibel.

**1.3 Warum fährt der Rollladen nach dem Einschalten zuerst nach unten?**

Weil die Steuerung **nicht weiß, wo der Rollladen steht**. Sie hat keinen
Weg- oder Winkelgeber, nur zwei Endschalter. Ein Endschalter sagt aber nur
etwas aus, wenn er betätigt ist. Steht der Rollladen in der Mitte, sind
beide offen, und die Steuerung kann „halb offen“ nicht von „fast oben“ oder
„fast unten“ unterscheiden.

Deshalb fährt sie zuerst an einen bekannten Punkt. Das nennt man
**Referenzfahrt** (englisch _homing_), wie bei einer CNC-Maschine oder einem
3D-Drucker. Erst wenn ein Endschalter anspricht, ist die Lage bekannt und
der Automat in einem „sicheren“ Zustand.

Warum gerade **nach unten**?

- **Sicherheit und Zweck:** Ein geschlossener Rollladen ist der sichere
  Zustand. Er schützt vor Einbruch, Sonne und Unwetter. Nach einem
  Stromausfall in der Nacht soll der Rollladen nicht von selbst aufgehen.
- **Mechanik:** Nach unten hilft die Schwerkraft, der Motor arbeitet mit
  der geringsten Last.

Steht der Rollladen beim Einschalten schon unten, merkt man von der
Referenzfahrt fast nichts (Demo, Ablauf B):

```text
usart2: [virt: 0s]  Rollladensteuerung gestartet
usart2: [virt: 0s]  Zustand: Faehrt runter
usart2: [virt: 0s]  Zustand: Unten
```

Der Merker `gemeldet` in `eingaben.cpp` startet mit 0. Ein schon betätigter
Endschalter gilt deshalb beim ersten Abfragen als „neu betätigt“, und der
Automat geht sofort nach **Unten**. Das Relais K2 ist dabei nur für wenige
Mikrosekunden angesteuert. Ein echtes Relais zieht in dieser Zeit gar nicht
erst an (typische Anzugszeit: einige Millisekunden).

**1.4 Warum führt „Endschalter oben“ im Zustand „Fährt runter“ _nicht_ in den
Fehlerzustand?**

Wegen des Einschaltens. Steht der Rollladen beim Einschalten **oben**, ist
der obere Endschalter betätigt. Aus demselben Grund wie in 1.3 meldet die
Flankenerkennung ihn beim ersten Abfragen als Ereignis, und zwar im
Startzustand **Fährt runter**. Das ist kein Defekt, sondern die normale
Lage. Wäre diese Zelle `ZUSTAND_FEHLER`, ginge die Steuerung nach jedem
Stromausfall bei offenem Rollladen in den Fehlerzustand und bliebe dort.

Mit dem Eintrag „ignorieren“ läuft es richtig (Demo, Ablauf C):

```text
usart2: [virt: 0s]      Zustand: Faehrt runter      (ES oben betätigt, K2 bleibt an)
usart2: [virt: 50.1ms]  Zustand: Unten
```

Der Rollladen verlässt den oberen Endschalter (das Loslassen ist kein
Ereignis) und fährt bis unten.

> **Der Preis dafür:** Der Automat unterscheidet nicht zwischen „Fährt
> runter nach dem Einschalten“ und „Fährt runter, weil jemand die Taste
> gedrückt hat“. Klemmt der obere Endschalter während einer normalen
> Abwärtsfahrt, bemerkt die Steuerung das deshalb nicht. Sauberer wäre ein
> eigener Startzustand **Referenzfahrt**: Dort wäre „ES oben“ erlaubt, im
> normalen **Fährt runter** dagegen ein Fehler. Das kostet eine Zeile mehr
> in der Tabelle, macht den Automaten aber strenger.

---

## Teil 2: Speicher

Demo: [demo/teil2.sh](demo/teil2.sh) (reine Shell, ändert keine Quelldatei)

```sh
bash excercise-001/demo/teil2.sh
```

**2.1 Wo liegt die Übergangstabelle?**

```text
$ arm-none-eabi-nm -C -S -n build/debug/excercise-001/rollladen | grep -E 'uebergang|motor_je|name_je'
08000a6c 00000014 t (anonymous namespace)::uebergangstabelle
08000a80 00000005 t (anonymous namespace)::motor_je_zustand
08000ac0 00000014 t (anonymous namespace)::name_je_zustand
```

- **Adresse `0x0800_0A6C`:** Flash (beginnt bei `0x0800_0000`). Die Tabelle
  liegt mitten im Ausgabeabschnitt `.text`, der von `0x0800_00EC` bis
  `0x0800_0B33` reicht.
- **Größe `0x14` = 20 Byte:** 5 Zustände × 4 Ereignisse × 1 Byte. Ein
  Byte je Zelle reicht, weil `enum Zustand : uint8_t` den Typ festlegt.
  Ohne `: uint8_t` wäre jede Zelle ein `int` (4 Byte), die Tabelle also
  80 Byte groß.
- **Typ `t`:** Das Linker-Script sammelt `*(.rodata*)` im Ausgabeabschnitt
  `.text` (siehe `ld/stm32f103rb.ld`). `nm` sieht deshalb nur noch „Code“.
  Kleinbuchstabe = lokales Symbol, wegen des anonymen `namespace`.
- `name_je_zustand` ist ebenfalls 20 Byte groß: 5 **Zeiger** zu je 4 Byte.
  Die Texte selbst liegen woanders in `.rodata`.

**2.2 Was passiert ohne `const`?**

Debug-Build, `const` vor `uebergangstabelle` entfernt:

```text
$ arm-none-eabi-nm -C -S -n build/debug/excercise-001/rollladen | grep -E 'uebergang|_sidata|_sdata|_edata'
08000b20 A _sidata
20000000 D _sdata
20000000 00000014 d (anonymous namespace)::uebergangstabelle
20000020 D _edata
```

| | mit `const` | ohne `const` |
| --- | --- | --- |
| `nm` | `08000a6c t` | `20000000 d` |
| Abschnitt | `.rodata` (in `.text`) | `.data` |
| `.text` | 2632 Byte | 2612 Byte (−20) |
| `.data` | 12 Byte | 32 Byte (+20) |
| Linker: FLASH | 2880 B | 2880 B (unverändert!) |
| Linker: RAM | 448 B | **468 B** (+20) |
| CTest | Passed | **Failed** |

Erklärung:

- Ohne `const` darf das Programm die Tabelle **ändern**. Sie muss also im
  RAM liegen (`.data`, Typ `d`, Adresse `0x2000_0000`).
- Die Startwerte müssen trotzdem irgendwo herkommen, denn das RAM ist nach
  dem Einschalten leer. Der Linker legt deshalb eine **Kopie im Flash** ab
  (ab `_sidata`), und der Start-up-Code `Reset_Handler` in
  `src/startup_stm32f103rb.c` kopiert sie vor `main()` ins RAM (Schritt 1
  dort: „Copy .data initializers from flash“).
- Deshalb bleibt die **Flash-Belegung gleich**: Die 20 Byte wandern nur von
  `.text` in das Startwert-Abbild von `.data`. Das **RAM** wächst dagegen
  um 20 Byte. Ohne `const` kostet die Tabelle also Flash **und** RAM, und
  zusätzlich Rechenzeit beim Start für das Kopieren.
- Der CTest schlägt fehl:

  ```text
  'uebergangstabelle' liegt NICHT nur im Flash: Adresse 0x20000000, nm-Typ 'd'.
  Fehlt das 'const' bei der Tabelle? ...
  ```

20 Byte klingen wenig, aber der STM32F103RB hat nur 20 KB RAM, und echte
Tabellen (Kennlinien, Zeichensätze, Menütexte) sind schnell einige KB groß.
Dazu kommt die Sicherheit: Im RAM kann ein fehlerhafter Schreibzugriff die
Tabelle verändern, im Flash nicht (siehe Hintergrund in der README).

**Und im Release-Build?**

Ohne `const`, `cmake --preset release` (CMake setzt dafür `-O3`):

```text
08000b40 00000014 t (anonymous namespace)::uebergangstabelle
           FLASH:        3016 B       128 KB      2.30%
             RAM:         448 B        20 KB      2.19%
```

Die Tabelle liegt trotzdem im Flash, das RAM ist so klein wie mit `const`.
Teil B der Demo zeigt, dass das schon der Compiler entscheidet: Mit `-O0`
landet die Tabelle in einem Abschnitt `.data.…`, mit `-O3` in `.rodata.…`.
GCC sieht, dass die Tabelle nur in dieser Datei sichtbar ist (anonymer
`namespace`) und dort nirgends beschrieben wird. Also behandelt er sie wie
eine Konstante.

**Warum trotzdem `const` hinschreiben?**

1. **Es hängt von Umständen ab, die man leicht ändert.** Die Optimierung
   klappt nur, weil die Tabelle `static` bzw. im anonymen `namespace` ist.
   Zieht man sie aus dem `namespace` heraus (globale Variable), kann der
   Compiler nicht mehr wissen, ob eine andere Datei sie beschreibt. Probiert
   im Release-Build:

   ```text
   20000000 00000014 D uebergangstabelle      <- wieder im RAM, Typ D (global)
             RAM:         468 B
   ```

2. **Debug- und Release-Build verhalten sich verschieden.** Man testet und
   debuggt also eine andere Speicheraufteilung als die, die ausgeliefert
   wird. Mit `const` sind beide gleich.
3. **`const` ist eine Zusage, die der Compiler prüft.** Schreibt jemand
   versehentlich `uebergangstabelle[z][e] = ...`, gibt es mit `const` einen
   Übersetzungsfehler. Ohne `const` übersetzt der Compiler das klaglos und
   legt die Tabelle eben still ins RAM.
4. **Lesbarkeit:** Wer den Code liest, sieht sofort, dass die Tabelle sich
   nie ändert. Das ist eine Aussage über das Programm, nicht über den
   Optimierer.

Kurz: Der Optimierer **darf** die Tabelle in den Flash legen, `const`
**garantiert** es.

**2.3 In welchem Segment liegt `gemeldet` aus `eingaben.cpp`, und warum?**

```text
20000028 00000001 b eingaben_auswerten(unsigned char)::gemeldet
```

In **`.bss`** (Typ `b`, RAM-Adresse, `.bss` reicht von `0x2000_000C` bis
`0x2000_01BF`). Zwei Gründe:

- **RAM statt Stack:** `static` gibt der lokalen Variablen eine
  **statische Lebensdauer**. Sie existiert vom Start bis zum Ende des
  Programms und behält ihren Wert zwischen den Aufrufen. Eine normale lokale
  Variable läge auf dem Stack und wäre nach jedem Aufruf weg; die
  Flankenerkennung wüsste dann nicht mehr, was schon gemeldet wurde.
  `static` ändert dabei nur die Lebensdauer, nicht die **Sichtbarkeit**:
  Der Name `gemeldet` ist weiterhin nur in `eingaben_auswerten()` bekannt.
  `nm` zeigt das am Namen `eingaben_auswerten(unsigned char)::gemeldet`.
- **`.bss` statt `.data`:** Der Startwert ist **0**. Für solche Variablen
  speichert der Linker keinen Startwert im Flash, der Start-up-Code füllt
  `.bss` einfach mit Nullen (Schritt 2 im `Reset_Handler`). Mit einem
  anderen Startwert, z. B. `static uint8_t gemeldet = 1;`, landet die
  Variable in `.data`:

  ```text
  20000000 00000001 d eingaben_auswerten(unsigned char)::gemeldet
  ```

Die Variable darf auch nicht `const` sein, sie wird ja bei jedem Aufruf
geschrieben. Das RAM ist hier also unvermeidlich und richtig.
