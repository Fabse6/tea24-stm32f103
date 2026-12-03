/**
 * @file pc_test.cpp
 * @brief Musterlösung 001, Teil 3.4: der Automat auf dem PC, ohne board.cpp.
 *
 * rollladen.cpp ruft board_motor_setzen() und board_text_senden() auf. Es
 * kennt davon aber nur die DEKLARATION aus board.h. Welche Definition
 * dazukommt, entscheidet erst der Linker. Auf dem STM32 ist es board.cpp,
 * hier sind es die beiden Attrappen unten, die nur mitschreiben.
 *
 * Bauen und starten (aus dem Hauptverzeichnis), mit dem PC-Compiler:
 *   g++ -std=c++17 -Wall -Wextra -I excercise-001/src \
 *       excercise-001/demo/pc_test.cpp excercise-001/src/rollladen.cpp -o pc_test
 *   ./pc_test
 */
#include <cstdio>
#include <cstdlib>

#include "board.h"
#include "rollladen.h"

/* ---- Attrappen statt board.cpp ------------------------------------------ */

namespace {
int aufrufe = 0;              // wie oft wurde der Motor geschaltet?
Motor letzter_motor = MOTOR_AUS;
int meldungen = 0;            // wie viele Texte wurden gesendet?
} // namespace

void board_motor_setzen(Motor motor)
{
    aufrufe++;
    letzter_motor = motor;
}

void board_text_senden(const char * /*text*/)
{
    meldungen++;
}

/* ---- ein kleines Prüfgerüst --------------------------------------------- */

namespace {
int fehler = 0;

void pruefe(bool bedingung, const char *was)
{
    std::printf("%s  %s\n", bedingung ? "OK    " : "FEHLER", was);
    if (!bedingung) {
        fehler++;
    }
}
} // namespace

int main()
{
    Zustand z = rollladen_starten();
    pruefe(z == ZUSTAND_FAEHRT_RUNTER, "Start: Faehrt runter");
    pruefe(aufrufe == 1 && letzter_motor == MOTOR_RUNTER, "Start: Motor runter (rollladen_starten)");

    z = rollladen_naechster_zustand(z, EREIGNIS_ENDSCHALTER_UNTEN);
    pruefe(z == ZUSTAND_UNTEN, "ES unten: Unten");
    pruefe(aufrufe == 2 && letzter_motor == MOTOR_AUS, "ES unten: Aktion motor_aus");

    z = rollladen_naechster_zustand(z, EREIGNIS_TASTE_RUNTER);
    pruefe(z == ZUSTAND_UNTEN, "Taste runter in Unten: ignoriert");
    pruefe(aufrufe == 2, "Taste runter in Unten: keine Aktion (nullptr)");

    z = rollladen_naechster_zustand(z, EREIGNIS_TASTE_HOCH);
    pruefe(z == ZUSTAND_FAEHRT_HOCH && letzter_motor == MOTOR_HOCH, "Taste hoch: Faehrt hoch, motor_hoch");

    z = rollladen_naechster_zustand(z, EREIGNIS_TASTE_STOPP);
    pruefe(z == ZUSTAND_STEHT && letzter_motor == MOTOR_AUS, "Stopp: Steht, motor_aus");

    z = rollladen_naechster_zustand(z, EREIGNIS_ENDSCHALTER_OBEN);
    pruefe(z == ZUSTAND_FEHLER && letzter_motor == MOTOR_AUS, "ES oben in Steht: Fehler, Motor aus");
    pruefe(meldungen == 1, "ES oben in Steht: fehler_melden hat einen Text gesendet");

    const int vorher = aufrufe;
    for (int e = 0; e < ANZAHL_EREIGNISSE; e++) {
        z = rollladen_naechster_zustand(z, static_cast<Ereignis>(e));
    }
    pruefe(z == ZUSTAND_FEHLER && aufrufe == vorher, "Fehler: alle Ereignisse ignoriert, keine Aktion");

    std::printf("\n%s\n", fehler == 0 ? "Alle Pruefungen bestanden." : "Es gab Fehler!");
    return fehler == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
