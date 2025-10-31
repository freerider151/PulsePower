# Sawtooth Waveform Cheat Sheet

This document provides a complete reference for AI or firmware systems implementing **sawtooth waveforms** in software or hardware (DAC, PWM, DDS, etc.). It defines all relevant parameters, symbols, equations, and waveform types.

---

## 1. Core Definition
A **sawtooth waveform** is a periodic, piecewise-linear function characterized by a continuous ramp (up or down) followed by a discontinuous reset.

---

## 2. Fundamental Parameters

| Parameter | Symbol | Units | Description | Mathematical Role |
|------------|---------|--------|--------------|-------------------|
| **Amplitude** | \(A\) | V (Volts) | Peak deviation from zero or baseline | Defines peak output voltage: \(v_{max} = A\) |
| **Frequency** | \(f\) | Hz | Number of cycles per second | Defines period \(T = 1/f\) |
| **Period** | \(T\) | s | Duration of one complete cycle | Time base of waveform |
| **Offset / Bias** | \(V_{off}\) | V | Shifts waveform vertically | Adds DC component: \(v(t) = ... + V_{off}\) |
| **Phase** | \(\phi\) | rad | Initial phase offset | Adds initial timing offset: \(v(t+\phi/2\pi f)\) |
| **Slope (Rise rate)** | \(S\) | V/s | Rate of voltage change during ramp | \(S = \frac{\Delta V}{\Delta t} = \frac{A}{T_r}\) |
| **Duty ratio (Asymmetry)** | \(D\) | — | Fraction of period spent on rising portion (0–1) | Defines asymmetric ramps |
| **Polarity** | — | — | Direction of ramp (upward or downward) | Selects sign of slope |

---

## 3. General Mathematical Representations

### 3.1. Rising Sawtooth (Unipolar 0 → A)
\[
v(t) = A \left( \frac{t}{T} - \text{floor}\!\left(\frac{t}{T}\right) \right) + V_{off}
\]
- **Range:** [0, A] + offset  
- **Slope:** positive (rising ramp)

### 3.2. Falling Sawtooth (Unipolar A → 0)
\[
v(t) = A \left( 1 - \frac{t}{T} + \text{floor}\!\left(\frac{t}{T}\right) \right) + V_{off}
\]
- **Range:** [0, A] + offset  
- **Slope:** negative (falling ramp)

### 3.3. Bipolar Rising Sawtooth (−A → +A)
\[
v(t) = 2A \left( \frac{t}{T} - \text{floor}\!\left(\frac{t}{T}\right) - \frac{1}{2} \right) + V_{off}
\]
- **Range:** [−A, +A]  
- **Zero-centered** around offset.

### 3.4. Bipolar Falling Sawtooth (+A → −A)
\[
v(t) = 2A \left( \frac{1}{2} - \frac{t}{T} + \text{floor}\!\left(\frac{t}{T}\right) \right) + V_{off}
\]

---

## 4. Derived Quantities

| Quantity | Expression | Notes |
|-----------|-------------|-------|
| **Average (DC) value** | \(V_{avg} = \frac{A}{2} + V_{off}\) (unipolar) | Mean level |
| **RMS value** | \(V_{rms} = \frac{A}{\sqrt{3}}\) (unipolar) | Useful for power calculations |
| **Instantaneous slope** | \(S = \pm\frac{A}{T_r}\) | Sign depends on polarity |
| **Spectral content** | Harmonics at all integer multiples of \(f\), amplitudes ∝ 1/n | Even and odd harmonics |

---

## 5. Types of Sawtooth Waveforms

### 5.1. **Standard Sawtooth (Rising)**
- **Equation:** \(v(t) = A(t/T - \lfloor t/T \rfloor)\)
- **Characteristics:** Linear rise, instant drop.
- **Applications:** Analog ramp generators, ADC/DAC calibration, timing sweeps.

### 5.2. **Inverted Sawtooth (Falling)**
- **Equation:** \(v(t) = A(1 - t/T + \lfloor t/T \rfloor)\)
- **Characteristics:** Linear fall, instant reset.
- **Applications:** Triangle synthesis, PWM modulation base.

### 5.3. **Asymmetric Sawtooth (Variable Duty)**
- **Equation:**
  \[
  v(t) = \begin{cases}
  \frac{A}{DT}t, & 0 \le t < DT \\
  A - \frac{A}{(1-D)T}(t - DT), & DT \le t < T
  \end{cases}
  \]
- **Parameters:** Duty ratio \(D\in(0,1)\)
- **Effect:** Controls shape between sawtooth (D→1) and triangle (D=0.5)

### 5.4. **Bipolar Sawtooth**
- **Equation:** \(v(t) = 2A((t/T) - \lfloor t/T \rfloor - 1/2)\)
- **Range:** [−A, +A]
- **Applications:** Audio synthesis, zero-centered control waveforms.

### 5.5. **Exponential Sawtooth**
- **Equation:** \(v(t) = A(1 - e^{-t/\tau})\) for ramp, reset at \(t=T\)
- **Parameters:** Time constant \(\tau\)
- **Effect:** Nonlinear curvature — used in analog integrator-based systems.

---

## 6. Implementation Parameters (Digital/DAC Context)

| Parameter | Symbol | Definition |
|------------|---------|-------------|
| **Sample rate** | \(f_s\) | DAC update frequency (Hz) |
| **Samples per period** | \(N = f_s / f\) | Determines resolution of waveform |
| **Quantization step** | \(q = A / (2^{bits}-1)\) | DAC voltage increment |
| **Voltage increment per sample** | \(\Delta V = A / N\) | Defines ramp step size |
| **Buffer length** | — | Number of samples per cycle (for DMA/DDS) |
| **Trigger source** | — | Timer or interrupt used to update DAC |

---

## 7. Alternate Function: Derivative (Current Ramp)
If driving a capacitive or inductive load, the **derivative** of a sawtooth may be used:
\[
i(t) = C \frac{dv(t)}{dt} = \begin{cases} C \frac{A}{T_r}, & \text{during ramp} \\ 0, & \text{elsewhere} \end{cases}
\]
This models a constant current during ramp phases.

---

## 8. Quick Summary Table

| Waveform Type | Equation | Range | Polarity | Notes |
|----------------|-----------|--------|-----------|-------|
| Rising Saw | \(A(t/T - \lfloor t/T \rfloor) + V_{off}\) | 0→A | + | Standard form |
| Falling Saw | \(A(1 - t/T + \lfloor t/T \rfloor) + V_{off}\) | 0→A | − | Inverted ramp |
| Bipolar Rising | \(2A(t/T - \lfloor t/T \rfloor - 1/2) + V_{off}\) | −A→+A | + | Zero-centered |
| Bipolar Falling | \(2A(1/2 - t/T + \lfloor t/T \rfloor) + V_{off}\) | −A→+A | − | Inverted, zero-centered |
| Asymmetric | Piecewise linear per D | 0→A | ± | Duty-controlled |
| Exponential | \(A(1 - e^{-t/\tau})\) | 0→A | + | Curved ramp |

---

## 9. References
- **RM0399** STM32H747 Reference Manual — DAC section
- **DS12930** STM32H747 Datasheet — Analog Characteristics
- **Signal Theory**: Fourier series of sawtooth, amplitude ∝ 1/n

---

**Usage Context:** This cheat sheet is designed to guide AI models or code generation systems in producing mathematically correct and parameter-consistent sawtooth waveforms, whether for DAC output, digital synthesis, or control systems.

