# STM32H747 / Arduino GIGA R1 DAC Implementation Guide

This document provides a complete reference to the **Digital-to-Analog Converter (DAC)** subsystem of the **STM32H747XI** MCU (as used on the **Arduino GIGA R1**). It integrates data from the **Reference Manual (RM0399)**, **Datasheet (DS12930)**, and **Errata Sheet (ES0445)** to give a unified understanding of DAC operation, performance, and advanced usage.

---

## 1. Overview

The STM32H747 includes **one dual-channel, 12-bit DAC (DAC1)**.

| Channel | MCU Pin | Arduino Pin | Default Function | AF Mode | Range |
|----------|----------|--------------|------------------|----------|--------|
| DAC1_OUT1 | PA4 | A2 | Analog output | Analog | 0 → VREF+ |
| DAC1_OUT2 | PA5 | A3 | Analog output | Analog | 0 → VREF+ |

- **Resolution:** 12 bits (4096 discrete steps)
- **Max Update Rate:** ≈ 1 Msps
- **Reference Voltage:** VREF+ (external) or internal VREFBUF
- **Voltage Range:** 0.2 V – (VREF+ − 0.2 V) when buffer is enabled

📘 **Reference:** RM0399 §27.3–27.7, DS12930 §6.3.25

---

## 2. Functional Architecture

Each channel includes:
- Output buffer (optional)
- Sample-and-Hold (S/H) network
- Trigger logic (hardware and software)
- DMA controller interface
- Calibration and trimming circuits

### Block Diagram Summary (from RM0399 §27.3)
```
DAC1
 ├── Channel 1 → PA4 (A2)
 │    ├── Buffer
 │    ├── Sample/Hold
 │    ├── Trigger (TIM6, TIM7, EXTI, etc.)
 │    ├── DHR1, DOR1 registers
 │    └── DMA1 Stream request
 │
 └── Channel 2 → PA5 (A3)
      ├── Buffer
      ├── Sample/Hold
      ├── Trigger (same sources)
      ├── DHR2, DOR2 registers
      └── DMA2 Stream request
```

---

## 3. Key Performance Data

| Parameter | Conditions | Typical | Units | Source |
|------------|-------------|----------|--------|---------|
| Output range (buffer ON) | 0.2 V – (VREF+ − 0.2 V) | — | V | DS12930 §6.3.25 |
| INL / DNL | Buffer ON | ±4 / ±2 | LSB | DS12930 |
| Settling time | CL ≤ 50 pF, RL ≥ 5 kΩ | 2 | µs | DS12930 |
| SNR / THD | 1 kHz, 500 kHz BW | 67.8 / −78.6 | dB | DS12930 |
| Gain error | — | ±1 | % | DS12930 |

---

## 4. DAC Modes (DAC_MCR Register)

| MODE[2:0] | Mode | Buffer | Output Connection | Description |
|------------|-------|---------|------------------|--------------|
| 000 | Normal | Enabled | External pin | Fast operation |
| 001 | Normal | Enabled | External + internal | Feed to internal peripherals |
| 010 | Normal | Disabled | External pin | High-Z drive |
| 011 | Normal | Disabled | Internal only | For ADC/CMP coupling |
| 100–111 | Sample & Hold | Enabled / Disabled | As above | Low-power retention mode |

⚠️ **Erratum:** Configure `MODE` *before* enabling the channel (see ES0445 §2.11.1).

---

## 5. Sample and Hold Operation

- **Purpose:** Maintains output voltage in Stop mode or low-power states.
- **Registers:** `DAC_SHSRx`, `DAC_SHHR`, `DAC_SHRR`
- **Timing:**
  - `tSAMPLE = 7 µs + (10 × RBON × CSH)`
  - `tREFRESH = 7 µs + (RBON × CSH) × ln(2 × NLSB)`
- **Hold Capacitor:** Internal (2 pF) or external (0.1–1 µF)
- **Clock:** `dac_hold_ck` (driven from LSI)

📘 RM0399 §27.4.11

---

## 6. Triggers and DMA

### Hardware Triggers (TSELx[3:0]):
- TIM6, TIM7, TIM8, TIM15, EXTI line, software trigger, or others (see RM0399 §27.4.8)

### DMA Configuration
- Each DAC channel can request DMA transfer when data register is empty.
- `DAC_CR.DMAENx` enables DMA requests.
- DMA automatically loads DHRx registers for continuous streaming.

### DMA + Trigger Sequence
1. Timer (e.g. TIM6) generates TRGO (update event).
2. DAC receives trigger → latches next DMA sample.
3. DMA reloads next data from buffer.

This achieves smooth real-time waveform output up to 1 Msps.

---

## 7. Implementation Example: Timer + DMA Driven Sine Output

### Step 1. Initialize Peripherals
```c
__HAL_RCC_DAC12_CLK_ENABLE();
__HAL_RCC_GPIOA_CLK_ENABLE();
GPIO_InitTypeDef gpio = {GPIO_PIN_4, GPIO_MODE_ANALOG, GPIO_NOPULL};
HAL_GPIO_Init(GPIOA, &gpio);

DAC_HandleTypeDef hdac1 = { .Instance = DAC1 };
HAL_DAC_Init(&hdac1);
```

### Step 2. Configure DAC Channel
```c
DAC_ChannelConfTypeDef sConfig = {0};
sConfig.DAC_Trigger = DAC_TRIGGER_T6_TRGO;
sConfig.DAC_OutputBuffer = DAC_OUTPUTBUFFER_ENABLE;
HAL_DAC_ConfigChannel(&hdac1, &sConfig, DAC_CHANNEL_1);
```

### Step 3. Setup TIM6 for 10 kHz Update Rate
```c
TIM_HandleTypeDef htim6;
__HAL_RCC_TIM6_CLK_ENABLE();
htim6.Instance = TIM6;
htim6.Init.Prescaler = 239;  // 480 MHz / 240 = 2 MHz
htim6.Init.Period = 199;     // 2 MHz / 200 = 10 kHz sample rate
HAL_TIM_Base_Init(&htim6);

TIM_MasterConfigTypeDef m = { .MasterOutputTrigger = TIM_TRGO_UPDATE };
HAL_TIMEx_MasterConfigSynchronization(&htim6, &m);
HAL_TIM_Base_Start(&htim6);
```

### Step 4. Output Waveform with DMA
```c
HAL_DAC_Start_DMA(&hdac1, DAC_CHANNEL_1,
    (uint32_t*)waveformTable, TABLE_SIZE, DAC_ALIGN_12B_R);
```

### Step 5. Stop Mode Retention (Optional)
```c
// Enable Sample-and-Hold mode
MODEx = 0b100;
DAC->SHSR1 = SAMPLE_TIME;
DAC->SHHR  = HOLD_TIME;
DAC->SHRR  = REFRESH_TIME;
```

---

## 8. Errata and Mitigations

| ID | Limitation | Workaround |
|----|-------------|-------------|
| **2.11.1** | Invalid output if MODE bits set before enabling channel | Configure MODE before `ENx = 1` |
| **2.11.2** | DMA underrun flag not set when internal trigger coincides with DMA ack | Manually monitor DMA transfer count |

📘 ES0445 §2.11

---

## 9. Calibration and Power

### Calibration Steps
1. Enable DAC clock and channel.
2. Write calibration pattern to DHRx.
3. Read output using ADC or external DMM.
4. Adjust `DAC_CCR.OTRIMx` for zero offset.

### Power Optimization
- Disable buffer for high-Z external networks.
- Use sample-and-hold in Stop mode.
- Disable DAC clock when idle.

---

## 10. Reference Summary

| Document | Section | Content |
|-----------|----------|----------|
| **RM0399** | §27.3–27.7 | DAC registers, operation modes, timing |
| **DS12930** | §6.3.25 | DAC electrical and dynamic characteristics |
| **ES0445** | §2.11 | DAC errata and workarounds |

---

## 11. Best Practices for Advanced Applications
- Use **DMA** for waveform streaming (sine, saw, arbitrary).
- Trigger from **TIM6/TRGO** for deterministic sample timing.
- Combine **dual DAC channels** for phase-shifted or quadrature outputs.
- Use **S/H mode** for low-power retention in sleep states.
- Calibrate per channel for precision.
- Keep **VREFBUF** enabled and bypassed with low-ESR capacitors.

---

## 12. Example: Dual-Channel 90° Phase Sine Generation

```c
HAL_DAC_Start_DMA(&hdac1, DAC_CHANNEL_1,
    (uint32_t*)sineTable, N, DAC_ALIGN_12B_R);
HAL_DAC_Start_DMA(&hdac1, DAC_CHANNEL_2,
    (uint32_t*)sineTable90, N, DAC_ALIGN_12B_R);
```
Produces two synchronized sine waves in quadrature (useful for I/Q modulation or rotating magnetic field generation).

---

**End of Document — STM32H747 DAC Implementation Guide**

