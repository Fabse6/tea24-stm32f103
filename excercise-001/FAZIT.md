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
