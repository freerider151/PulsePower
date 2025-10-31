# Sine Waveform Cheat Sheet

This document serves as a complete reference for AI or firmware systems implementing **sine waveforms** in software or hardware (DAC, PWM, DDS, etc.). It defines key parameters, mathematical models, waveform variants, and implementation guidance.

---

## 1. Core Definition
A **sine waveform** is a smooth, continuous, periodic oscillation described by a trigonometric function. It is the fundamental waveform in signal processing, serving as the basis of all periodic waveforms through Fourier synthesis.

---

## 2. Fundamental Parameters

| Parameter | Symbol | Units | Description | Mathematical Role |
|------------|---------|--------|--------------|-------------------|
| **Amplitude** | \(A\) | V (Volts) | Peak deviation from baseline | Defines peak voltage magnitude |
| **Frequency** | \(f\) | Hz | Number of cycles per second | Defines period \(T = 1/f\) |
| **Period** | \(T\) | s | Duration of one complete oscillation | Time base of waveform |
| **Offset / Bias** | \(V_{off}\) | V | DC level shift | Shifts sine vertically |
| **Phase** | \(\phi\) | rad | Phase shift of the waveform | Shifts the sine horizontally |
| **Angular frequency** | \(\omega = 2\pi f\) | rad/s | Converts frequency to angular domain | Used in instantaneous argument of sine |
| **Polarity / Inversion** | — | — | Determines sign or direction of waveform | Multiplies amplitude by ±1 |

---

## 3. General Mathematical Representations

### 3.1. Basic Bipolar Sine (Centered at 0)
\[
v(t) = A \sin(2\pi f t + \phi) + V_{off}
\]
- **Range:** [−A, +A]
- **Offset:** Defaults to 0 unless bias added.

### 3.2. Unipolar Sine (0 → A)
\[
v(t) = \frac{A}{2} \left[1 + \sin(2\pi f t + \phi) \right] + V_{off}
\]
- **Range:** [0, A] + offset.
- **Applications:** DAC output, PWM modulation, LED control.

### 3.3. Normalized Unit Sine (−1 → +1)
\[
v(t) = \sin(2\pi f t + \phi)
\]
- **Range:** [−1, +1].
- **Used for:** Mathematical analysis, lookup tables.

### 3.4. Phase-Controlled Sine
\[
v(t) = A \sin(\omega t + \phi_0 + \phi_c(t)) + V_{off}
\]
- **\(\phi_c(t)\)**: Dynamic phase term for FM/PM modulation.
- **Used in:** Frequency modulation and phase-locked loops.

---

## 4. Derived Quantities

| Quantity | Expression | Notes |
|-----------|-------------|-------|
| **Average (DC) value** | \(V_{avg} = V_{off}\) | Mean over a full cycle = offset only |
| **RMS value** | \(V_{rms} = A/\sqrt{2}\) | Defines equivalent power value |
| **Peak-to-peak** | \(V_{pp} = 2A\) | Full excursion range |
| **Instantaneous slope** | \(dv/dt = A\omega\cos(\omega t + \phi)\) | Used for derivative-based control |
| **Spectral content** | Single frequency component \(f\) | Pure tone, no harmonics |

---

## 5. Types of Sine Waveforms

### 5.1. **Standard Sine (Bipolar)**
- **Equation:** \(v(t) = A \sin(2\pi f t + \phi)\)
- **Range:** [−A, +A]
- **Applications:** Audio, AC signals, modulation carriers.

### 5.2. **Unipolar Sine (Shifted)**
- **Equation:** \(v(t) = \frac{A}{2} [1 + \sin(2\pi f t + \phi)]\)
- **Range:** [0, A]
- **Applications:** DAC generation, PWM envelope signals.

### 5.3. **Half-Wave Rectified Sine**
\[
v(t) = A \max(0, \sin(2\pi f t + \phi)) + V_{off}
\]
- **Range:** [0, A]
- **Applications:** Power electronics, envelope detection.

### 5.4. **Full-Wave Rectified Sine**
\[
v(t) = A |\sin(2\pi f t + \phi)| + V_{off}
\]
- **Range:** [0, A]
- **Applications:** Rectified AC signals, RMS sensing.

### 5.5. **Phase-Shifted Sine Pairs (Quadrature)**
\[
\begin{cases}
v_1(t) = A \sin(\omega t + \phi) \\
v_2(t) = A \sin(\omega t + \phi + \pi/2)
\end{cases}
\]
- **90° phase separation.**
- **Applications:** IQ modulation, vector control, complex domain synthesis.

### 5.6. **Frequency-Modulated Sine (FM)**
\[
v(t) = A \sin(2\pi f_c t + k_f \int m(t)dt) + V_{off}
\]
- **Parameters:** Carrier frequency \(f_c\), modulation index \(k_f\).
- **Applications:** Communication systems, signal encoding.

---

## 6. Implementation Parameters (Digital/DAC Context)

| Parameter | Symbol | Definition |
|------------|---------|-------------|
| **Sample rate** | \(f_s\) | DAC or PWM update frequency |
| **Samples per period** | \(N = f_s / f\) | Number of samples per cycle |
| **Lookup table** | — | Precomputed sine values \(A\sin(2\pi n/N)\) |
| **Quantization step** | \(q = A / (2^{bits}-1)\) | DAC voltage increment |
| **Phase accumulator** | — | Variable for DDS synthesis: \(\phi_n = \phi_{n-1} + 2\pi f / f_s\) |
| **Buffer length** | — | Number of DAC samples per cycle |
| **Trigger source** | — | Timer or interrupt used to update DAC |

---

## 7. Relationships and Derivatives

| Operation | Resulting Waveform | Expression |
|------------|---------------------|-------------|
| **Derivative** | Cosine | \(dv/dt = A\omega\cos(\omega t + \phi)\) |
| **Integral** | Negative Cosine | \(\int v(t)dt = -\frac{A}{\omega}\cos(\omega t + \phi) + C\) |
| **Square of Sine** | DC + 2f term | \(v^2(t) = \frac{A^2}{2}(1 - \cos(4\pi f t + 2\phi))\) |
| **Rectified** | Pulsating DC | \(|\sin(\omega t)|\) |

---

## 8. Quick Summary Table

| Waveform Type | Equation | Range | Harmonics | Notes |
|----------------|-----------|--------|------------|-------|
| Standard Sine | \(A\sin(2\pi f t + \phi) + V_{off}\) | −A→+A | Fundamental only | Ideal periodic waveform |
| Unipolar Sine | \(\frac{A}{2}[1 + \sin(2\pi f t + \phi)] + V_{off}\) | 0→A | Fundamental + DC | Shifted positive |
| Half-Wave | \(A\max(0,\sin(2\pi f t + \phi))\) | 0→A | Even harmonics | Used in rectified AC |
| Full-Wave | \(A|\sin(2\pi f t + \phi)|\) | 0→A | Even harmonics | Doubles frequency |
| Quadrature Pair | See §5.5 | −A→+A | Same f | 90° phase pair |
| FM Sine | \(A\sin(2\pi f_c t + k_f \int m(t)dt)\) | −A→+A | Varies | Frequency-modulated signal |

---

## 9. References
- **RM0399** STM32H747 Reference Manual — DAC section
- **DS12930** STM32H747 Datasheet — Analog Characteristics
- **Signal Theory**: Fourier representation of sinusoidal and modulated waveforms

---

**Usage Context:** This cheat sheet guides AI models or code generation systems in producing mathematically correct and parameter-consistent sine waveforms for analog output, digital synthesis, or modulation systems.

