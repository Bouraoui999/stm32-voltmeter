/**
 * STM32F303RE  --  Digitales Voltmeter mit PWM-LED-Anzeige
 * ==========================================================
 *
 * Haerdware (Nucleo-F303RE):
 *   PA0  -- ADC1_IN1  : Eingang Potentiometer (0 ... 3,3 V)
 *   PA2  -- USART2_TX : Serielle Ausgabe an PC (ST-Link VCP)
 *   PA5  -- TIM2_CH1  : Onboard-LED LD2  (PWM, Helligkeit = Spannung)
 *   PC13 -- GPIO_IN   : USER-Button (aktiv LOW)
 *
 * Funktion:
 *   Der ADC liest die Spannung am Potentiometer (0-3,3 V).
 *   Die LED-Helligkeit (TIM2 PWM) zeigt den Messwert proportional an.
 *   USART2 gibt alle 500 ms die Spannung und den Duty-Cycle aus.
 *   Der USER-Button wechselt zwischen Dauermessung und Einzelmessung.
 *
 * Systemtakt: HSI = 8 MHz (interner RC-Oszillator, kein PLL noetig)
 *
 * Peripherie-Konfiguration:
 *   TIM2 : PSC=7, ARR=999  -> PWM-Frequenz = 1 kHz
 *   USART2: BRR=69          -> Baudrate    = 115200
 *   ADC1  : 12-Bit, Single Conversion, CH1 (PA0), 61,5 Zyklen Abtastzeit
 *   SysTick: LOAD=7999      -> Interrupt  = 1 kHz (1 ms Tick)
 */

#include "stm32f3xx.h"
#include <stdint.h>

/* ------------------------------------------------------------------
 * Makros und Konstanten
 * ------------------------------------------------------------------ */
#define F_CPU      8000000UL          /* Systemtakt: HSI 8 MHz        */
#define BAUD       115200UL
#define BAUD_DIV   (F_CPU / BAUD)     /* USART2 BRR = 69              */

#define TIM_PSC    7U                 /* TIM2 Prescaler: 8MHz/8=1MHz  */
#define TIM_ARR    999U               /* TIM2 Periode: 1MHz/1000=1kHz */

#define VREF_MV    3300UL             /* Referenzspannung in mV       */
#define ADC_MAX    4095UL             /* 12-Bit ADC Maxwert           */

/* ------------------------------------------------------------------
 * Globale Variablen
 * ------------------------------------------------------------------ */
static volatile uint32_t g_tick = 0;   /* ms-Zaehler (SysTick)       */
static volatile uint8_t  g_single = 0; /* 0=Dauermessung, 1=Einzelmessung */

/* ------------------------------------------------------------------
 * SysTick-Interrupthandler: 1 ms Tick
 * ------------------------------------------------------------------ */
void SysTick_Handler(void)
{
    g_tick++;
}

/* ------------------------------------------------------------------
 * Hilfsfunktionen: Warten, USART-Ausgabe
 * ------------------------------------------------------------------ */
static void delay_ms(uint32_t ms)
{
    uint32_t start = g_tick;
    while ((g_tick - start) < ms);
}

static void uart_putc(char c)
{
    /* Warte bis Sendepuffer leer (TXE-Flag gesetzt) */
    while (!(USART2->ISR & USART_ISR_TXE));
    USART2->TDR = (uint8_t)c;
}

static void uart_puts(const char *s)
{
    while (*s) uart_putc(*s++);
}

/* Gibt eine vorzeichenlose ganze Zahl als ASCII-Dezimalzahl aus */
static void uart_putuint(uint32_t val)
{
    char  buf[10];
    uint8_t n = 0;
    if (val == 0) { uart_putc('0'); return; }
    while (val > 0) {
        buf[n++] = '0' + (uint8_t)(val % 10);
        val /= 10;
    }
    /* Ziffern liegen umgekehrt im Puffer -> rueckwaerts ausgeben */
    while (n > 0) uart_putc(buf[--n]);
}

/* Gibt ADC-Rohwert als Spannung "X.XXX V" aus */
static void uart_putvolt(uint16_t adc)
{
    /* Spannung in mV: U_mV = adc * 3300 / 4095 */
    uint32_t mv = ((uint32_t)adc * VREF_MV) / ADC_MAX;

    uart_putuint(mv / 1000);           /* Vorkomma                    */
    uart_putc('.');
    uint32_t frac = mv % 1000;
    if (frac < 100) uart_putc('0');    /* fuehrende Nullen nach Punkt */
    if (frac < 10)  uart_putc('0');
    uart_putuint(frac);                /* Nachkomma                   */
    uart_puts(" V");
}

/* ------------------------------------------------------------------
 * RCC: Takt fuer Peripheriebloecke freischalten
 * ------------------------------------------------------------------ */
static void rcc_init(void)
{
    /*
     * AHB-Bus: GPIOA, GPIOC, ADC12
     * APB1-Bus: TIM2, USART2
     */
    RCC->AHBENR  |= RCC_AHBENR_GPIOAEN   /* GPIOA */
                 |  RCC_AHBENR_GPIOCEN   /* GPIOC */
                 |  RCC_AHBENR_ADC12EN;  /* ADC1/ADC2 */

    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN   /* TIM2  */
                 |  RCC_APB1ENR_USART2EN; /* USART2 */

    /*
     * ADC12-Takt: synchron mit HCLK geteilt durch 1
     * RCC_CFGR2 Bits [8:4] (ADC12PRES):
     *   10000b = HCLK/1  ->  Bit4=1, Bits3:0=0
     */
    RCC->CFGR2 &= ~RCC_CFGR2_ADC12PRES;
    RCC->CFGR2 |=  RCC_CFGR2_ADC12PRES_4; /* = 0x10 << 4 */
}

/* ------------------------------------------------------------------
 * GPIO: Pins konfigurieren
 * ------------------------------------------------------------------ */
static void gpio_init(void)
{
    /*
     * PA0 -- Analogeingang fuer ADC1_IN1
     * MODER = 11 (analog)
     */
    GPIOA->MODER |= (3U << (0U * 2U));

    /*
     * PA2 -- USART2_TX, Alternate Function 7
     * MODER = 10 (AF), AFR[0] Nibble 2 = 7
     */
    GPIOA->MODER &= ~(3U << (2U * 2U));
    GPIOA->MODER |=  (2U << (2U * 2U));
    GPIOA->AFR[0] &= ~(0xFU << (2U * 4U));
    GPIOA->AFR[0] |=  (7U   << (2U * 4U));  /* AF7 = USART2 */

    /*
     * PA5 -- TIM2_CH1 PWM, Alternate Function 1
     * MODER = 10 (AF), AFR[0] Nibble 5 = 1
     */
    GPIOA->MODER &= ~(3U << (5U * 2U));
    GPIOA->MODER |=  (2U << (5U * 2U));
    GPIOA->AFR[0] &= ~(0xFU << (5U * 4U));
    GPIOA->AFR[0] |=  (1U   << (5U * 4U));  /* AF1 = TIM2 */

    /*
     * PC13 -- USER-Button, Eingang mit internem Pull-up
     * MODER = 00 (Eingang, Standardwert nach Reset)
     * PUPDR = 01 (Pull-up)
     * Hinweis: LOW = Taste gedrueckt
     */
    GPIOC->MODER &= ~(3U << (13U * 2U));    /* sicherstellen: Eingang */
    GPIOC->PUPDR &= ~(3U << (13U * 2U));
    GPIOC->PUPDR |=  (1U << (13U * 2U));    /* Pull-up aktivieren     */
}

/* ------------------------------------------------------------------
 * TIM2: PWM-Modus auf Channel 1 (PA5)
 * ------------------------------------------------------------------ */
static void tim2_init(void)
{
    TIM2->PSC  = TIM_PSC;  /* Prescaler: 8 MHz / 8 = 1 MHz            */
    TIM2->ARR  = TIM_ARR;  /* Auto-Reload: 1 MHz / 1000 = 1 kHz PWM  */
    TIM2->CCR1 = 0;        /* Startvalue: Duty-Cycle = 0 %            */

    /*
     * CCMR1: OC1M = 110 (PWM-Modus 1)
     *   Ausgang HIGH solange TIM2->CNT < TIM2->CCR1
     * OC1PE = 1: Preload-Register fuer CCR1 aktivieren
     */
    TIM2->CCMR1 &= ~TIM_CCMR1_OC1M;
    TIM2->CCMR1 |=  TIM_CCMR1_OC1M_2 | TIM_CCMR1_OC1M_1; /* = 0x60 */
    TIM2->CCMR1 |=  TIM_CCMR1_OC1PE;

    TIM2->CR1   |=  TIM_CR1_ARPE;    /* Auto-Reload Preload Enable    */
    TIM2->CCER  |=  TIM_CCER_CC1E;   /* Kanal 1 Ausgang aktivieren    */
    TIM2->EGR   |=  TIM_EGR_UG;      /* Update-Event: PSC/ARR laden   */
    TIM2->CR1   |=  TIM_CR1_CEN;     /* Zaehler starten               */
}

/* ------------------------------------------------------------------
 * USART2: Serielle Schnittstelle (TX, 115200 Baud, 8N1)
 * ------------------------------------------------------------------ */
static void usart2_init(void)
{
    /*
     * BRR = PCLK1 / Baudrate = 8 MHz / 115200 = 69
     * 8 Datenbits, keine Paritaet, 1 Stoppbit (Standard nach Reset)
     */
    USART2->BRR = (uint16_t)BAUD_DIV;
    USART2->CR1 = USART_CR1_TE        /* Sender aktivieren            */
                | USART_CR1_UE;       /* USART aktivieren             */
}

/* ------------------------------------------------------------------
 * ADC1: 12-Bit Single Conversion, Kanal 1 (PA0)
 * ------------------------------------------------------------------ */
static void adc1_init(void)
{
    /*
     * Schritt 1: Spannungsregler des ADC aktivieren
     * ADVREGEN muss von 00 auf 01 gesetzt werden (nie direkt)
     */
    ADC1->CR &= ~ADC_CR_ADVREGEN;
    ADC1->CR |=  ADC_CR_ADVREGEN_0;  /* ADVREGEN = 01: eingeschaltet */
    delay_ms(1);                      /* mind. 10 us warten           */

    /*
     * Schritt 2: Kalibrierung starten (Single-Ended Mode)
     * ADCALDIF = 0 (Single-Ended, Standard)
     * ADCAL = 1 starten, warten bis ADCAL von Hardware auf 0 geloescht
     */
    ADC1->CR &= ~ADC_CR_ADCALDIF;
    ADC1->CR |=  ADC_CR_ADCAL;
    while (ADC1->CR & ADC_CR_ADCAL); /* Warte auf Ende der Kalibrierung */

    /*
     * Schritt 3: ADC einschalten
     * ADEN = 1, dann warten bis ADRDY = 1
     */
    ADC1->CR |= ADC_CR_ADEN;
    while (!(ADC1->ISR & ADC_ISR_ADRDY)); /* Warte bis ADC bereit    */

    /*
     * Sequenz: nur 1 Wandlung (L[3:0] = 0000 in SQR1, Standard)
     * SQ1 = Kanal 1 (PA0): Bits [10:6] in SQR1
     */
    ADC1->SQR1 = (1U << 6U);  /* SQ1 = Kanal 1                       */

    /*
     * Abtastzeit Kanal 1: 61,5 Taktzyklen
     * SMPR1 Bits [5:3] (SMP1): 101b = 61,5 Zyklen
     */
    ADC1->SMPR1 |= (5U << 3U); /* SMP1 = 61,5 Zyklen                 */

    /* Single-Conversion-Modus: CONT = 0 (Standard nach Reset)        */
}

/* ADC-Einzelwandlung starten und Ergebnis lesen (0-4095) */
static uint16_t adc1_read(void)
{
    ADC1->CR |= ADC_CR_ADSTART;          /* Wandlung starten          */
    while (!(ADC1->ISR & ADC_ISR_EOC));  /* Warte auf EOC-Flag        */
    return (uint16_t)(ADC1->DR);         /* Lesen loescht EOC-Flag    */
}

/* ------------------------------------------------------------------
 * Hauptprogramm
 * ------------------------------------------------------------------ */
int main(void)
{
    /* SysTick: 1 ms Interrupt bei 8 MHz */
    SysTick_Config(F_CPU / 1000U);      /* LOAD = 7999                */

    rcc_init();
    gpio_init();
    tim2_init();
    usart2_init();
    adc1_init();

    uart_puts("\r\n=== STM32F303RE Digitales Voltmeter ===\r\n");
    uart_puts("Modus: Dauermessung | Button: Modus wechseln\r\n\r\n");

    uint32_t last_print  = 0;  /* Zeitstempel letzte Ausgabe          */
    uint8_t  btn_prev    = 1;  /* vorheriger Tastenstatus (1=offen)   */
    uint16_t adc_val     = 0;
    uint8_t  measured    = 0;  /* fuer Einzelmessung: wurde gemessen? */

    while (1)
    {
        /* --- Tastendruck erkennen (flankengetriggert, entprellt) --- */
        uint8_t btn_now = (GPIOC->IDR >> 13U) & 1U; /* 0=gedrueckt  */
        if (btn_prev == 1U && btn_now == 0U) {       /* fallende Flanke */
            delay_ms(20);                            /* Entprellen      */
            g_single ^= 1U;                          /* Modus toggeln   */
            measured = 0;
            uart_puts(g_single ? "Modus: Einzelmessung\r\n"
                               : "Modus: Dauermessung\r\n");
        }
        btn_prev = btn_now;

        /* --- Messung ----------------------------------------------- */
        if (!g_single || !measured) {
            adc_val = adc1_read();
            measured = 1;

            /*
             * PWM Duty-Cycle proportional zur Spannung setzen:
             * CCR1 = adc_val * ARR / ADC_MAX
             * Bei adc_val=0    -> CCR1=0   -> LED aus
             * Bei adc_val=4095 -> CCR1=999 -> LED voll an
             */
            TIM2->CCR1 = (uint32_t)adc_val * TIM_ARR / ADC_MAX;
        }

        /* --- Ausgabe alle 500 ms ------------------------------------ */
        if ((g_tick - last_print) >= 500U) {
            last_print = g_tick;

            uart_puts("Spannung: ");
            uart_putvolt(adc_val);

            uart_puts("  |  Duty-Cycle: ");
            uart_putuint(TIM2->CCR1 * 100U / TIM_ARR);
            uart_puts(" %");

            uart_puts(g_single ? "  [Einzel]\r\n" : "  [Dauer]\r\n");
        }
    }
}
