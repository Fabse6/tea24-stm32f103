/**
 * @file rollladen.h
 * @brief Zustandsautomat der Rollladensteuerung.
 *
 * Mealy-Automat: Der Motor wird beim ÜBERGANG geschaltet. Jede Zelle der
 * Übergangstabelle enthält dazu einen Zeiger auf eine Aktion.
 *
 * Achtung: Seit dem Umbau kennt rollladen.cpp die Hardware (board.h),
 * weil die Aktionen board_motor_setzen() aufrufen.
 */
#pragma once

#include <cstdint>

/* Die Zustände des Rollladens. Die Reihenfolge ist zugleich die
 * Zeilennummer in der Übergangstabelle. */
enum Zustand : uint8_t {
    ZUSTAND_FAEHRT_RUNTER, // Startzustand: Position unbekannt, erst nach unten
    ZUSTAND_UNTEN,
    ZUSTAND_FAEHRT_HOCH,
    ZUSTAND_OBEN,
    ZUSTAND_STEHT,         // irgendwo dazwischen angehalten (Stopp-Taste)
    ZUSTAND_FEHLER,        // unplausibler Endschalter: Motor aus, nur Reset hilft
    ANZAHL_ZUSTAENDE       // kein echter Zustand, nur die Anzahl
};

/* Die Ereignisse. Die Reihenfolge ist zugleich die Spaltennummer in der
 * Übergangstabelle und die Bitnummer in board_eingaenge_lesen(). */
enum Ereignis : uint8_t {
    EREIGNIS_TASTE_HOCH,
    EREIGNIS_TASTE_RUNTER,
    EREIGNIS_ENDSCHALTER_OBEN,
    EREIGNIS_ENDSCHALTER_UNTEN,
    EREIGNIS_TASTE_STOPP,                  // PC4
    ANZAHL_EREIGNISSE,                     // kein echtes Ereignis
    EREIGNIS_KEINS = ANZAHL_EREIGNISSE     // "nichts passiert"
};

/* Was der Motor tun soll. */
enum Motor : uint8_t {
    MOTOR_AUS,
    MOTOR_HOCH,
    MOTOR_RUNTER
};

constexpr Zustand START_ZUSTAND = ZUSTAND_FAEHRT_RUNTER;

/* Startet den Automaten: schaltet den Motor für den Startzustand ein und
 * liefert START_ZUSTAND. Nötig, weil der Startzustand ohne Übergang
 * erreicht wird und deshalb keine Aktion aus der Tabelle läuft. */
Zustand rollladen_starten();

/* Führt die Aktion des Übergangs aus (falls es eine gibt) und liefert den
 * Folgezustand. Ein unbekanntes Ereignis ändert nichts. */
Zustand rollladen_naechster_zustand(Zustand aktuell, Ereignis ereignis);

/* Liefert einen lesbaren Namen für die Ausgabe über die UART. */
const char *rollladen_name(Zustand zustand);
