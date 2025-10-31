# UI Overview

High-level description of the app’s screens, widgets, layout, colors, and interactions for Arduino GIGA R1 + GIGA Display Shield (rotation=1, 800×480).

## UI Objects and Purposes (with references)
- Header bar — Shows title/version at top of every screen (ref: `src/main.cpp:112`).
- Output status — “OUTPUT: ON|OFF” indicator on Main (ref: `src/main.cpp:250`).
- Start/Stop button — Single toggle on Main/FG (refs: `src/main.cpp:259`, `src/main.cpp:555`).
- Menu button — Center-bottom navigation to Menu (refs: `src/main.cpp:288`, `src/main.cpp:304`, `src/main.cpp:371`).
- Parameters button — Opens Params (Main), Back (FG Params), or FG Params (FG) (refs: `src/main.cpp:288`, `src/main.cpp:371`, `src/main.cpp:562`).
- Frequency line — Main frequency value with selection coloring (ref: `src/main.cpp:210`).
- Duty line — Main duty value with selection coloring (ref: `src/main.cpp:227`).
- Scales — Reusable scale renderer (ref: `src/main.cpp:141`).
- Live adjust buttons — Single “− / +” pair for current selection (ref: `src/main.cpp:267`).
- Frequency step logic — Step magnitude based on value (ref: `src/main.cpp:280`).
- Function Generator screen — Layout and controls (ref: `src/main.cpp:371`).
- FG partial redraws — Left params / right stack / start-only (refs: `src/main.cpp:486`, `src/main.cpp:524`, `src/main.cpp:555`).
- FG Parameters screen — Routing and bottom controls (ref: `src/main.cpp:562`).
- Parameters screen — Input boxes, keypad/units, duty adjusters, apply/cancel (ref: `src/main.cpp:623`).
- Input box painter — Labeled box with focus state (ref: `src/main.cpp:604`).
- Keypad key painter — Button with centered label (ref: `src/main.cpp:618`).
- Pretty Hz formatter — Hz/kHz/MHz with trimmed decimals (ref: `src/main.cpp:181`).
- Waveform preview and radio — FG right column visuals (refs: `src/main.cpp:343`, `src/main.cpp:338`).
- Touch rotation/calibration — Raw→rotated and calibrated mapping (refs: `src/main.cpp:91`, `src/main.cpp:98`).
- Touch/gesture loop — Tap handling, debouncing, swipe navigation (ref: `src/main.cpp:771`).

## Colors and Fonts
- Colors (decl: `src/main.cpp:28`, init: `src/main.cpp:720`–`src/main.cpp:728`):
  - `C_BG` — black background
  - `C_TXT` — light blue text/outline
  - `C_BTN` — dark gray button fill
  - `C_BTN_TXT` — white button text
  - `C_OK` — green (status OK, selected field)
  - `C_WARN` — red/orange (status warn)
  - `C_WHITE` — white (unselected field text)
- Fonts (decl: `src/main.cpp:58`–`src/main.cpp:60`):
  - Header: FreeSans 12pt
  - Values: FreeSans 18pt
  - Buttons: FreeSans 12pt

## Global Layout
- Header bar — Text at approx `(20, 42)` (ref: `src/main.cpp:112`).
- Bottom buttons — Size `BTN_W × BTN_H` default `200 × 80` (decl: `src/main.cpp:32`).
  - Margins: 20 px from screen edges (setup: `src/main.cpp:706`–`src/main.cpp:716`).
- Screen state — Main, Parameters, Menu, Function Generator, FG Parameters (decl: `src/main.cpp:50`).

## Main Screen

### Value area
- Frequency line (selectable) — Draw/format (refs: `src/main.cpp:210`, `src/main.cpp:181`).
- Duty line (selectable) — Draw (ref: `src/main.cpp:227`).
- Selection hitboxes — Main focus switching (refs: `src/main.cpp:860`–`src/main.cpp:861`).

### Scales
- Scale renderer — Shared implementation (ref: `src/main.cpp:141`).
- Frequency scale — Usage (ref: `src/main.cpp:222`).
- Duty scale — Usage (ref: `src/main.cpp:239`).

### Live adjust buttons (single set)
- Renderer — Draws single pair “− / +” (ref: `src/main.cpp:267`).
- Behavior — Step logic and UI updates (refs: `src/main.cpp:868`–`src/main.cpp:906`, `src/main.cpp:280`).

### Status and navigation
- Output status — Draw (ref: `src/main.cpp:250`).
- Start/Stop toggle — Draw + toggle handling (refs: `src/main.cpp:259`, `src/main.cpp:819`–`src/main.cpp:907`).
- Menu button — Draw + press feedback (refs: `src/main.cpp:288`, `src/main.cpp:810`–`src/main.cpp:817`).
- Parameters button — Draw + navigation (refs: `src/main.cpp:288`, `src/main.cpp:791`–`src/main.cpp:799`).

## Parameters Screen

### Input boxes
- Frequency input — Painter (ref: `src/main.cpp:604`); usage (refs: `src/main.cpp:633`–`src/main.cpp:636`).
- Duty input — Painter usage (ref: `src/main.cpp:635`).

### Contextual controls (right side)
- Numeric keypad (when Frequency selected) — Grid draw (refs: `src/main.cpp:637`–`src/main.cpp:647`); key painter (ref: `src/main.cpp:618`).
- Unit buttons — Draw and selection handling (refs: `src/main.cpp:649`–`src/main.cpp:655`, `src/main.cpp:1010`–`src/main.cpp:1012`).
- Duty adjust buttons (when Duty selected) — Draw (refs: `src/main.cpp:656`–`src/main.cpp:671`).

### Apply / Cancel
- Apply/Cancel — Draw (refs: `src/main.cpp:674`–`src/main.cpp:684`); apply parsing/clamping (refs: `src/main.cpp:1026`–`src/main.cpp:1042`); cancel (refs: `src/main.cpp:1043`–`src/main.cpp:1049`).

## Menu Screen
- Painter — Two buttons for PWM Output / Function Generator (ref: `src/main.cpp:304`).
- Navigation — Touch handling to switch screens (refs: `src/main.cpp:906`–`src/main.cpp:924`).

## Function Generator Screen
- FG status uses bounded redraw (no full-width band); avoids cutting previews (ref: src/main.cpp:356�378).
- Swipe removed; FG navigation relies on taps only (Parameters/Back) (loop changes around src/main.cpp:771�906, 1055�1106).
- FG Parameters hides OUTPUT text; full-screen clear on entry (ref: src/main.cpp:589�617).
- Steppers use large, centered +/- with text-size restore to prevent bleed (ref: src/main.cpp:75�92, 392�421, 512�522).

- Larger +/- symbols (textSize=2) with bounding-box centering and '-' optical nudge (refs: src/main.cpp:75�88).
- FG steppers positioned higher by 10px (FG_STEP_YSHIFT=-22) (ref: src/main.cpp:337).
- FG screens show 'OUTPUT: ON|OFF'; status is re-rendered on partial redraws (refs: src/main.cpp:372�379, 529�535, 560�564, 570�576, 566�574).

- Frequency step logic: 1 kHz case decrements by 1 Hz (thresholds now base>1kHz/1MHz).
- Swipe: threshold reduced to 30 px for more reliable left/right navigation.

- FG screens now show 'OUTPUT: ON|OFF' (consistency with PWM) (refs: src/main.cpp:384, 580).
- Main-screen +/- buttons switched to large, centered symbols using draw_big_symbol (refs: src/main.cpp:271�282, 876�901).
- Optical centering: '-' lowered by 5px for legibility (ref: src/main.cpp:79�85).

- FG steppers: centered enlarged +/- using bounding box offsets (ref: src/main.cpp:66�85).
- FG status: added 'FG OUTPUT: ON|OFF' indicator on FG and FG Parameters (refs: src/main.cpp:376�381, 569�574).
- Swipe tuning: threshold 80px ? 50px, relaxed dominance (ref: src/main.cpp:1061�1063).

- FG steppers: increased +/- symbol size (draw_big_symbol uses FONT_VAL with textSize=2) for Frequency, Amplitude, Rise/Fall; partial redraws updated to match (refs: src/main.cpp:75�85, 499�518).

- Left column — Params and steppers (refs: `src/main.cpp:371`–`src/main.cpp:420`).
- Right column — Previews + radios (refs: `src/main.cpp:421`–`src/main.cpp:466`).
- Bottom buttons — START/STOP, Menu, Parameters (refs: `src/main.cpp:468`–`src/main.cpp:484`).
- Redraw behavior — Partial redraw helpers (refs: `src/main.cpp:486`, `src/main.cpp:524`, `src/main.cpp:555`).

- Steppers vertical alignment � Moved up by 10px via FG_STEP_YSHIFT (ref: src/main.cpp:333).

### FG Parameters Screen
- Painter — Routing + bottom controls (ref: `src/main.cpp:562`).
- Navigation — Swipe and button (refs: `src/main.cpp:1063`–`src/main.cpp:1096`).

## Touch and Interaction
- Touch calibration — Rotation and calibration mapping (refs: `src/main.cpp:91`, `src/main.cpp:98`).
- Debouncing — Refractory timing (refs: `src/main.cpp:1100`–`src/main.cpp:1106`).
- Auto refresh — Periodic main redraw (ref: `src/main.cpp:1104`).
- Selection hitboxes — Keep +/- taps from changing focus (refs: `src/main.cpp:858`–`src/main.cpp:869`).

## Core Control Hooks
- `PulsePower_begin()` — Called from setup (ref: `src/main.cpp:699`).
- `PulsePower_update(freq_Hz, duty_pct)` — Applied on changes and before start (refs: `src/main.cpp:872`, `src/main.cpp:895`, `src/main.cpp:1039`).
- `PulsePower_start()` — Start output (refs: `src/main.cpp:833`–`src/main.cpp:845`).
- `PulsePower_stop()` — Stop output (refs: `src/main.cpp:848`–`src/main.cpp:858`).

## Notes
- Layout values are computed at runtime from `SCR_W`/`SCR_H`; positions above reflect defaults at 800×480 (refs: `src/main.cpp:706`–`src/main.cpp:742`).
- Shared geometry constants for consistency (refs: `src/main.cpp:31`–`src/main.cpp:39`, `src/main.cpp:590`–`src/main.cpp:599`, `src/main.cpp:330`–`src/main.cpp:337`).









- FG Frequency steppers: boundary-safe snapping near 1 kHz / 1 MHz to prevent 0 Hz jumps; dec from 1001 Hz -> 1000 Hz (refs: src/main.cpp:1089�1104).
