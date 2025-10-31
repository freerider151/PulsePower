# UI Overview

High‑level description of the app’s screens, widgets, layout, colors, and interactions.

Applies to: Arduino GIGA R1 + GIGA Display Shield, landscape (rotation=1), 800×480.

## Colors and Fonts
- Colors (constants in code):
  - C_BG: black background
  - C_TXT: light blue text/outline
  - C_BTN: dark gray button fill
  - C_BTN_TXT: white button text
  - C_OK: green (status OK, selected field)
  - C_WARN: red/orange (status warn)
  - C_WHITE: white (unselected field text)
- Fonts:
  - Header: FreeSans 12pt
  - Values: FreeSans 18pt
  - Buttons: FreeSans 12pt

## Global Layout
- Header bar
  - Text: "PulsePower UI" at approx (20, 42)
- Bottom buttons (common sizing)
  - Size: BTN_W × BTN_H (200 × 80 by default)
  - Margins: 20 px from screen edges
- Screen state
  - Main, Parameters, Menu (Function Generator stub)

---

## Main Screen

### Value area
- Frequency line (selectable)
  - Position: text starts at ~ (20, 130)
  - Color: green when selected, white when not
  - Format: human‑friendly Hz/kHz/MHz with up to 3 decimals (trimmed zeros)
- Duty line (selectable)
  - Position: ~ (20, 190)
  - Color: green when selected, white when not
  - Format: integer percent
- Selection: tap the respective line (rects around y=[100..150] and y=[160..210]) to switch focus

### Scales
- Frequency scale
  - Position: x=20, y=210, width=SCR_W−280, height=10
  - Range: 0..next power‑of‑10 above current freq
  - Fill color: green; Border: C_TXT
  - Ticks: 0/25/50/75/100% with labels (smaller built‑in font)
  - Label: "Freq" placed to the right of the bar, below it (x+w+20, y+h+6)
- Duty scale
  - Position: x=20, y=260, width=SCR_W−280, height=10
  - Range: 0..100%
  - Fill color: green; Border: C_TXT
  - Ticks: 0/25/50/75/100% with labels
  - Label: "Duty" placed to the right of the bar, below it

### Live adjust buttons (single set)
- Purpose: increment/decrement the currently selected parameter
- Geometry
  - Two buttons: "−" and "+"
  - Size: BTN_W × BTN_H (matches bottom buttons)
  - Position: right side, fixed y=110; aligned with 20 px right margin
  - Hitbox: padded by +10 px on all sides (tap target larger than visuals)
  - Press feedback: brief darken/repaint on tap
  - Only one set is drawn; action depends on selection
- Behavior
  - If Frequency is selected: step by unit (Hz=1, kHz=1000, MHz=1,000,000)
  - If Duty is selected: step by 1% (clamped to [1..99])
  - Changes are applied live via `PulsePower_update()` when the core is initialized
  - Redraw: only the affected line (FREQ or DUTY) and its scale update to keep UI stable

### Status and navigation
- Output status
  - Position: approx (20, 340); Text: "OUTPUT: ON|OFF"; Color: green (ON) or warn (OFF)
- Start/Stop toggle (left)
  - Position: bottom‑left (20 px margins)
  - Label: START when idle, STOP when running
  - Hitbox: padded by +10 px on all sides; press feedback on tap
  - Behavior: START → `PulsePower_update()` then `PulsePower_start()`; STOP → `PulsePower_stop()`
- Menu button (center bottom)
  - Position: horizontally centered, same size as bottom buttons
  - Label: "Menu"
- Parameters button (bottom‑right)
  - Position: old STOP location, same size as START
  - Label: "Parameters"; Opens Parameters screen
  - Hitbox: padded by +10 px on all sides; press feedback on tap

---

## Parameters Screen

### Input boxes
- Frequency input
  - Position: (IB_FREQ_X, IB_FREQ_Y) ≈ (20, 100)
  - Size: 260 × 56 (narrowed by ~60 px); Label shows unit (Hz/kHz/MHz)
  - Selected box outlined in green
- Duty input
  - Position: (20, IB_FREQ_Y + IB_H + 40)
  - Size: 260 × 56; Label: "Duty (%)"

### Contextual controls (right side)
- When Frequency is selected
  - Numeric keypad (3×4)
    - Position: right side, KP_Y=20 (20 px from top)
    - Keys: 1..9, dot, 0, BKSP
    - Redraw: keypad taps only redraw the Frequency input box region (no full-screen refresh)
  - Unit buttons: Hz / kHz / MHz under the duty box
- When Duty is selected
  - Keypad is replaced by four large adjust buttons covering the keypad area:
    - Top‑left: −1%
    - Top‑right: +1%
    - Bottom‑left: −10%
    - Bottom‑right: +10%

### Apply / Cancel
- Apply button (bottom‑left): 220 × 60
  - Parses inputs, applies units, clamps
  - Updates current values and calls `PulsePower_update()` if core initialized
  - Returns to Main
- Cancel button (bottom‑right): 220 × 60
  - Discards edits, returns to Main
 - Both buttons have padded hitboxes (+10 px) and brief press feedback

---

## Menu Screen
- PWM Output: returns to Main (current UI)
- Function Generator: placeholder screen (future: sine/triangle/sawtooth on DACs)

---

## Function Generator Screen
- Layout
  - Left column: parameters for the selected waveform.
    - Frequency (pretty-formatted Hz/kHz/MHz) with +/- steppers.
    - Amplitude for Sine/Triangle, or Rise/Fall for Sawtooth.
  - Steppers (inc/dec)
    - Consistent size for all rows and all waveforms.
    - Positioned to the right of each parameter row; vertically centered relative to the parameter text/value and nudged slightly upward for alignment.
    - Symbols use the larger value font for legibility and are measured/centered within each button.
  - Right column: waveform selection.
    - Three stacked previews (Sine, Triangle, Sawtooth).
    - Radio buttons are on the left side of each preview (flipped per latest request).
    - Combined width (radio + spacing + preview) matches the Parameters button width; stack is vertically centered above the Parameters button and clamped to avoid overlap.
- Bottom buttons (same as Main)
  - START/STOP (left), Menu (center), Parameters (right).
- Redraw behavior
  - No constant refresh; screen redraws only on interaction to prevent flicker.

### FG Parameters Screen
- Purpose: move non-primary controls (routing) off the main FG screen.
- Elements
  - Routing buttons: DAC1, DAC2, Both (larger buttons in a left column).
  - Bottom: START/STOP (left), Menu (center), Back (right) to return to FG main.
- Navigation
  - Swipe right on the FG main screen to open FG Parameters.
  - Swipe left on FG Parameters to return to the FG main screen.

---

## Touch and Interaction
- Touch calibration
  - Rotation=1 mapping; linear calibration using fixed constants from prior cal
- Debouncing
  - Rising‑edge detection with 180 ms refractory to prevent double taps
- Auto refresh
  - Main screen triggers a lightweight refresh every ~500 ms (values/scales only), avoiding redraw of +/- buttons to prevent flicker
  - FREQ/DUTY selection hitboxes limited to left text lanes, so +/- taps don’t change focus

---

## Core Control Hooks
- `PulsePower_begin()`: initialize HRTIM and GPIO (no output)
- `PulsePower_update(freq_Hz, duty_pct)`: program timing (no auto start)
- Frequency +/- step derives from current magnitude and snaps to grid; display shows effective output
- `PulsePower_start()`: start counter then enable output; ensures AF on pin
- `PulsePower_stop()`: stop output and counter; returns pin to input (high‑Z)

---

## Notes
- Layout values are computed at runtime from `SCR_W`/`SCR_H`; positions above reflect actual defaults at 800×480.
- Color and size constants are centralized; bottom buttons and live +/- share the same size for visual consistency.
