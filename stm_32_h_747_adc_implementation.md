# STM32H747 / Arduino GIGA R1 ADC Implementation Guide

This document provides a full reference on the **Analog-to-Digital Converter (ADC)** subsystem of the **STM32H747XI** MCU used in the **Arduino GIGA R1**. It consolidates verified data from the **Reference Manual (RM0399)**, **Datasheet (DS12930)**, and **Errata Sheet (ES0445)** to detail performance, capabilities, errata, and advanced implementation strategies.

---

## 1. Overview

The STM32H747 features **three independent ADCs (ADC1, ADC2, and ADC3)**:
- 16-bit successive approximation (SAR) converters.
- Up to **3.6 Msps** per ADC (single mode) or **7.2 Msps** in dual interleaved mode.
- Operate over **1.62–3.6 V analog domain (VDDA)**.
- Support **single-ended** and **differential** measurement modes.

### Key Integration Features
- Multiple trigger sources (TIMx, EXTI, software).
- Optional **DMA streaming**.
- **Oversampling and averaging** hardware engine.
- **Analog watchdogs** and **injected conversions** for real-time supervision.

📘 **Reference:** RM0399 §28.3–28.7, DS12930 §6.3.23–6.3.25

---

## 2. Channel and Input Topology

Each ADC supports up to **20 input channels**, classified into three speed categories based on input impedance and acquisition timing:

| Channel Type | Typical Channels | RAIN (Ω) | Typical tS | Description |
|---------------|------------------|-----------|-------------|--------------|
| **Direct** | PA0_C, PA1_C, PC2_C, PC3_C | ~47 | 0.33 µs | Lowest impedance, highest accuracy |
| **Fast** | PF3, PF5, PF7, PF9, PA6, PB1, PF13 | ~68–100 | 0.35–0.58 µs | General-purpose inputs |
| **Slow** | Remaining analog pins | >150 | ≥0.95 µs | Highest precision, slower sampling |

Channels may be configured as:
- **Single-ended:** input referenced to ground (0 V → VREF+).
- **Differential:** input pair centered around VREF/2.

---

## 3. Core Specifications (DS12930 §6.3.23–6.3.25)

| Parameter | Typical | Units | Notes |
|------------|----------|--------|-------|
| **Resolution** | 16 | bits | Configurable down to 6 bits |
| **Sampling rate (per ADC)** | 3.6 | Msps | Max single-channel |
| **Sampling rate (dual interleaved)** | 7.2 | Msps | ADC1 + ADC2 |
| **ENOB** | 12.2–13.2 | bits | @ 25 MHz ADC clock |
| **SNR / SINAD** | 77 / 75 | dB | Single-ended; up to 81 / 81 dB differential |
| **THD** | −87 | dB | Typical |
| **TUE (Total Unadjusted Error)** | ±20 | LSB | After calibration |
| **Gain Error** | ±15 | LSB | — |
| **Offset Error** | ±10 | LSB | — |
| **VDDA / VREF+ Range** | 1.62–3.6 | V | Analog domain |

---

## 4. Conversion Modes (RM0399 §28.4)

| Mode | Description |
|-------|--------------|
| **Single Conversion** | One sample per trigger event. |
| **Continuous Conversion** | Automatic repetitive sampling. |
| **Scan Mode** | Sequentially samples multiple channels. |
| **Discontinuous Scan** | Scans a subset of channels per trigger. |
| **Injected Mode** | High-priority conversion group with independent trigger. |
| **Dual ADC Mode** | Parallel, simultaneous, or interleaved operation (ADC1+ADC2). |

### Dual ADC Operating Variants
- **Regular Simultaneous:** Both ADCs sample at once.
- **Injected Simultaneous:** Priority conversions on both.
- **Interleaved:** Combined stream at double rate.
- **Alternate Triggering:** ADC1/2 alternate conversion responsibility.

---

## 5. Sampling Network and Timing

Conversion time = Sampling time + 16.5 ADC clock cycles.

| Parameter | Direct | Fast | Slow |
|------------|---------|------|------|
| **RAIN (Ω)** | 47 | 68–100 | >150 |
| **Min Sampling Time (tS)** | 0.33 µs | 0.35–0.58 µs | ≥0.95 µs |
| **Full Conversion (25 MHz clk)** | 1.5 µs | 1.7 µs | 2.5 µs |

⚙️ **Note:** At 25 MHz ADC clock → ~666 ksps per ADC typical.

---

## 6. Triggering and DMA Integration

### Trigger Sources
Hardware triggers are selectable via EXTSEL bits:
- **Timer triggers:** TIM1, TIM2, TIM3, TIM8, TIM20 TRGO events.
- **External interrupt lines:** EXTI11–15.
- **Software trigger:** Set SWSTART bit.

### DMA Operation
- `ADC_CR.DMAEN` enables DMA transfer requests.
- DMA streams transfer results from `ADCx_DR` → memory.

Example (HAL-style):
```c
HAL_ADC_Start_DMA(&hadc1, (uint32_t*)adcBuffer, BUFFER_SIZE);
```
This provides continuous non-blocking data capture.

---

## 7. Voltage References and Protection

- **VDDA** supplies ADC analog domain.
- **VREF+** from internal VREFBUF (1.2 V, 2.5 V, or external 3.3 V reference).
- **Negative injection currents** severely affect accuracy.
  - Protect analog inputs with **Schottky clamps** to GND/VDDA.
  - Never exceed ±0.3 V beyond rails.

---

## 8. Errata (ES0445 §2.10)

| ID | Limitation | Workaround |
|----|-------------|-------------|
| **2.10.1** | Premature conversion when writing ADC_JSQR with JQDIS=0,JQM=0 | Write new context only after EOC flag |
| **2.10.2** | Failure on consecutive injected queue writes | Wait for EOC before next write |
| **2.10.3** | Unexpected conversion in dual interleaved | Avoid dual injected interleaved mode |
| **2.10.5** | Injected data stored in wrong ADC_JDRx | Read after EOC only |
| **2.10.6** | Slave data shifted in dual simultaneous | Use single ADC for critical sampling |

---

## 9. Advanced Features

| Feature | Description |
|----------|-------------|
| **Oversampling (OSR)** | 2×–256× for ENOB improvement at lower speed. |
| **Hardware Averaging** | Weighted sum / 2ⁿ for noise reduction. |
| **Injected Queued Contexts (JQ)** | Up to 4 queued priority conversions. |
| **Differential Mode** | Common-mode noise cancellation. |
| **Analog Watchdog** | Hardware window comparator. |
| **Temperature Sensor & VREFINT** | Internal monitoring channels. |

---

## 10. Implementation Example — Timer-Triggered DMA Sampling

```c
__HAL_RCC_ADC12_CLK_ENABLE();
ADC_HandleTypeDef hadc1 = { .Instance = ADC1 };
HAL_ADC_Init(&hadc1);

ADC_ChannelConfTypeDef s = {
  .Channel = ADC_CHANNEL_1,
  .Rank = ADC_REGULAR_RANK_1,
  .SamplingTime = ADC_SAMPLETIME_1CYCLE_5
};
HAL_ADC_ConfigChannel(&hadc1, &s);

// Timer trigger setup
TIM_HandleTypeDef htim1;
htim1.Instance = TIM1;
htim1.Init.Prescaler = 239;    // 480 MHz / 240 = 2 MHz
htim1.Init.Period = 19;        // 2 MHz / 20 = 100 kHz
HAL_TIM_Base_Init(&htim1);

TIM_MasterConfigTypeDef m = { .MasterOutputTrigger = TIM_TRGO_UPDATE };
HAL_TIMEx_MasterConfigSynchronization(&htim1, &m);
HAL_TIM_Base_Start(&htim1);

// Start ADC in DMA mode
HAL_ADC_Start_DMA(&hadc1, (uint32_t*)adcBuffer, BUFFER_SIZE);
```
Generates deterministic 100 kHz sampling rate synchronized to TIM1 update.

---

## 11. Best Practices

- Maintain clean, low-noise **VDDA** and **VREF+** rails.
- Use **star grounding** near analog pins.
- Calibrate with `ADCAL` bit before measurement.
- Prefer **direct or fast channels** for high-speed sampling.
- Use **oversampling (64× or 128×)** for stable DC measurements.
- Avoid negative input currents; clamp transient inputs.
- For synchronized multi-channel sampling, use **TIM triggers + DMA**.

---

## 12. Reference Summary

| Document | Section | Description |
|-----------|----------|-------------|
| **RM0399** | §28.3–28.7 | Functional description, registers, and trigger logic |
| **DS12930** | §6.3.23–6.3.25 | ADC accuracy, electrical characteristics |
| **ES0445** | §2.10 | Errata and mitigations for ADC operation |

---

## 13. Application Examples

### **1. Dual ADC Interleaved High-Speed Sampling**
```c
hadc1.Instance = ADC1;
hadc2.Instance = ADC2;
ADC_MultiModeTypeDef mode = { .Mode = ADC_DUALMODE_INTERL };
HAL_ADCEx_MultiModeConfigChannel(&hadc1, &mode);
HAL_ADC_Start(&hadc1);
HAL_ADC_Start(&hadc2);
```
**Result:** Combined throughput ~7.2 Msps.

### **2. Oversampling for High Precision**
```c
ADC_OversamplingTypeDef ovs = {
  .Ratio = ADC_OVERSAMPLING_RATIO_64,
  .RightBitShift = ADC_RIGHTBITSHIFT_6,
  .TriggeredMode = ADC_TRIGGEREDMODE_SINGLE_TRIGGER
};
HAL_ADCEx_ConfigOversampling(&hadc1, &ovs);
```
**Result:** Improved ENOB ≈ +1.5 bits.

---

**End of Document — STM32H747 ADC Implementation Guide**

