/**
 * @file rollladen.cpp
 * @brief Zustandsautomat als Übergangstabelle.
 */
#include "rollladen.h"

#include "board.h" // die Aktionen schalten den Motor

namespace {

/* ---- Aktionen: werden beim Übergang ausgeführt ------------------------- */

void motor_hoch()
{
    board_motor_setzen(MOTOR_HOCH);
}

void motor_runter()
{
    board_motor_setzen(MOTOR_RUNTER);
}

void motor_aus()
{
    board_motor_setzen(MOTOR_AUS);
}

void fehler_melden()
{
    board_motor_setzen(MOTOR_AUS);
    board_text_senden("Endschalter unplausibel, bitte Anlage pruefen\r\n");
}

/* Eine Zelle der Tabelle: wohin, und was dabei zu tun ist */
struct Uebergang {
    Zustand folgezustand;
    void (*aktion)();   // nullptr: nichts zu tun
};

/* Kurzschreibweisen, damit die Tabelle lesbar bleibt */
constexpr Zustand FR = ZUSTAND_FAEHRT_RUNTER;
constexpr Zustand UN = ZUSTAND_UNTEN;
constexpr Zustand FH = ZUSTAND_FAEHRT_HOCH;
constexpr Zustand OB = ZUSTAND_OBEN;
constexpr Zustand ST = ZUSTAND_STEHT;
constexpr Zustand FE = ZUSTAND_FEHLER;

/*
 * Die Übergangstabelle: Zeile = aktueller Zustand, Spalte = Ereignis,
 * Inhalt = Folgezustand UND Aktion.
 *
 * Ignorierte Ereignisse (Folgezustand = eigener Zustand) haben die Aktion
 * nullptr. "const" legt die Tabelle samt Funktionszeigern in den Flash.
 * Der CTest "rollladen_tabelle_in_rodata" prüft das.
 */
const Uebergang uebergangstabelle[ANZAHL_ZUSTAENDE][ANZAHL_EREIGNISSE] = {
    //                    TASTE_HOCH            TASTE_RUNTER           ENDSCHALTER_OBEN        ENDSCHALTER_UNTEN       TASTE_STOPP
    /* FAEHRT_RUNTER */ { {FH, motor_hoch},     {FR, nullptr},         {FR, nullptr},          {UN, motor_aus},        {ST, motor_aus}  },
    /* UNTEN         */ { {FH, motor_hoch},     {UN, nullptr},         {FE, fehler_melden},    {UN, nullptr},          {UN, nullptr}    },
    /* FAEHRT_HOCH   */ { {FH, nullptr},        {FR, motor_runter},    {OB, motor_aus},        {FE, fehler_melden},    {ST, motor_aus}  },
    /* OBEN          */ { {OB, nullptr},        {FR, motor_runter},    {OB, nullptr},          {FE, fehler_melden},    {OB, nullptr}    },
    /* STEHT         */ { {FH, motor_hoch},     {FR, motor_runter},    {FE, fehler_melden},    {FE, fehler_melden},    {ST, nullptr}    },
    /* FEHLER        */ { {FE, nullptr},        {FE, nullptr},         {FE, nullptr},          {FE, nullptr},          {FE, nullptr}    },
};

/*
 * Warum FAEHRT_RUNTER + ENDSCHALTER_OBEN kein Fehler ist: Nach dem
 * Einschalten ist die Position unbekannt. Steht der Rollladen oben, meldet
 * der obere Endschalter beim ersten Abfragen "betätigt". Das ist plausibel.
 *
 * Alle anderen Endschalter, die nicht zur Fahrtrichtung passen, deuten auf
 * einen Defekt hin (Kabelbruch, verklemmter Schalter, vertauschte Adern).
 * Dann hält die Steuerung den Motor an und bleibt im Fehlerzustand, bis
 * jemand nachsieht und neu startet.
 *
 * STEHT: Der Motor ist aus, der Rollladen steht irgendwo zwischen den
 * Endschaltern. Spricht jetzt ein Endschalter an, hat sich etwas bewegt,
 * das sich nicht bewegen dürfte: wie bei UNTEN/OBEN ein Fehler.
 */

/* Namen je Zustand. Beide "const" sind nötig: Zeiger UND Text liegen im Flash. */
const char *const name_je_zustand[ANZAHL_ZUSTAENDE] = {
    "Faehrt runter",
    "Unten",
    "Faehrt hoch",
    "Oben",
    "Steht",
    "Fehler",
};

} // namespace

Zustand rollladen_starten()
{
    /* Der Startzustand FAEHRT_RUNTER wird ohne Übergang erreicht. Ohne
     * diesen Aufruf bliebe der Motor aus, und der Automat wartete in
     * "Faehrt runter" auf einen Endschalter, der nie kommt. */
    motor_runter();
    return START_ZUSTAND;
}

Zustand rollladen_naechster_zustand(Zustand aktuell, Ereignis ereignis)
{
    /* Schutz vor einem Zugriff außerhalb der Tabelle */
    if (aktuell >= ANZAHL_ZUSTAENDE || ereignis >= ANZAHL_EREIGNISSE) {
        return aktuell;
    }

    const Uebergang &zelle = uebergangstabelle[aktuell][ereignis];
#ifndef ROLLLADEN_OHNE_NULLPTR_PRUEFUNG
    if (zelle.aktion != nullptr) {
        zelle.aktion(); // Aufruf über den Funktionszeiger
    }
#else
    /* Teil 3.5: absichtlich OHNE Prüfung. Ignorierte Ereignisse springen
     * dann an Adresse 0 (Target rollladen_ohne_pruefung). */
    zelle.aktion();
#endif
    return zelle.folgezustand;
}

const char *rollladen_name(Zustand zustand)
{
    if (zustand >= ANZAHL_ZUSTAENDE) {
        return "?";
    }
    return name_je_zustand[zustand];
}
