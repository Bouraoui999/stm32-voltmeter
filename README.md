# STM32F303RE Digital Voltmeter with PWM LED Display

Bare-metal embedded C project for the **STM32 Nucleo-F303RE** board.  
Developed as part of the **Microcomputertechnik** module at Berliner Hochschule für Technik.

---

## What it does

Reads an analog voltage (0–3.3 V) from a potentiometer on **PA0**, then:

- Shows the voltage level as **LED brightness** on PA5 (LD2) via TIM2 PWM
- Prints the measured voltage and duty cycle every 500 ms over **USART2** (115200 baud)
- Pressing the **USER button** (PC13) switches between **continuous** and **single-shot** measurement mode

```
Spannung: 1.650 V  |  Duty-Cycle: 50 %  [Dauer]
Spannung: 2.640 V  |  Duty-Cycle: 80 %  [Dauer]
Modus: Einzelmessung
Spannung: 2.640 V  |  Duty-Cycle: 80 %  [Einzel]
```

---

## Hardware

| Pin | Function | Connected to |
|-----|----------|-------------|
| PA0 (A0) | ADC1_IN1 | Potentiometer wiper |
| PA2 | USART2_TX (AF7) | PC via ST-Link VCP |
| PA5 | TIM2_CH1 (AF1) | Onboard LED LD2 |
| PC13 | GPIO Input | Onboard USER button |

See [docs/wiring.md](docs/wiring.md) for the circuit diagram.

---

## Peripherals used (bare-metal register programming)

| Peripheral | Configuration | Purpose |
|-----------|--------------|---------|
| **RCC** | AHB/APB1 clock enables | Clock distribution |
| **GPIO** | AF1, AF7, Analog, Input | Pin multiplexing |
| **TIM2** | PWM mode 1, PSC=7, ARR=999 | 1 kHz LED brightness |
| **USART2** | 115200 baud, 8N1, TX polling | Serial debug output |
| **ADC1** | 12-bit, CH1, 61.5-cycle sample | Voltage measurement |
| **SysTick** | 1 ms interrupt | Software timing |

---

## How it works — key calculations

**PWM frequency:**
```
TIM2 clock = 8 MHz (HSI)
Prescaler  = PSC + 1 = 8   →  TIM2 tick = 1 MHz
Period     = ARR + 1 = 1000 →  f_PWM    = 1 kHz
```

**Duty cycle from ADC:**
```
CCR1 = adc_value × ARR / 4095
     = adc_value × 999 / 4095
```

At `adc_value = 2047` (≈1.65 V): CCR1 ≈ 499 → Duty = 50%

**USART baud rate:**
```
BRR = PCLK1 / Baud = 8 000 000 / 115 200 ≈ 69
```

**ADC voltage conversion:**
```
U [mV] = adc_value × 3300 / 4095
```

---

## ADC Initialisation (STM32F303 specific)

The STM32F303 ADC requires three steps before the first conversion:

1. Enable voltage regulator (`ADVREGEN = 01`), wait ≥ 10 µs
2. Run calibration (`ADCAL = 1`), wait until hardware clears it
3. Enable ADC (`ADEN = 1`), wait for `ADRDY = 1`

This differs from STM32F1 (no regulator step) and is documented in RM0316 §13.3.

---

## How to use

1. Open **STM32CubeIDE** → New C Project → Empty project for Nucleo-F303RE
2. Replace generated `main.c` with `src/main.c` from this repo
3. Add the CMSIS device headers to the include path
4. Flash to board → open serial terminal at 115200 baud
5. Turn potentiometer → observe LED brightness and terminal output

---

## Concepts demonstrated

- **Register-level peripheral configuration** (no HAL, no abstraction layer)
- **Alternate Function mapping** (GPIO AFR register, AF1 and AF7)
- **Timer PWM** (TIM2 in Output Compare PWM Mode 1)
- **ADC calibration sequence** (mandatory on STM32F3 series)
- **Polling-based UART** TX without interrupt
- **SysTick** as software timer for non-blocking delays
- **Button debouncing** via edge detection + short delay
