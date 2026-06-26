# Schaltungsaufbau

## Benötigte Bauteile

| Bauteil | Anzahl |
|---------|--------|
| STM32 Nucleo-F303RE | 1 |
| Potentiometer 10 kΩ | 1 |
| USB-Kabel (Micro-USB) | 1 |

## Verdrahtung Potentiometer → Nucleo

```
        +3.3V (Nucleo Pin)
           |
          [R]  linker Anschluss des Potentiometers
          [R]
          [R]  Mittelabgriff (Wiper) --> PA0 (A0 auf Nucleo-Header)
          [R]
          [R]  rechter Anschluss
           |
          GND (Nucleo Pin)
```

| Potentiometer | Nucleo Pin | Beschreibung |
|--------------|-----------|-------------|
| Linker Pin | 3.3V | Versorgung |
| Mittelabgriff | A0 (= PA0) | Messspannung 0–3,3 V |
| Rechter Pin | GND | Masse |

Die Onboard-LED LD2 (PA5) leuchtet proportional zur eingestellten Spannung:
- Potentiometer ganz links (0 V) → LED aus
- Potentiometer ganz rechts (3,3 V) → LED voll an

## Serielle Ausgabe (Terminal)

- Verbindung: Micro-USB-Kabel (ST-Link VCP)
- Baudrate: **115200** Baud, 8N1
- Programm: PuTTY, TeraTerm oder Arduino Serial Monitor

Beispielausgabe:
```
=== STM32F303RE Digitales Voltmeter ===
Modus: Dauermessung | Button: Modus wechseln

Spannung: 1.650 V  |  Duty-Cycle: 50 %  [Dauer]
Spannung: 2.310 V  |  Duty-Cycle: 70 %  [Dauer]
Modus: Einzelmessung
Spannung: 2.310 V  |  Duty-Cycle: 70 %  [Einzel]
```
