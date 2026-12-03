/**
 * @file board.cpp
 * @brief Hardwarezugriffe mit libopencm3.
 */
#include "board.h"

#include <libopencm3/cm3/systick.h>
#include <libopencm3/stm32/gpio.h>
#include <libopencm3/stm32/rcc.h>
#include <libopencm3/stm32/usart.h>

namespace {

/* Eingänge: alle an Port C, Pins 0..4 in der Reihenfolge von enum Ereignis */
constexpr uint32_t kEingangPort = GPIOC;
constexpr uint16_t kEingangPins = GPIO0 | GPIO1 | GPIO2 | GPIO3 | GPIO4;

/* Ausgänge */
constexpr uint32_t kRelaisPort = GPIOB;
constexpr uint16_t kRelaisHoch = GPIO8;   // K1
constexpr uint16_t kRelaisRunter = GPIO9; // K2
constexpr uint32_t kLedPort = GPIOA;
constexpr uint16_t kLedPin = GPIO5;       // LD2

/*
 * Umschaltpause beim Richtungswechsel. Der Motor muss stillstehen, bevor er
 * andersherum bestromt wird. Sonst fließt ein hoher Anlaufstrom gegen die
 * noch drehende Masse, und die Kontakte der Schütze verschleißen schnell.
 * Hersteller von Rollladenmotoren fordern typisch mindestens 0,5 s.
 */
constexpr uint32_t kTotzeitMs = 500;

/* UART: USART2 an PA2 (TX) */
constexpr uint32_t kUartPort = GPIOA;
constexpr uint16_t kUartTxPin = GPIO2;

/* Millisekunden seit dem Start. "volatile", weil der SysTick-Interrupt sie
 * ändert, ohne dass der Compiler das in der Hauptschleife sieht. */
volatile uint32_t millisekunden = 0;

/* Totzeit-Verwaltung. Nur die Hauptschleife greift darauf zu. */
Motor motor_soll = MOTOR_AUS;           // was der Automat will
Motor relais_ist = MOTOR_AUS;           // was gerade an den Relais anliegt
Motor letzte_richtung = MOTOR_AUS;      // zuletzt eingeschaltete Richtung
uint32_t aus_seit = 0;                  // Zeitpunkt des letzten Ausschaltens

void relais_schalten(Motor motor)
{
    /* Verriegelung wie bei Wendeschützen: erst beide Relais aus, dann
     * höchstens eines ein. So sind nie beide gleichzeitig an. */
    gpio_clear(kRelaisPort, kRelaisHoch | kRelaisRunter);

    if (motor == MOTOR_HOCH) {
        gpio_set(kRelaisPort, kRelaisHoch);
    } else if (motor == MOTOR_RUNTER) {
        gpio_set(kRelaisPort, kRelaisRunter);
    }

    /* LED leuchtet, solange der Motor läuft */
    if (motor == MOTOR_AUS) {
        gpio_clear(kLedPort, kLedPin);
    } else {
        gpio_set(kLedPort, kLedPin);
    }

    if (motor == MOTOR_AUS) {
        if (relais_ist != MOTOR_AUS) {
            aus_seit = millisekunden;
        }
    } else {
        letzte_richtung = motor;
    }
    relais_ist = motor;
}

/* Darf die gewünschte Richtung jetzt eingeschaltet werden? */
bool einschalten_erlaubt(Motor motor)
{
    if (motor == MOTOR_AUS || motor == letzte_richtung || letzte_richtung == MOTOR_AUS) {
        return true; // gleiche Richtung oder erste Fahrt: keine Pause nötig
    }
    /* Subtraktion statt "aus_seit + kTotzeitMs": bleibt auch beim Überlauf
     * des Zählers nach 49 Tagen richtig. */
    return (millisekunden - aus_seit) >= kTotzeitMs;
}

void takt_einrichten()
{
    /* Internen HSI-Oszillator nutzen: läuft in Renode zuverlässig */
    rcc_clock_setup_pll(&rcc_hsi_configs[RCC_CLOCK_HSI_48MHZ]);
    rcc_periph_clock_enable(RCC_GPIOA);
    rcc_periph_clock_enable(RCC_GPIOB);
    rcc_periph_clock_enable(RCC_GPIOC);
    rcc_periph_clock_enable(RCC_USART2);

    /* SysTick: 48 MHz / 8 / 6000 = 1 kHz, also ein Interrupt je Millisekunde */
    systick_set_clocksource(STK_CSR_CLKSOURCE_AHB_DIV8);
    systick_set_reload(6000U - 1U);
    systick_clear(); // Zählerstand nach dem Reset ist undefiniert: auf 0 setzen
    systick_interrupt_enable();
    systick_counter_enable();
}

void gpios_einrichten()
{
    /* Eingänge mit Pull-up: Beim F1 wählt das ODR-Bit zwischen Pull-up (1)
     * und Pull-down (0). Ein betätigter Taster zieht den Pin auf 0. */
    gpio_set_mode(kEingangPort, GPIO_MODE_INPUT, GPIO_CNF_INPUT_PULL_UPDOWN, kEingangPins);
    gpio_set(kEingangPort, kEingangPins);

    /* Relais zuerst ausschalten, dann als Ausgang schalten */
    gpio_clear(kRelaisPort, kRelaisHoch | kRelaisRunter);
    gpio_set_mode(kRelaisPort, GPIO_MODE_OUTPUT_2_MHZ, GPIO_CNF_OUTPUT_PUSHPULL,
                  kRelaisHoch | kRelaisRunter);

    gpio_clear(kLedPort, kLedPin);
    gpio_set_mode(kLedPort, GPIO_MODE_OUTPUT_2_MHZ, GPIO_CNF_OUTPUT_PUSHPULL, kLedPin);

    gpio_set_mode(kUartPort, GPIO_MODE_OUTPUT_50_MHZ, GPIO_CNF_OUTPUT_ALTFN_PUSHPULL, kUartTxPin);
}

void uart_einrichten()
{
    usart_set_baudrate(USART2, 115200);
    usart_set_databits(USART2, 8);
    usart_set_stopbits(USART2, USART_STOPBITS_1);
    usart_set_mode(USART2, USART_MODE_TX);
    usart_set_parity(USART2, USART_PARITY_NONE);
    usart_set_flow_control(USART2, USART_FLOWCONTROL_NONE);
    usart_enable(USART2);
}

} // namespace

extern "C" void SysTick_Handler()
{
    millisekunden = millisekunden + 1;
}

void board_init()
{
    takt_einrichten();
    gpios_einrichten();
    uart_einrichten();
}

uint8_t board_eingaenge_lesen()
{
    /* Aktiv low: gelesene 0 heißt "betätigt". Deshalb invertieren. */
    const uint16_t pegel = gpio_get(kEingangPort, kEingangPins);
    const uint16_t betaetigt = static_cast<uint16_t>(~pegel) & kEingangPins;
    return static_cast<uint8_t>(betaetigt); // PC0..PC4 sind schon Bit 0..4
}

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

void board_text_senden(const char *text)
{
    while (*text != '\0') {
        usart_send_blocking(USART2, static_cast<uint16_t>(*text));
        ++text;
    }
}
