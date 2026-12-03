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
usart2: [virt: 0.75s]   Zustand: Oben                  K1 False  K2 False
```

(Mit dem Stand nach Teil 3.3. Die Demo wartet nach „Taste hoch“ 0,6 s,
weil K1 wegen der Totzeit beim Richtungswechsel erst nach 0,5 s anzieht.)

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

---

## Teil 3: Erweitern

### 3.1 Stopp-Taste

Die Änderungen stehen direkt im Code dieses Branches (`git diff` gegen
`main` zeigt sie vollständig). Hier die Überlegungen dazu.

![Automat mit Stopp-Taste. Grün: neue Übergänge. Ignorierte Ereignisse sind nicht eingezeichnet](img/loesung-stopp.svg)

**`src/rollladen.h`: neuer Zustand, neues Ereignis**

```cpp
enum Zustand : uint8_t {
    ZUSTAND_FAEHRT_RUNTER,
    ZUSTAND_UNTEN,
    ZUSTAND_FAEHRT_HOCH,
    ZUSTAND_OBEN,
    ZUSTAND_STEHT,         // irgendwo dazwischen angehalten (Stopp-Taste)
    ZUSTAND_FEHLER,
    ANZAHL_ZUSTAENDE
};

enum Ereignis : uint8_t {
    EREIGNIS_TASTE_HOCH,
    EREIGNIS_TASTE_RUNTER,
    EREIGNIS_ENDSCHALTER_OBEN,
    EREIGNIS_ENDSCHALTER_UNTEN,
    EREIGNIS_TASTE_STOPP,                  // PC4
    ANZAHL_EREIGNISSE,
    EREIGNIS_KEINS = ANZAHL_EREIGNISSE
};
```

- `EREIGNIS_TASTE_STOPP` **muss** an Position 4 stehen: Der Wert ist
  zugleich die Spalte der Tabelle **und** die Bitnummer in
  `board_eingaenge_lesen()`, und PC4 ist Bit 4. An einer anderen Stelle
  würden Taste und Ereignis nicht mehr zusammenpassen.
- `ZUSTAND_STEHT` darf an beliebiger Stelle vor `ANZAHL_ZUSTAENDE` stehen,
  aber **alle drei** Tabellen (`uebergangstabelle`, `motor_je_zustand`,
  `name_je_zustand`) müssen dieselbe Reihenfolge haben. Hier steht er vor
  `FEHLER`, deshalb rutscht die Fehler-Zeile in allen Tabellen eins nach
  unten.
- `ANZAHL_ZUSTAENDE` und `ANZAHL_EREIGNISSE` wachsen automatisch mit. Die
  Tabelle wird dadurch 6 × 5 = 30 Byte groß, die Schleife in
  `eingaben_auswerten()` fragt ohne Änderung fünf Bits ab.

**`src/rollladen.cpp`: die Tabelle**

```cpp
//                    TASTE_HOCH           TASTE_RUNTER           ENDSCHALTER_OBEN       ENDSCHALTER_UNTEN    TASTE_STOPP
/* FAEHRT_RUNTER */ { ZUSTAND_FAEHRT_HOCH, ZUSTAND_FAEHRT_RUNTER, ZUSTAND_FAEHRT_RUNTER, ZUSTAND_UNTEN,       ZUSTAND_STEHT       },
/* UNTEN         */ { ZUSTAND_FAEHRT_HOCH, ZUSTAND_UNTEN,         ZUSTAND_FEHLER,        ZUSTAND_UNTEN,       ZUSTAND_UNTEN       },
/* FAEHRT_HOCH   */ { ZUSTAND_FAEHRT_HOCH, ZUSTAND_FAEHRT_RUNTER, ZUSTAND_OBEN,          ZUSTAND_FEHLER,      ZUSTAND_STEHT       },
/* OBEN          */ { ZUSTAND_OBEN,        ZUSTAND_FAEHRT_RUNTER, ZUSTAND_OBEN,          ZUSTAND_FEHLER,      ZUSTAND_OBEN        },
/* STEHT         */ { ZUSTAND_FAEHRT_HOCH, ZUSTAND_FAEHRT_RUNTER, ZUSTAND_FEHLER,        ZUSTAND_FEHLER,      ZUSTAND_STEHT       },
/* FEHLER        */ { ZUSTAND_FEHLER,      ZUSTAND_FEHLER,        ZUSTAND_FEHLER,        ZUSTAND_FEHLER,      ZUSTAND_FEHLER      },
```

Neu sind eine Spalte und eine Zeile:

| | Entscheidung | Begründung |
| --- | --- | --- |
| Spalte Stopp, „Fährt …“ | → **Steht** | Das ist die Aufgabe. |
| Spalte Stopp, Unten/Oben/Steht | ignorieren | Der Motor ist schon aus. |
| Spalte Stopp, Fehler | Fehler | Fehler bleibt Endzustand. |
| Zeile Steht, Taste hoch/runter | → **Fährt hoch/runter** | Weiterfahren in beide Richtungen. |
| Zeile Steht, ES oben/unten | → **Fehler** | Der Motor ist aus, nichts darf sich bewegen. Genau wie bei Unten/Oben ist ein Endschalter, der jetzt anspricht, unplausibel. |

> **Diskussionspunkt:** Ein echter Motor läuft nach dem Abschalten noch
> etwas nach. Wer genau vor dem Endschalter stoppt, könnte ihn mit dem
> Nachlauf noch erreichen. Eine nachsichtigere Tabelle würde in **Steht**
> „ES unten“ → **Unten** und „ES oben“ → **Oben** setzen. Beides ist
> vertretbar, wenn man es begründet. Die Musterlösung bleibt streng und
> behandelt alle Zustände mit Motor aus gleich.

Bemerkenswert: **Stopp während der Referenzfahrt** nach dem Einschalten
führt ebenfalls nach **Steht**. Die Lage ist dann weiterhin unbekannt, das
ist aber kein Problem, denn „Steht“ heißt ohnehin „irgendwo dazwischen“.

`motor_je_zustand` bekommt `MOTOR_AUS` für Steht, `name_je_zustand` den
Text `"Steht"`. Fehlt einer dieser Einträge, setzt der Compiler 0 ein: Für
den Motor wäre das zufällig richtig (`MOTOR_AUS`), für den Namen ein
`nullptr`. `board_text_senden()` würde dann ab Adresse 0 lesen, wo ein
Abbild der Vektortabelle liegt, und Zeichensalat über die UART schicken,
bis zufällig ein Nullbyte kommt.

**`src/board.cpp`: der Eingang**

```cpp
/* Eingänge: alle an Port C, Pins 0..4 in der Reihenfolge von enum Ereignis */
constexpr uint32_t kEingangPort = GPIOC;
constexpr uint16_t kEingangPins = GPIO0 | GPIO1 | GPIO2 | GPIO3 | GPIO4;
```

Mehr ist nicht nötig. `gpios_einrichten()` schaltet über `kEingangPins` auch
PC4 als Eingang mit Pull-up, und `board_eingaenge_lesen()` liefert PC4
direkt als Bit 4. Das ist der Vorteil, alle Eingänge an einem Port in der
Reihenfolge von `enum Ereignis` anzuschließen.

**`renode/rollladen.repl`: der Taster**

```text
tasteStopp: Miscellaneous.Button @ gpioPortC
    invert: true
    -> gpioPortC@4
```

Ergebnis im Debug-Build:

```text
           FLASH:        2908 B       128 KB      2.22%     (vorher 2880 B)
             RAM:         448 B        20 KB      2.19%     (unverändert)
```

Die Tabelle wächst von 20 auf 30 Byte, dazu kommen ein Eintrag in jeder
anderen Tabelle und der Text `"Steht"`. Alles davon liegt im Flash, das RAM
bleibt gleich. Der CTest `rollladen_tabelle_in_rodata` ist weiterhin grün.

### 3.2 Robot-Test „Haelt Bei Stopp An“

In `tests/rollladen.robot` kommt die Variable für den neuen Taster dazu:

```robot
${TASTE_STOPP}      sysbus.gpioPortC.tasteStopp
```

und zwei Testfälle:

```robot
Haelt Bei Stopp An
    Bis Nach Unten Fahren
    Betaetigen                  ${TASTE_HOCH}  Faehrt hoch
    Loslassen                   ${TASTE_HOCH}
    Loslassen                   ${ES_UNTEN}
    Motor Sollte Sein           hoch=true  runter=false
    Betaetigen                  ${TASTE_STOPP}  Steht
    Loslassen                   ${TASTE_STOPP}
    Motor Sollte Sein           hoch=false  runter=false
    Betaetigen                  ${TASTE_RUNTER}  Faehrt runter
    Loslassen                   ${TASTE_RUNTER}
    Motor Sollte Sein           hoch=false  runter=true
    Betaetigen                  ${TASTE_STOPP}  Steht
    Motor Sollte Sein           hoch=false  runter=false

Stopp Wird Unten Ignoriert
    Bis Nach Unten Fahren
    Execute Command             ${TASTE_STOPP} Press
    Should Not Be On Uart       Zustand:  timeout=0.1
    Loslassen                   ${TASTE_STOPP}
    Motor Sollte Sein           hoch=false  runter=false
    Betaetigen                  ${TASTE_HOCH}  Faehrt hoch
```

- **Haelt Bei Stopp An** prüft Stopp in **beiden** Fahrtrichtungen und,
  dass man aus **Steht** weiterfahren kann. Wichtig ist das `Loslassen`
  nach jedem `Betaetigen`: Die Flankenerkennung meldet eine Taste erst
  wieder, wenn sie zwischendurch losgelassen war. Wer `Loslassen` vergisst,
  wundert sich, dass der zweite Druck auf Stopp nichts tut.
- **Stopp Wird Unten Ignoriert** prüft eine ignorierte Zelle. Ein
  ignoriertes Ereignis erzeugt keine Ausgabe, auf die man warten könnte.
  Deshalb prüft der Test das Gegenteil: `Should Not Be On Uart` mit
  `timeout=0.1` stellt sicher, dass in 100 ms (virtueller Zeit) **keine**
  Zustandsmeldung kommt. In der Zeit fragt die Firmware die Eingänge viele
  tausend Mal ab, sie hat den Tastendruck also sicher gesehen. Ein bloßes
  `Press` und `Release` direkt hintereinander würde dagegen auch dann
  „bestehen“, wenn die Firmware den Druck gar nicht bemerkt hat (siehe die
  Warnung zu `PressAndRelease` in der README).

Alle Tests laufen:

```text
$ /opt/renode/renode-test excercise-001/tests/rollladen.robot
+++++ Finished test 'rollladen.Faehrt Nach Dem Einschalten Nach Unten' ... OK
+++++ Finished test 'rollladen.Haelt Am Unteren Endschalter' ... OK
+++++ Finished test 'rollladen.Faehrt Hoch Und Haelt Oben' ... OK
+++++ Finished test 'rollladen.Wechselt Die Richtung' ... OK
+++++ Finished test 'rollladen.Geht Bei Unplausiblem Endschalter In Den Fehlerzustand' ... OK
+++++ Finished test 'rollladen.Haelt Bei Stopp An' ... OK
+++++ Finished test 'rollladen.Stopp Wird Unten Ignoriert' ... OK
Tests finished successfully :)
```

**Testet der Test wirklich etwas?** Ein Test, der nie fehlschlägt, ist
wertlos. Gegenprobe: Zwei Zellen der Tabelle absichtlich falsch setzen
(Fährt hoch + Stopp → Fährt hoch, Unten + Stopp → Steht). Dann schlagen
genau die beiden neuen Tests fehl, die fünf alten bleiben grün:

```text
+++++ Finished test 'rollladen.Haelt Bei Stopp An' ... failed
+++++ Finished test 'rollladen.Stopp Wird Unten Ignoriert' ... failed
```

> Bei einem Fehlschlag legt `renode-test` einen Ordner `snapshots/` mit
> dem Zustand der Emulation an. Den kann man in Renode laden und
> untersuchen. Er gehört nicht ins Repository.

### 3.3 Totzeit beim Richtungswechsel

**Antwort: in die Hardwareschicht (`board.cpp`).** Die Musterlösung setzt
das auch um, damit man es in Renode und mit Robot nachprüfen kann.

**Begründung**

1. **Die Totzeit ist eine Eigenschaft des Antriebs, nicht des Rollladens.**
   Sie hängt an Motor und Schützen: Masse, Nachlauf, Lichtbogen an den
   Kontakten. Der Automat beschreibt dagegen, _was_ der Rollladen tun soll
   (hoch, runter, stehen). Ob zwischen zwei Fahrbefehlen 0,5 s oder 1 s Pause
   liegen müssen, steht im Datenblatt des Motors. Tauscht man den Motor,
   soll sich nur `board.cpp` ändern.
2. **Sie gehört neben die Verriegelung.** `board_motor_setzen()` sorgt
   schon dafür, dass nie beide Relais gleichzeitig an sind. Die Totzeit ist
   die zeitliche Ergänzung dazu: nie _direkt nacheinander_ in
   entgegengesetzter Richtung. Beides sind Schutzfunktionen, die gelten
   sollen, **egal was die Logik verlangt**. Auch eine fehlerhafte
   Übergangstabelle kann den Motor so nicht ohne Pause umpolen. Das
   entspricht der Anlage: Dort sitzt die Verriegelung auch im Schaltschrank
   und nicht im Bedienkonzept.
3. **Im Automaten würde es unübersichtlich.** Man bräuchte zwei neue
   Zustände (`PAUSE_VOR_HOCH`, `PAUSE_VOR_RUNTER`), ein neues Ereignis
   „Zeit abgelaufen“ und damit einen Zeitgeber in der Logik. Vor allem
   müsste **jeder** Weg in die Gegenrichtung durch eine Pause führen, nicht
   nur der direkte Wechsel „Fährt hoch → Fährt runter“, sondern auch
   „Fährt hoch → Steht → Fährt runter“ und „Fährt hoch → Oben → Fährt
   runter“. Vergisst man einen, merkt es niemand, bis der Motor brummt. Die
   Tabelle würde von 6 × 5 auf 8 × 6 Zellen wachsen.
4. **Die Logik bleibt ohne Hardware und ohne Zeit testbar.**
   `rollladen.cpp` kennt weiterhin keine Uhr.

**Was spricht für den Automaten?** Man sieht die Pause im Zustandsdiagramm
und in der UART-Ausgabe. In der Lösung meldet die Firmware „Faehrt hoch“,
obwohl der Motor die ersten 0,5 s noch steht. Wer das stört, kann
`board.cpp` eine Abfrage „Motor wartet“ anbieten lassen. Das bleibt aber
eine Anzeige, die Sicherheitsfunktion bleibt unten.

**Umsetzung in `board.cpp`**

```cpp
constexpr uint32_t kTotzeitMs = 500;

void board_motor_setzen(Motor motor)
{
    motor_soll = motor;

    if (motor != relais_ist && relais_ist != MOTOR_AUS) {
        relais_schalten(MOTOR_AUS); // anhalten geht immer sofort
    }
    board_zyklus(); // ohne Richtungswechsel sofort einschalten
}

void board_zyklus()
{
    if (motor_soll != relais_ist && einschalten_erlaubt(motor_soll)) {
        relais_schalten(motor_soll);
    }
}
```

- `relais_schalten()` ist die bisherige `board_motor_setzen()` mit der
  Verriegelung. Zusätzlich merkt sie sich die zuletzt eingeschaltete
  Richtung und den Zeitpunkt des letzten Ausschaltens.
- `einschalten_erlaubt()` lässt die **gleiche** Richtung sofort zu (z. B.
  „Fährt hoch → Steht → Fährt hoch“) und die **andere** erst, wenn seit dem
  Ausschalten `kTotzeitMs` vergangen sind. Die Pause zählt ab dem
  Ausschalten, nicht ab dem neuen Befehl. Wer nach dem Stopp eine Sekunde
  wartet, fährt sofort los.
- **Ausschalten geht immer sofort.** Nur das Einschalten wird verzögert.
- **Nicht blockierend:** Ein `delay_ms(500)` in `board_motor_setzen()`
  wäre einfacher, aber dann fragt die Hauptschleife 0,5 s lang keine
  Eingänge ab. Ein Druck auf **Stopp** in dieser Zeit ginge verloren, und
  der Motor liefe danach trotzdem an. Deshalb merkt sich `board.cpp` nur
  den Sollwert, und `board_zyklus()` schaltet ihn später ein. Das ist die
  einzige Änderung in `main.cpp`:

  ```cpp
  while (true) {
      board_zyklus(); // Totzeit beim Richtungswechsel abwarten
      ...
  ```

- Der **Zeitgeber** ist ein SysTick-Interrupt mit 1 kHz wie in Übung 000.
  `millisekunden` ist `volatile`, weil der Interrupt sie ändert. Der
  Vergleich `millisekunden - aus_seit >= kTotzeitMs` bleibt auch beim
  Überlauf des Zählers nach 2³² ms ≈ 49,7 Tagen richtig, denn die
  Subtraktion vorzeichenloser Zahlen rechnet modulo 2³².

**Zwei Stolpersteine mit dem SysTick in Renode**

Die Totzeit war in Renode zunächst viel zu kurz. Zwei Ursachen:

1. **Takt:** Renode zählt den SysTick fest mit `systickFrequency: 72000000`
   aus `platforms/cpus/stm32f103.repl` und ignoriert den Teiler `/8`. Eine
   „Millisekunde“ der Firmware dauerte 1/12 ms (schon in Übung 000
   beobachtet). Abhilfe in `renode/rollladen.repl`: Die Datei bindet die
   Plattform jetzt selbst mit `using` ein und setzt den Takt auf den Wert
   des echten Boards (48 MHz / 8 = 6 MHz):

   ```text
   using "platforms/cpus/stm32f103.repl"

   nvic:
       systickFrequency: 6000000
   ```

   Das geht nur über `using`. Lädt man die Plattform vorher getrennt, ist
   der NVIC schon angelegt, und Renode meldet `Error E35: Constructor
   attribute within entry for variable that is not created`. Auch
   `sysbus.nvic Frequency 6000000` zur Laufzeit hilft nicht. Deshalb laden
   `rollladen.resc`, die Demo und der Robot-Test jetzt **nur** noch
   `rollladen.repl`.
2. **Startwert:** Danach kam der erste Tick erst nach fast 3 s. Der
   Zählerstand `STK_CVR` steht nach dem Reset in Renode auf `0xFFFFFF`
   und zählt von dort herunter. Auch auf echter Hardware ist er laut
   ARM-Handbuch nach dem Reset **undefiniert**. Die Firmware muss ihn also
   selbst löschen:

   ```cpp
   systick_set_reload(6000U - 1U);
   systick_clear(); // Zählerstand nach dem Reset ist undefiniert: auf 0 setzen
   ```

Nachgemessen (Zählerstand `millisekunden` nach 1 s und 2 s virtueller
Zeit): `1000` und `2000`.

**Tests**

Die bisherigen Tests erwarteten, dass das Relais **sofort** anzieht. Nach
einem Richtungswechsel stimmt das nicht mehr. Dafür gibt es ein neues
Schlüsselwort, das bis zu 1 s wartet:

```robot
Motor Sollte Anlaufen
    [Arguments]                 ${hoch}  ${runter}
    Assert LED State            ${hoch}  timeout=1  testerId=${TESTER_HOCH}
    Assert LED State            ${runter}  timeout=1  testerId=${TESTER_RUNTER}
```

`Motor Sollte Sein` bleibt ohne Wartezeit und prüft weiterhin, dass
**Anhalten** sofort wirkt. Neu sind zwei Testfälle:

```robot
Pausiert Beim Richtungswechsel
    Rollladen Einschalten
    Zustand Sollte Sein         Faehrt runter
    Motor Sollte Sein           hoch=false  runter=true
    Betaetigen                  ${TASTE_HOCH}  Faehrt hoch
    Motor Sollte Sein           hoch=false  runter=false
    Assert And Hold LED State   false  timeoutAssert=0  timeoutHold=0.45  testerId=${TESTER_HOCH}  pauseEmulation=true
    Assert LED State            true  timeout=0.1  testerId=${TESTER_HOCH}  pauseEmulation=true
    Assert LED State            false  testerId=${TESTER_RUNTER}

Stopp Waehrend Der Totzeit
    Rollladen Einschalten
    Zustand Sollte Sein         Faehrt runter
    Betaetigen                  ${TASTE_HOCH}  Faehrt hoch
    Betaetigen                  ${TASTE_STOPP}  Steht
    Assert And Hold LED State   false  timeoutAssert=0  timeoutHold=1  testerId=${TESTER_HOCH}  pauseEmulation=true
    Motor Sollte Sein           hoch=false  runter=false
```

- **Pausiert Beim Richtungswechsel** misst die Pause: K1 muss mindestens
  0,45 s aus **bleiben** (`Assert And Hold LED State`) und dann innerhalb
  von 0,1 s anziehen. Damit liegt die Totzeit zwischen 0,45 s und 0,55 s.
- **Stopp Waehrend Der Totzeit** prüft den Fall, an dem ein blockierendes
  `delay_ms()` scheitern würde.

Alle 9 Tests laufen. Gegenprobe mit `kTotzeitMs = 0`: Genau
„Pausiert Beim Richtungswechsel“ schlägt fehl.

Speicher (Debug-Build): FLASH 3292 B (vorher 2908 B), RAM 460 B (vorher
448 B). Das RAM wächst um die Variablen der Totzeit-Verwaltung
(`millisekunden`, `aus_seit`, drei `Motor`-Merker), der Flash um den Code
und die SysTick-Funktionen aus libopencm3.

> **Ausblick auf 3.4:** Weil die Totzeit in `board.cpp` steckt, muss sich
> beim Umbau auf Funktionszeiger niemand um sie kümmern. Egal ob `main.cpp`
> oder eine Aktion in `rollladen.cpp` `board_motor_setzen()` aufruft, die
> Pause ist immer da.
