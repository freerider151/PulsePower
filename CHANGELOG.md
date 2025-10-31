# Changelog

## [0.1.3] - 2025-10-26

### Function Generator UI
- Moved all FG parameter steppers (Frequency, Amplitude or Rise/Fall) up by 10px for improved alignment.
- Implemented via FG_STEP_YSHIFT from -12 to -22 (ref: src/main.cpp:333).
- Touch hitboxes are derived from the same shift; visuals and interaction remain aligned.
## [0.1.2] - 2025-10-26

### Function Generator UI
- Flipped waveform selection handedness: radio buttons now sit on the opposite side of the waveform previews (radio to the left of the preview), per request.
- Updated touch hitboxes to match the new positions; tapping either the radio or the preview selects the waveform.
- Preserved vertical centering relative to the Parameters button and clamped the stack to avoid overlap with the header and screen edge.

---

All notable changes to this project will be documented in this file.

The format is based on Keep a Changelog, and this project (for now) uses date-based entries.

## [0.1.1] - 2025-10-26

### UX/Interaction
- Padded hitboxes (+10 px all around) and added press feedback for:
  - Main START/STOP toggle
  - Main Parameters button
  - Main +/- live adjust buttons
  - Parameters Apply and Cancel buttons
- Limited FREQ/DUTY selection hitboxes to the left text lanes only to avoid accidental focus changes when tapping +/-.

### Redraw/Performance
- Split main value rendering into `draw_freq_line()` and `draw_duty_line()` and only redraw the affected line after +/- taps.
- Parameters keypad taps now use a partial redraw (`redraw_params_freq_box_only()`) so entering digits doesnâ€™t refresh the entire screen.

### Visual Fixes
- Duty scale now properly shrinks on decrement (scale inner area cleared before re-filling).
- Scale labels positioned further to the right of the bars to avoid overlap.

### Behavior
- Frequency live-step derived from current magnitude (Hz/kHz/MHz) and snapped to the step grid; display continues to show effective output.

### Layout
- Parameters input box width reduced (320 â†’ 260) to narrow the windows.

---

## [0.1.0] - 2025-10-26

### Added
- Main-screen selection and live adjust:
  - Tap to select FREQ or DUTY; selected text is green, unselected is white.
  - Single set of +/- buttons on the right adjusts the selected parameter.
  - Frequency steps by active unit (Hz/KHz/MHz). Duty steps by 1%.
  - +/- buttons fixed at y=110; touch and draw use the same geometry.
- Scale labeling and spacing:
  - Labels moved to the right of the bars, below the scale line.
  - Draw logic avoids overlapping the +/- buttons.
- Diagnostics and logging:
  - Optional STOP tap diagnostic (`STOP_TAP_DIAG`) to verify touch paths.
  - Serial breadcrumbs in UI and core for start/stop paths.

### Changed
- Consolidated START/STOP into one toggle button (left). Text reflects state.
- Parameters button relocated to the old STOP position and resized to match bottom buttons.
- Parameters screen duty controls:
  - Corrected button labels and handlers for Â±1% and Â±10% adjustments.
- Display refresh strategy:
  - Switched to targeted redraws (left text lanes and scales only) to eliminate flicker on the right-side +/- buttons.

### Fixed
- STOP reliability:
  - UI no longer overwrites core init status; ensures `PulsePower_stop()` is called when initialized.
  - Core stop unconditionally disables HRTIM outputs and counter, then sets PG7 to input (highâ€‘Z).
  - Start order changed to start counter first, then enable output.

### Notes
- Platform: Arduino GIGA R1 (M7 core) + GIGA Display Shield.
- Libraries: Arduino_GigaDisplay, Arduino_GigaDisplay_GFX, Arduino_GigaDisplayTouch.

---

Future entries will be appended above as changes are made.
## [0.1.11] - 2025-10-26

### FG screen fixes and cleanup
- Removed all swipe-related code; navigation uses taps only.
- Status painting defers to draw_fg_status() which clears only the text’s bounding box (no right-column overdraw). Prevents preview cutoff when changing waves.
- Ensured FG Parameters does not render OUTPUT text and that entering it clears the previous status from view.
- Normalized all FG steppers to use large, centered +/- with size restore to avoid text-size leaks.
- FG frequency stepping derives from the current FG value, so 1.000 kHz decrements to 999 Hz.
- Built and uploaded to board.
## [0.1.10] - 2025-10-26

### Reapplied UI updates
- Restored larger, centered +/- symbols (textSize=2 with glyph-bounds centering; '-' optical nudge) across FG and main.
- Moved FG steppers up by 10px (FG_STEP_YSHIFT -22).
- Restored FG OUTPUT status (“OUTPUT: ON|OFF”) and ensured it persists after partial redraws (left params, right stack, start-only) and on FG Parameters.
- Built and uploaded to board.
## [0.1.9] - 2025-10-26

### Interaction fixes
- Main/FG frequency step thresholds now use strict '>' so 1000 Hz decrements to 999 Hz (and 1 MHz decrements by 1000 Hz only above 1 MHz).
- Swipe gesture sensitivity increased: threshold lowered to 30 px and simpler horizontal dominance retained.
- Built and uploaded to board.
## [0.1.8] - 2025-10-26

### UI Consistency & Legibility
- FG status label changed to match PWM: now displays "OUTPUT: ON|OFF" on FG screens.
- Main-screen +/- buttons now use the same enlarged, centered symbols as FG steppers.
- Optical adjustment: lowered '-' glyph by 5px for better visual centering across all steppers.
- Built and uploaded to board.
## [0.1.7] - 2025-10-26

### Function Generator UI
- Optical centering for '-' symbol in stepper buttons (added +2px vertical nudge to counter FreeSans glyph metrics).
- Built and uploaded to board.
## [0.1.6] - 2025-10-26

### Function Generator UI
- Centered enlarged "+/-" symbols within stepper buttons using font bounding-box offsets (no baseline bias).
- Added on-screen FG output indicator: "FG OUTPUT: ON|OFF" (green/red) on FG main and FG Parameters.
- Made swipe gesture more forgiving (threshold reduced to 50px; horizontal dominance simplified) to improve reliability.
- Rebuilt and uploaded to board.
## [0.1.5] - 2025-10-26

### Function Generator UI
- Enlarged "+/-" symbols on all FG steppers (Frequency, Amplitude, Rise/Fall) for better readability.
- Partial redraws now use the same large symbols to remain consistent.
- Implemented by increasing draw_big_symbol() text size to 2 and switching partial redraws to draw_big_symbol (refs: src/main.cpp:75–85, 499–518).
## [0.1.4] - 2025-10-26

### Function Generator
- Moved DAC routing (DAC1 / DAC2 / Both) off the main FG screen into a new FG Parameters screen.
- Main FG screen now shows only waveform selection and parameter steppers; routing removed.
- Added partial redraws on FG interactions (right stack, left params, start button) to eliminate full-screen refresh.
- Parameters button on FG opens the new FG Parameters screen; Back returns to FG main.
- Added simple swipe navigation: swipe right on FG to open FG Parameters; swipe left on FG Parameters to return.

---









## [0.1.14] - 2025-10-27

### Function Generator
- Fixed boundary glitch in Frequency steppers that could jump to 0 Hz after a specific tap sequence near 1 kHz.
- Added direction-aware down-step softening near 1 kHz and 1 MHz so decrementing from 1001 Hz goes to 1000 Hz (not 1 Hz), and similarly near 1 MHz.
- Built and uploaded to board (DFU, COM4).
