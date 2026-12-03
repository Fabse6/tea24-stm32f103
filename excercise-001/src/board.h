/**
 * @file board.h
 * @brief Alles, was mit der Hardware des Nucleo-F103RB zu tun hat.
 *
 * Belegung (gedanklich, wie an einer echten Anlage):
 *
 *   Eingänge (Port C, aktiv low mit Pull-up, wie der Taster B1 auf dem Nucleo)
 *     PC0  Taste hoch
 *     PC1  Taste runter
 *     PC2  Endschalter oben
 *     PC3  Endschalter unten
 *     PC4  Taste Stopp
 *
 *   Ausgänge
 *     PB8  Relais K1: Motor hoch
 *     PB9  Relais K2: Motor runter
 *          Zwischen "hoch" und "runter" liegt immer eine Totzeit, in der
 *          beide Relais aus sind (Umschaltpause, siehe board_motor_setzen()).
 *     PA5  LED LD2:   Motor läuft
 *     PA2  USART2 TX: Statusmeldungen (ST-LINK Virtual COM Port, 115200 Baud)
 */
#pragma once

#include <cstdint>

#include "rollladen.h"

/* Takt, GPIOs und UART einrichten. Danach sind beide Relais aus. */
void board_init();

/* Liest alle fünf Eingänge. Bitnummer wie enum Ereignis, 1 = betätigt. */
uint8_t board_eingaenge_lesen();

/* Gibt vor, was der Motor tun soll. Es ist nie mehr als ein Relais an.
 *
 * Wechselt die Drehrichtung, schaltet die Funktion beide Relais aus und
 * die neue Richtung erst nach der Totzeit ein (siehe board_zyklus()).
 * Der Aufrufer muss davon nichts wissen. */
void board_motor_setzen(Motor motor);

/* Muss in der Hauptschleife ständig aufgerufen werden. Schaltet eine
 * zurückgehaltene Drehrichtung ein, sobald die Totzeit abgelaufen ist. */
void board_zyklus();

/* Gibt einen Text über die UART aus. */
void board_text_senden(const char *text);
