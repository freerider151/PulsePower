# Triangle Waveform Cheat Sheet

This document provides a complete reference for AI or firmware systems implementing **triangle waveforms** in software or hardware (DAC, PWM, DDS, etc.). It defines all relevant parameters, symbols, equations, and waveform types.

---

## 1. Core Definition
A **triangle waveform** is a continuous, piecewise-linear periodic function characterized by equal or asymmetric rise and fall segments. It is essentially a symmetric or asymmetric combination of two linear ramps.

---

## 2. Fundamental Parameters

| Parameter | Symbol | Units | Description | Mathematical Role |
|------------|---------|--------|--------------|-------------------|
| **Amplitude** | \(A\) | V (Volts) | Peak deviation from baseline | Determines peak output voltage: \(v_{max} = A\) |
| **Frequency** | \(f\) | Hz | Number of waveform cycles per second | Defines period \(T = 1/f\) |
| **Period** | \(T\) | s | Duration of one full waveform cycle | Time base of waveform |
| **Offset / Bias** | \(V_{off}\) | V | DC level shift | Adds a constant bias to the waveform |
| **Phase** | \(\phi\) | rad | Initial phase offset | Determines starting point in the cycle |
| **Slope (Rise/Fall rate)** | \(S = A/T_r\) | V/s | Rate of voltage change during linear ramp portions | Defines linear sections of the waveform |
| **Duty ratio (Asymmetry)** | \(D\) | — | Fraction of the period spent on rising ramp | Controls symmetry of triangle wave |
| **Polarity** | — | — | Determines which ramp occurs first (rising or falling) | Defines waveform direction |

---

## 3. General Mathematical Representations

### 3.1. Symmetric Triangle Wave (Bipolar −A → +A)
\[
v(t) = \frac{4A}{T} \left| (t - \frac{T}{4}) - T \left\lfloor \frac{t}{T} + \frac{1}{4} \right\rfloor \right| - A + V_{off}
\]
- **Range:** [−A, +A]
- **Symmetric:** Equal rise and fall times.
- **Slope magnitude:** \(S = 4A/T\)

### 3.2. Unipolar Triangle Wave (0 → A)
\[
v(t) = \frac{2A}{T} \left| (t - \frac{T}{4}) - T \left\lfloor \frac{t}{T} + \frac{1}{4} \right\rfloor \right|
\]
- **Range:** [0, A]
- **Zero-based:** Often used in modulation or PWM.

### 3.3. Asymmetric Triangle Wave (Duty-Controlled)
\[
v(t) = \begin{cases}
  \frac{A}{DT}t, & 0 \le t < DT \\
  A - \frac{A}{(1-D)T}(t - DT), & DT \le t < T
  \end{cases}
\]
- **Parameter:** Duty ratio \(D\in(0,1)\)
- **Effect:** Controls rise vs fall duration.
- **Special case:** \(D = 0.5\) → perfect symmetric triangle.

---

## 4. Derived Quantities

| Quantity | Expression | Notes |
|-----------|-------------|-------|
| **Average (DC) value** | \(V_{avg} = V_{off}\) (bipolar), \(A/2 + V_{off}\) (unipolar) | Mean level |
| **RMS value** | \(V_{rms} = A/\sqrt{3}\) (bipolar), \(A/\sqrt{3}\) (unipolar scaled 0–A) | Useful for power calculations |
| **Instantaneous slope** | \(S = \pm A/T_r\) | Positive on rise, negative on fall |
| **Spectral content** | Odd harmonics only, amplitudes ∝ 1/n² | Much cleaner than sawtooth |

---

## 5. Types of Triangle Waveforms

### 5.1. **Symmetric Bipolar Triangle**
- **Equation:** \(v(t) = 2A \left| 2\frac{t}{T} - \lfloor 2\frac{t}{T} + 1/2 \rfloor \right| - A\)
- **Characteristics:** Centered at 0, equal rise/fall.
- **Applications:** Audio oscillators, test signals, PWM base.

### 5.2. **Unipolar Triangle (0–A)**
- **Equation:** \(v(t) = A \left| 2\frac{t}{T} - \lfloor 2\frac{t}{T} + 1/2 \rfloor \right|\)
- **Characteristics:** Always positive, same slope.
- **Applications:** LED fading, envelope control, DAC waveforms.

### 5.3. **Asymmetric Triangle (Variable Duty)**
- **Equation:** see §3.3.
- **Characteristics:** Rise/fall durations unequal.
- **Parameters:** \(D\) defines fraction of rising time.
- **Applications:** Modulation synthesis, shaping signals.

### 5.4. **Exponential Triangle (Analog Approximation)**
- **Equation:**
  \[
  v(t) = \begin{cases}
  A(1 - e^{-t/\tau}), & 0 \le t < DT \\
  A e^{-(t-DT)/(\tau')}, & DT \le t < T
  \end{cases}
  \]
- **Parameters:** Time constants \(\tau, \tau'\)
- **Applications:** Analog RC-integrator oscillators, emulation of natural charging/discharging.

---

## 6. Implementation Parameters (Digital/DAC Context)

| Parameter | Symbol | Definition |
|------------|---------|-------------|
| **Sample rate** | \(f_s\) | DAC update frequency (Hz) |
| **Samples per period** | \(N = f_s / f\) | Resolution of one cycle |
| **Quantization step** | \(q = A / (2^{bits}-1)\) | DAC voltage increment |
| **Voltage increment per sample (rise)** | \(\Delta V_r = A / (N D)\) | Ramp-up step size |
| **Voltage increment per sample (fall)** | \(\Delta V_f = A / (N (1-D))\) | Ramp-down step size |
| **Buffer length** | — | Number of samples per cycle (for DMA/DDS) |
| **Trigger source** | — | Timer or interrupt used to update DAC |

---

## 7. Alternate Function: Derivative (Sawtooth Relation)
The **time derivative** of a triangle wave yields a **bipolar square wave**:
\[
\frac{dv(t)}{dt} = \begin{cases} +S, & \text{rising segment} \\ -S, & \text{falling segment} \end{cases}
\]
- Used for slope-based control or modulation.

---

## 8. Quick Summary Table

| Waveform Type | Equation | Range | Symmetry | Notes |
|----------------|-----------|--------|-----------|-------|
| Bipolar Triangle | \(2A|2t/T - \lfloor 2t/T + 1/2 \rfloor| - A + V_{off}\) | −A→+A | 50% | Standard audio/logic form |
| Unipolar Triangle | \(A|2t/T - \lfloor 2t/T + 1/2 \rfloor|\) | 0→A | 50% | Positive-only |
| Asymmetric | Piecewise linear per D | 0→A | Variable | Controlled rise/fall |
| Exponential | RC-style piecewise | 0→A | Variable | Analog emulation |

---

## 9. References
- **RM0399** STM32H747 Reference Manual — DAC section
- **DS12930** STM32H747 Datasheet — Analog Characteristics
- **Signal Theory**: Fourier series of triangle, amplitudes ∝ 1/n²

---

**Usage Context:** This cheat sheet guides AI models or code generation systems in producing mathematically precise, parameter-consistent triangle waveforms, suitable for DAC generation, digital synthesis, or control modulation.

