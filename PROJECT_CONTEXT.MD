# Project Context — High Voltage Pulse Supply (STM32H747 / Arduino GIGA R1)

_Last updated: 2025-10-25_

## Overview
This project builds a robust, adjustable **high-voltage pulse-power supply** using an **Arduino GIGA R1 (STM32H747XI)**.  
The MCU’s **HRTIM1 Timer E Output 2** (PG7 / D53, AF3) provides the precision PWM.  
The system must operate in both **Continuous** and **Burst** modes.

### Goals
- Frequency range: max possible down to 10 kHz (or lower with prescaler)
- Duty range: 1–99 %
- HRTIM stops cleanly and releases D53 to high-Z when idle
- UI on the **Arduino GIGA Display Shield** controls frequency, duty, and mode

---

## Software Architecture

### PulsePowerCore.cpp / .h  →  HRTIM driver
Encapsulates all low-level STM32H7 HRTIM configuration.  
UI must only call its public API:

```cpp
bool  PulsePower_begin();
bool  PulsePower_update(float freq_Hz, float duty_pct);
bool  PulsePower_start();
bool  PulsePower_stop();
float PulsePower_getFreqHz();
float PulsePower_getDutyPct();
bool  PulsePower_isRunning();
```

Key actions inside:
- Enables HRTIM1 clock, performs DLL calibration.
- Configures Timer E (period, compare, mode).
- Sets PG7 → AF3_HRTIM1.
- Auto-selects prescaler so PERx ≤ 65535.
- Updates ARR → CMP1 in correct order.
- Starts/stops waveform counter and output.
- Releases PG7 on stop.

### MainUI.ino / main.cpp  →  Touchscreen UI
- Uses Arduino GIGA Display Shield (touch + TFT).
- Displays current FREQ, DUTY, MODE, OUTPUT status.
- Four main buttons: **SET FREQ**, **SET DUTY**, **START**, **STOP**.
- Numeric keypad pop-ups for editing values.
- Calls `PulsePower_*` functions; never accesses HAL directly.

---

## Hardware Summary
- MCU: STM32H747XI (GIGA R1)
- Output Pin: PG7 / AF3 = HRTIM1_CHE2 (Timer E Output 2)
- Driver: IXDD609 PI ±9 A
- Switches: IRFP250 MPBF / IXBK75N170 etc.
- Gate driver PSU: CUI DSM2-12-S12-S
- Measurement: Rigol DS1102E

---

## Development Environment
- IDE: VS Code + PlatformIO (or Arduino CLI)
- Board: `giga_r1`
- Framework: Arduino C++17
- Layout:
  ```
  /src
    main.cpp              ← UI
    PulsePowerCore.cpp    ← HRTIM driver
  /include
    PulsePowerCore.h
  PROJECT_CONTEXT.md       ← this file
  ```

---

## Project Rules
1. Do **not** edit `PulsePowerCore.cpp` internals unless fixing HRTIM timing.  
2. UI code may only call the public API above.  
3. No HAL or register code in UI.  
4. Keep verbose comments citing STM32 manuals (RM0399 / PM0253 / PM0214 / ES0445 / AN4841 / AN4865).  
5. PG7 must return to high-Z or idle-low when stopped.  
6. Maintain this file as the single source of project intent.
