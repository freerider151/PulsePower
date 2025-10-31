// UI-only sketch with applied touch calibration
#include <Arduino.h>
#include <Arduino_GigaDisplay_GFX.h>
#include <Arduino_GigaDisplayTouch.h>
#include <Arduino_GigaDisplay.h>
#include "public/PulsePowerCore.h"
#include <Arduino.h>
extern "C" {
#include "stm32h7xx_hal.h"
}
#include <Wire.h>
// Smoother fonts via Adafruit GFX FreeFonts
#include <Fonts/FreeSans12pt7b.h>
#include <Fonts/FreeSans18pt7b.h>


static GigaDisplay_GFX g_gfx;
static Arduino_GigaDisplayTouch g_touch;
static GigaDisplayBacklight g_bl;

// Set to 1 to make STOP do only a Serial diagnostic print (no hardware stop)
#define STOP_TAP_DIAG 0

static const uint8_t ROTATION = 1; // from your calibration

// Calibration constants from your measurement
static const int32_t CAL_X_MIN = 33;
static const int32_t CAL_X_MAX = 770;
static const int32_t CAL_Y_MIN = 351;
static const int32_t CAL_Y_MAX = 777;

// Colors
static uint16_t C_BG, C_BTN, C_BTN_TXT, C_TXT, C_OK, C_WARN, C_WHITE;
// Diagnostic base color (white backdrop vs normal black)
static uint16_t C_BASE;
static bool g_diag_backdrop_white = true; // set true to draw white screen with black areas

// Screen + layout
static int SCR_W, SCR_H;
static int BTN_W = 200, BTN_H = 80;
static int BTN_START_X, BTN_START_Y;
static int BTN_STOP_X,  BTN_STOP_Y;
// Center Menu button (between START and STOP)
static int BTN_MENU_W = 220, BTN_MENU_H = 80;
static int BTN_MENU_X, BTN_MENU_Y;
// Parameters button above STOP
static int BTN_PARAM_W = 220, BTN_PARAM_H = 60;
static int BTN_PARAM_X, BTN_PARAM_Y;

static bool g_running = false;
static bool g_core_ok = false;
static float g_freq = 200000.0f;
static float g_duty = 50.0f;
static const float FREQ_MIN_HZ = 10000.0f;   // 10 kHz
static const float FREQ_MAX_HZ = 5000000.0f; // 5 MHz (adjust as needed)

// Screen state
static enum { SCREEN_MAIN = 0, SCREEN_PARAMS = 1, SCREEN_MENU = 2, SCREEN_FUNCGEN = 3, SCREEN_FG_PARAMS = 4 } g_screen = SCREEN_MAIN;
static enum { FIELD_FREQ = 0, FIELD_DUTY = 1 } g_field = FIELD_FREQ;
static enum { MAIN_SEL_FREQ = 0, MAIN_SEL_DUTY = 1 } g_main_sel = MAIN_SEL_FREQ; // selection on main screen
static String g_freq_khz_str; // editable (current unit)
static String g_duty_str;     // editable (%)
static enum { UNIT_HZ=0, UNIT_KHZ=1, UNIT_MHZ=2 } g_freq_unit = UNIT_KHZ;

// Font choices
static const GFXfont* FONT_HDR = &FreeSans12pt7b;
static const GFXfont* FONT_VAL = &FreeSans18pt7b;
static const GFXfont* FONT_BTN = &FreeSans12pt7b;

static void draw_centered_in_rect(int rx, int ry, int rw, int rh, const char* txt, uint16_t color) {
  int16_t bx, by; uint16_t bw, bh;
  g_gfx.setFont(FONT_BTN);
  g_gfx.setTextSize(1);
  g_gfx.getTextBounds((char*)txt, 0, 0, &bx, &by, &bw, &bh);
  int cx = rx + (rw - (int)bw)/2;
  int cy = ry + (rh + (int)bh)/2 - 2; // baseline adjust
  g_gfx.setTextColor(color);
  g_gfx.setCursor(cx, cy);
  g_gfx.print(txt);
}

// (draw_fg_status declared later after FG globals)

// Bigger symbol centering (for +/-), uses value font for better readability
static void draw_big_symbol(int rx, int ry, int rw, int rh, const char* sym, uint16_t color) {
  int16_t bx, by; uint16_t bw, bh;
  g_gfx.setFont(FONT_VAL);
  g_gfx.setTextSize(2); // larger +/- symbols for FG steppers and main
  g_gfx.getTextBounds((char*)sym, 0, 0, &bx, &by, &bw, &bh);
  // Center using bounding box offsets (bx/by) to account for font baseline
  int cx = rx + (rw - (int)bw)/2 - (int)bx;
  int cy = ry + (rh - (int)bh)/2 - (int)by;
  // Optical adjustment for '-' in this font
  int nudgeY = (sym && sym[0] == '-' && sym[1] == '\0') ? 5 : 0;
  g_gfx.setTextColor(color);
  g_gfx.setCursor(cx, cy + nudgeY);
  g_gfx.print(sym);
  // Restore default text size to avoid leaking state
  g_gfx.setTextSize(1);
}

static inline bool in_rect(int x, int y, int rx, int ry, int rw, int rh) {
  return x >= rx && x < (rx+rw) && y >= ry && y < (ry+rh);
}

static void rotated_raw(uint16_t rx, uint16_t ry, uint16_t& rr_x, uint16_t& rr_y) {
  const uint16_t RAW_W = 800, RAW_H = 480;
  if (ROTATION == 1) { rr_x = ry; rr_y = RAW_W - 1 - rx; }
  else if (ROTATION == 3) { rr_x = RAW_H - 1 - ry; rr_y = rx; }
  else { rr_x = rx; rr_y = ry; }
}

static void map_calibrated(uint16_t rr_x, uint16_t rr_y, int& mx, int& my) {
  int32_t dx = (int32_t)rr_x - CAL_X_MIN;
  int32_t dy = (int32_t)rr_y - CAL_Y_MIN;
  int32_t rx = CAL_X_MAX - CAL_X_MIN;
  int32_t ry = CAL_Y_MAX - CAL_Y_MIN;
  if (rx <= 0) rx = 1; if (ry <= 0) ry = 1;
  mx = (int)((int64_t)dx * (SCR_W - 1) / rx);
  my = (int)((int64_t)dy * (SCR_H - 1) / ry);
  if (mx < 0) mx = 0; if (mx >= SCR_W) mx = SCR_W - 1;
  if (my < 0) my = 0; if (my >= SCR_H) my = SCR_H - 1;
}

static const char* UI_VERSION = "v0.1.7";

static void draw_header() {
  // Bounded header background sized to text only
  g_gfx.setFont(FONT_HDR);
  g_gfx.setTextSize(1);
  String h = String("PulsePower UI ") + UI_VERSION;
  int16_t bx, by; uint16_t bw, bh;
  g_gfx.getTextBounds((char*)h.c_str(), 0, 0, &bx, &by, &bw, &bh);
  int x = 20, y = 42; int pad = 4;
  int clear_x = x + bx - pad;
  int clear_y = y + by - pad;
  int clear_w = bw + 2*pad;
  int clear_h = bh + 2*pad;
  if (clear_x < 0) clear_x = 0; if (clear_y < 0) clear_y = 0;
  if (clear_x + clear_w > SCR_W) clear_w = SCR_W - clear_x;
  if (clear_y + clear_h > SCR_H) clear_h = SCR_H - clear_y;
  g_gfx.fillRect(clear_x, clear_y, clear_w, clear_h, C_BG);
  g_gfx.setTextColor(C_TXT);
  g_gfx.setCursor(x, y);
  g_gfx.print(h);
}

// forward decl
static void print_hz_pretty(float hz);
static void draw_freq_line();
static void draw_duty_line();
static void draw_main_adjust_buttons();
static float freq_step_for_unit();
static void draw_menu();
static void draw_funcgen();
// FG partial redraw helpers
static void draw_funcgen_right_stack_only();
static void draw_funcgen_left_params_only();
static void draw_funcgen_start_only();
// FG dedicated Parameters screen (routing moved here)
static void draw_fg_params_screen();

// Press tracking for tap hit-testing (swipe removed)
static int g_press_x = 0, g_press_y = 0;

static void draw_scale(const char* label, float v, float vmin, float vmax, int x, int y, int w, int h, uint16_t color) {
  if (vmax <= vmin) return;
  float r = (v - vmin) / (vmax - vmin);
  if (r < 0) r = 0; if (r > 1) r = 1;
  // bar
  g_gfx.drawRect(x, y, w, h, C_TXT);
  // clear inner area to background first, so decreasing values erase prior fill
  g_gfx.fillRect(x+1, y+1, w-2, h-2, C_BG);
  int fill = (int)(r * (w-2));
  if (fill > 0) g_gfx.fillRect(x+1, y+1, fill, h-2, color);

  // ticks at 0,25,50,75,100% (use smaller built-in font)
  g_gfx.setFont(NULL);
  g_gfx.setTextSize(1);
  g_gfx.setTextColor(C_TXT);
  int tickH = 6;
  for (int i=0;i<=4;i++) {
    float frac = i/4.0f;
    int tx = x + (int)roundf(frac * (w-1));
    g_gfx.drawFastVLine(tx, y + h, tickH, C_TXT);
    // label
    float tv = vmin + frac * (vmax - vmin);
    int lx = tx - 10; int ly = y + h + tickH + 12;
    if (lx < x) lx = x; if (lx > x+w-30) lx = x+w-30;
    g_gfx.setCursor(lx, ly);
    if (strcmp(label, "Duty") == 0) {
      g_gfx.print((int)roundf(tv)); g_gfx.print(" %");
    } else {
      // assume frequency
      print_hz_pretty(tv);
    }
  }

  // label to the right of the scale (moved down for spacing)
  g_gfx.setFont(FONT_HDR);
  g_gfx.setTextSize(1);
  g_gfx.setCursor(x + w + 20, y + h + 6);
  g_gfx.print(label);
}

static void print_hz_pretty(float hz) {
  auto print_trim = [&](float v){
    String s = String(v, 3);
    while (s.endsWith("0")) s.remove(s.length()-1);
    if (s.endsWith(".")) s.remove(s.length()-1);
    g_gfx.print(s);
  };
  if (hz >= 1000000.0f) {
    float v = hz / 1000000.0f;
    print_trim(v);
    g_gfx.print(" MHz");
  } else if (hz >= 1000.0f) {
    float v = hz / 1000.0f;
    print_trim(v);
    g_gfx.print(" kHz");
  } else {
    print_trim(hz);
    g_gfx.print(" Hz");
  }
}

static float scale_max_for_hz(float hz) {
  if (hz <= 0.0f) return 1000.0f;
  // next power of 10 above or equal to value
  float e = floorf(log10f(hz));
  float maxv = powf(10.0f, e + 1.0f);
  return maxv;
}

static void draw_freq_line() {
  // Draw FREQ text; clear a fixed-size box large enough for the widest value
  g_gfx.setFont(FONT_VAL); g_gfx.setTextSize(1);
  int x = 20, y = 130; // baseline
  float fnow = g_core_ok ? PulsePower_getFreqHz() : g_freq;
  // Build pretty frequency string (trimmed decimals) like print_hz_pretty
  String s;
  if (fnow >= 1000000.0f) {
    s = String(fnow/1000000.0f, 3);
  } else if (fnow >= 1000.0f) {
    s = String(fnow/1000.0f, 3);
  } else {
    s = String(fnow, 3);
  }
  while (s.endsWith("0")) s.remove(s.length()-1);
  if (s.endsWith(".")) s.remove(s.length()-1);
  if (fnow >= 1000000.0f) s += " MHz"; else if (fnow >= 1000.0f) s += " kHz"; else s += " Hz";
  String full = String("FREQ: ") + s;
  // Measure a worst-case template to ensure clearing is wide enough
  // Templates cover long decimal kHz, plain kHz, and MHz variants
  const char* tmpl1 = "FREQ: 999.999 kHz";
  const char* tmpl2 = "FREQ: 5000 kHz";
  const char* tmpl3 = "FREQ: 9.999 MHz";
  int16_t bx, by; uint16_t bw, bh; uint16_t mw=0, mh=0; int16_t mbx=0, mby=0;
  g_gfx.getTextBounds((char*)tmpl1, 0, 0, &bx, &by, &bw, &bh); if (bw>mw) { mw=bw; mh=bh; mbx=bx; mby=by; }
  g_gfx.getTextBounds((char*)tmpl2, 0, 0, &bx, &by, &bw, &bh); if (bw>mw) { mw=bw; mh=bh; mbx=bx; mby=by; }
  g_gfx.getTextBounds((char*)tmpl3, 0, 0, &bx, &by, &bw, &bh); if (bw>mw) { mw=bw; mh=bh; mbx=bx; mby=by; }
  int pad = 3;
  int clear_x = x + mbx - pad;
  int clear_y = y + mby - pad;
  int clear_w = (int)mw + 2*pad;
  int clear_h = (int)mh + 2*pad;
  if (clear_x < 0) clear_x = 0; if (clear_y < 0) clear_y = 0;
  if (clear_x + clear_w > SCR_W) clear_w = SCR_W - clear_x;
  if (clear_y + clear_h > SCR_H) clear_h = SCR_H - clear_y;
  g_gfx.fillRect(clear_x, clear_y, clear_w, clear_h, C_BG);
  g_gfx.setTextColor((g_main_sel==MAIN_SEL_FREQ) ? C_OK : C_WHITE);
  g_gfx.setCursor(x, y);
  g_gfx.print(full);
  // Update FREQ scale only
  float fmax = scale_max_for_hz(fnow);
  draw_scale("Freq", fnow, 0.0f, fmax, 20, 210, SCR_W - 280, 10, C_OK);
}

static void draw_duty_line() {
  // Draw DUTY with bounded background clear only around text
  g_gfx.setFont(FONT_VAL); g_gfx.setTextSize(1);
  int x = 20, y = 190; // baseline
  int duty_val = (int)(g_core_ok ? PulsePower_getDutyPct() : g_duty);
  // Fixed-size clear based on template "DUTY: 50 %" (per request)
  const char* tmpl = "DUTY: 50 %";
  int16_t bx, by; uint16_t bw, bh; int pad = 4;
  g_gfx.getTextBounds((char*)tmpl, 0, 0, &bx, &by, &bw, &bh);
  int clear_x = x + bx - pad;
  int clear_y = y + by - pad; // by is relative to the baseline at (x,y)
  int clear_w = (int)bw + 2*pad;
  int clear_h = (int)bh + 2*pad;
  if (clear_x < 0) clear_x = 0; if (clear_y < 0) clear_y = 0;
  if (clear_x + clear_w > SCR_W) clear_w = SCR_W - clear_x;
  if (clear_y + clear_h > SCR_H) clear_h = SCR_H - clear_y;
  // Always clear tight background in black and draw white text for legibility
  g_gfx.fillRect(clear_x, clear_y, clear_w, clear_h, C_BG);
  g_gfx.setTextColor(C_WHITE);
  g_gfx.setCursor(x, y);
  g_gfx.print("DUTY: "); g_gfx.print(duty_val); g_gfx.print(" %");
  // Update DUTY scale only
  float dnow = g_core_ok ? PulsePower_getDutyPct() : g_duty;
  draw_scale("Duty", dnow, 0.0f, 100.0f, 20, 260, SCR_W - 280, 10, C_OK);
}

static void draw_values() {
  // Redraw both lines and their scales; avoid touching +/- column
  draw_freq_line();
  draw_duty_line();
  draw_main_adjust_buttons();
}

static void draw_status() {
  // Use a fixed-size clear box based on "OUTPUT: OFF" (widest expected)
  g_gfx.setFont(FONT_VAL);
  g_gfx.setTextSize(1);
  const char* prefix = "OUTPUT: ";
  const char* state  = g_running ? "ON" : "OFF";
  const char* tmpl   = "OUTPUT: OFF";
  int16_t bx, by; uint16_t bw, bh;
  g_gfx.getTextBounds((char*)tmpl, 0, 0, &bx, &by, &bw, &bh);
  int x = 20, y = 340;
  int pad = 4;
  int clear_x = x + bx - pad;
  int clear_y = y + by - pad;
  int clear_w = bw + 2*pad;
  int clear_h = bh + 2*pad;
  if (clear_x < 0) clear_x = 0; if (clear_y < 0) clear_y = 0;
  if (clear_x + clear_w > SCR_W) clear_w = SCR_W - clear_x;
  if (clear_y + clear_h > SCR_H) clear_h = SCR_H - clear_y;
  g_gfx.fillRect(clear_x, clear_y, clear_w, clear_h, C_BG);
  g_gfx.setTextColor(g_running ? C_OK : C_WARN);
  g_gfx.setCursor(x, y);
  g_gfx.print(prefix); g_gfx.print(state);
}

static void draw_buttons() {
  // Single toggle button on the left; text depends on output state
  g_gfx.fillRect(BTN_START_X, BTN_START_Y, BTN_W, BTN_H, C_BTN);
  g_gfx.drawRect(BTN_START_X, BTN_START_Y, BTN_W, BTN_H, C_TXT);
  draw_centered_in_rect(BTN_START_X, BTN_START_Y, BTN_W, BTN_H, g_running ? "STOP" : "START", C_BTN_TXT);
}

// +/- button geometry on main screen
static void draw_main_adjust_buttons() {
  int bw = BTN_W, bh = BTN_H; int gap = 12;
  int plus_x = SCR_W - 20 - bw; int minus_x = plus_x - gap - bw;
  int y = 110; // keep buttons fixed at 110 regardless of selection
  // Selected line - / + only
  g_gfx.fillRect(minus_x, y, bw, bh, C_BTN);
  g_gfx.drawRect(minus_x, y, bw, bh, C_TXT);
  draw_big_symbol(minus_x, y, bw, bh, "-", C_BTN_TXT);
  g_gfx.fillRect(plus_x, y, bw, bh, C_BTN);
  g_gfx.drawRect(plus_x, y, bw, bh, C_TXT);
  draw_big_symbol(plus_x, y, bw, bh, "+", C_BTN_TXT);
}

static float freq_step_for_value(float v) {
  // Determine a reasonable step based on the current magnitude
  if (v > 1000000.0f) return 1000000.0f;   // above 1 MHz => 1 MHz steps
  if (v > 1000.0f)    return 1000.0f;      // above 1 kHz => 1 kHz steps
  return 1.0f;                              // otherwise 1 Hz
}

static float freq_step_for_unit() {
  // Derive step from current main-screen frequency (or core value)
  float base = g_core_ok ? PulsePower_getFreqHz() : g_freq;
  return freq_step_for_value(base);
}

static void draw_main() {
  g_gfx.fillScreen(C_BASE);
  draw_header();
  draw_values();
  draw_status();
  draw_buttons();
  // Draw Menu button centered
  g_gfx.fillRect(BTN_MENU_X, BTN_MENU_Y, BTN_MENU_W, BTN_MENU_H, C_BTN);
  g_gfx.drawRect(BTN_MENU_X, BTN_MENU_Y, BTN_MENU_W, BTN_MENU_H, C_TXT);
  draw_centered_in_rect(BTN_MENU_X, BTN_MENU_Y, BTN_MENU_W, BTN_MENU_H, "Menu", C_BTN_TXT);
  // Parameters above STOP
  g_gfx.fillRect(BTN_PARAM_X, BTN_PARAM_Y, BTN_PARAM_W, BTN_PARAM_H, C_BTN);
  g_gfx.drawRect(BTN_PARAM_X, BTN_PARAM_Y, BTN_PARAM_W, BTN_PARAM_H, C_TXT);
  draw_centered_in_rect(BTN_PARAM_X, BTN_PARAM_Y, BTN_PARAM_W, BTN_PARAM_H, "Parameters", C_BTN_TXT);
}

static void draw_menu() {
  g_gfx.fillScreen(C_BASE);
  // Title
  g_gfx.setFont(FONT_HDR); g_gfx.setTextSize(1); g_gfx.setTextColor(C_TXT);
  g_gfx.setCursor(20, 42); g_gfx.print("Menu");
  // Two large buttons
  int MW = 300, MH = 120; int MX1=40, MY1=120; int MX2=SCR_W-40-MW, MY2=120;
  // PWM Output
  g_gfx.fillRect(MX1, MY1, MW, MH, C_BTN);
  g_gfx.drawRect(MX1, MY1, MW, MH, C_TXT);
  draw_centered_in_rect(MX1, MY1, MW, MH, "PWM Output", C_BTN_TXT);
  // Function Generator
  g_gfx.fillRect(MX2, MY2, MW, MH, C_BTN);
  g_gfx.drawRect(MX2, MY2, MW, MH, C_TXT);
  draw_centered_in_rect(MX2, MY2, MW, MH, "Function Generator", C_BTN_TXT);
}

// ---------------- Function Generator (UI only, stub backend) ----------------
static enum { FG_SINE=0, FG_TRI=1, FG_SAW=2 } g_fg_wave = FG_SINE;
static float g_fg_freq = 1000.0f;   // Hz
static int   g_fg_amp  = 50;        // % (0..100)
static int   g_fg_rise = 50;        // % (0..100) for saw
static int   g_fg_fall = 50;        // % (0..100) for saw
static enum { FG_DAC1=0, FG_DAC2=1, FG_BOTH=2 } g_fg_out = FG_DAC1;
static bool  g_fg_running = false;
// FG stepper button sizing (left params)
static const int FG_STEP_W = 120; // width of +/- (2x)
// Height derived from row height minus vertical shrink; apply upward shift
static const int FG_STEP_G = 18;  // gap between - and + (slightly larger)
static const int FG_STEP_MX = 160; // minus x offset from PX
static const int FG_ROW_H  = 90;   // vertical spacing between rows (Frequency, next rows)
static const int FG_STEP_VSHRINK = 20; // shrink buttons vertically from full row height
static const int FG_STEP_YSHIFT  = -22; // shift buttons up (negative = up); moved up by 10px

// FG status helper: clear and redraw OUTPUT: ON/OFF
static void draw_fg_status() {
  // Render OUTPUT: ON/OFF at top-right; clear a fixed-size box based on "OUTPUT: OFF"
  g_gfx.setFont(FONT_VAL);
  g_gfx.setTextSize(1);
  const char* prefix = "OUTPUT: ";
  const char* state  = g_fg_running ? "ON" : "OFF";
  const char* tmpl   = "OUTPUT: OFF";
  int16_t bx, by; uint16_t bw, bh;
  g_gfx.getTextBounds((char*)tmpl, 0, 0, &bx, &by, &bw, &bh);
  int pad = 4;
  int y = 42; // align with header baseline row
  // Right-align so text ends at SCR_W - 20 using template metrics
  int x = (SCR_W - 20) - ((int)bw + (int)bx);
  int clear_x = x + bx - pad;
  int clear_y = y + by - pad;
  int clear_w = bw + 2*pad;
  int clear_h = bh + 2*pad;
  if (clear_x < 0) clear_x = 0; if (clear_y < 0) clear_y = 0;
  if (clear_x + clear_w > SCR_W) clear_w = SCR_W - clear_x;
  if (clear_y + clear_h > SCR_H) clear_h = SCR_H - clear_y;
  g_gfx.fillRect(clear_x, clear_y, clear_w, clear_h, C_BG);
  g_gfx.setTextColor(g_fg_running ? C_OK : C_WARN);
  g_gfx.setCursor(x, y);
  g_gfx.print(prefix); g_gfx.print(state);
}

static void draw_radio(int cx, int cy, bool on) {
  g_gfx.drawCircle(cx, cy, 10, C_TXT);
  if (on) g_gfx.fillCircle(cx, cy, 6, C_OK);
}

static void draw_wave_preview(int x, int y, int w, int h, int type) {
  // Simple outlines of waveforms inside the rect
  g_gfx.drawRect(x, y, w, h, C_TXT);
  int lx = x+4, ly = y+h-4, rx = x+w-4, ty = y+4;
  if (type == FG_SINE) {
    // crude sine: 4 quarter arcs via lines
    for (int i=0;i<w-8;i++){
      float t0 = (float)i/(float)(w-8);
      float t1 = (float)(i+1)/(float)(w-8);
      int y0 = ty + (int)((h-8)*(0.5f - 0.5f*sinf(t0*2*PI)));
      int y1 = ty + (int)((h-8)*(0.5f - 0.5f*sinf(t1*2*PI)));
      g_gfx.drawLine(lx+i, y0, lx+i+1, y1, C_TXT);
    }
  } else if (type == FG_TRI) {
    g_gfx.drawLine(lx, ly, (lx+rx)/2, ty, C_TXT);
    g_gfx.drawLine((lx+rx)/2, ty, rx, ly, C_TXT);
  } else { // FG_SAW
    g_gfx.drawLine(lx, ly, rx-10, ty, C_TXT);
    g_gfx.drawLine(rx-10, ty, rx, ly, C_TXT);
  }
}

static void draw_fg_value(const char* label, const char* val, int x, int y) {
  // Label with tight black background
  g_gfx.setFont(FONT_HDR); g_gfx.setTextSize(1); g_gfx.setTextColor(C_TXT);
  {
    int16_t bx, by; uint16_t bw, bh; int pad=3;
    g_gfx.getTextBounds((char*)label, 0, 0, &bx, &by, &bw, &bh);
    int cx = x + bx - pad; int cy = y + by - pad; int cw = bw + 2*pad; int ch = bh + 2*pad;
    if (cx<0) cx=0; if (cy<0) cy=0; if (cx+cw>SCR_W) cw = SCR_W-cx; if (cy+ch>SCR_H) ch = SCR_H-cy;
    g_gfx.fillRect(cx, cy, cw, ch, C_BG);
  }
  g_gfx.setCursor(x, y); g_gfx.print(label);
  // Value with tight black background
  g_gfx.setFont(FONT_VAL);
  {
    int16_t bx, by; uint16_t bw, bh; int pad=3; int vy = y+38;
    g_gfx.getTextBounds((char*)val, 0, 0, &bx, &by, &bw, &bh);
    int cx = x + bx - pad; int cy = vy + by - pad; int cw = bw + 2*pad; int ch = bh + 2*pad;
    if (cx<0) cx=0; if (cy<0) cy=0; if (cx+cw>SCR_W) cw = SCR_W-cx; if (cy+ch>SCR_H) ch = SCR_H-cy;
    g_gfx.fillRect(cx, cy, cw, ch, C_BG);
    g_gfx.setCursor(x, vy); g_gfx.print(val);
  }
}

static void draw_funcgen() {
  g_gfx.fillScreen(C_BASE);
  // Header
  g_gfx.setFont(FONT_HDR); g_gfx.setTextSize(1); g_gfx.setTextColor(C_TXT);
  g_gfx.setCursor(20, 42); g_gfx.print("Function Generator");
  // FG Output status
  draw_fg_status();

  // Left: parameters
  int PX = 30, PY = 100;
  char buf[48];
  // Frequency (always)
  {
    String s; float f = g_fg_freq;
    if (f >= 1000000.0f) { s = String(f/1000000.0f, 3); while (s.endsWith("0")) s.remove(s.length()-1); if (s.endsWith(".")) s.remove(s.length()-1); s += " MHz"; }
    else if (f >= 1000.0f) { s = String(f/1000.0f, 3); while (s.endsWith("0")) s.remove(s.length()-1); if (s.endsWith(".")) s.remove(s.length()-1); s += " kHz"; }
    else { s = String(f, 0); s += " Hz"; }
    draw_fg_value("Frequency", s.c_str(), PX, PY);
  }
  // Draw +/- steppers next to Frequency, shorter and shifted up
  {
    int stepH = FG_ROW_H - FG_STEP_VSHRINK; if (stepH < 20) stepH = 20; int yBtn = PY + FG_STEP_YSHIFT; if (yBtn < 0) yBtn = 0;
    int mx1 = PX + FG_STEP_MX; int px1 = mx1 + FG_STEP_W + FG_STEP_G;
    g_gfx.drawRect(mx1, yBtn, FG_STEP_W, stepH, C_TXT); draw_big_symbol(mx1, yBtn, FG_STEP_W, stepH, "-", C_BTN_TXT);
    g_gfx.drawRect(px1, yBtn, FG_STEP_W, stepH, C_TXT); draw_big_symbol(px1, yBtn, FG_STEP_W, stepH, "+", C_BTN_TXT);
  }
  // Amplitude or rates
  if (g_fg_wave == FG_SAW) {
    snprintf(buf, sizeof(buf), "%d %%", g_fg_rise); draw_fg_value("Rise", buf, PX, PY+90);
    snprintf(buf, sizeof(buf), "%d %%", g_fg_fall); draw_fg_value("Fall", buf, PX, PY+180);
    // Steppers for Rise and Fall, shorter and shifted up
    {
      int yRow = PY+90; int stepH = FG_ROW_H - FG_STEP_VSHRINK; if (stepH < 20) stepH = 20; int yBtn = yRow + FG_STEP_YSHIFT; if (yBtn < 0) yBtn = 0;
      int mx1 = PX + FG_STEP_MX; int px1 = mx1 + FG_STEP_W + FG_STEP_G;
      g_gfx.drawRect(mx1, yBtn, FG_STEP_W, stepH, C_TXT); draw_big_symbol(mx1, yBtn, FG_STEP_W, stepH, "-", C_BTN_TXT);
      g_gfx.drawRect(px1, yBtn, FG_STEP_W, stepH, C_TXT); draw_big_symbol(px1, yBtn, FG_STEP_W, stepH, "+", C_BTN_TXT);
    }
    {
      int yRow = PY+180; int stepH = FG_ROW_H - FG_STEP_VSHRINK; if (stepH < 20) stepH = 20; int yBtn = yRow + FG_STEP_YSHIFT; if (yBtn < 0) yBtn = 0;
      int mx1 = PX + FG_STEP_MX; int px1 = mx1 + FG_STEP_W + FG_STEP_G;
      g_gfx.drawRect(mx1, yBtn, FG_STEP_W, stepH, C_TXT); draw_big_symbol(mx1, yBtn, FG_STEP_W, stepH, "-", C_BTN_TXT);
      g_gfx.drawRect(px1, yBtn, FG_STEP_W, stepH, C_TXT); draw_big_symbol(px1, yBtn, FG_STEP_W, stepH, "+", C_BTN_TXT);
    }
  } else {
    snprintf(buf, sizeof(buf), "%d %%", g_fg_amp); draw_fg_value("Amplitude", buf, PX, PY+90);
    // Steppers for Amplitude, shorter and shifted up
    {
      int yRow = PY+90; int stepH = FG_ROW_H - FG_STEP_VSHRINK; if (stepH < 20) stepH = 20; int yBtn = yRow + FG_STEP_YSHIFT; if (yBtn < 0) yBtn = 0;
      int mx1 = PX + FG_STEP_MX; int px1 = mx1 + FG_STEP_W + FG_STEP_G;
      g_gfx.drawRect(mx1, yBtn, FG_STEP_W, stepH, C_TXT); draw_big_symbol(mx1, yBtn, FG_STEP_W, stepH, "-", C_BTN_TXT);
      g_gfx.drawRect(px1, yBtn, FG_STEP_W, stepH, C_TXT); draw_big_symbol(px1, yBtn, FG_STEP_W, stepH, "+", C_BTN_TXT);
    }
  }
  // Routing buttons removed from FG main; moved to FG Parameters screen

  // Right column anchored to Parameters button (which is on the right).
  // Radios tangent to the LEFT edge of this column; previews fill to the right inside the column.
  const int RADIO_R = 10; const int RADIO_DIAM = 2*RADIO_R;
  const int LEFT_PAD = 12;   // inner padding from the column's left edge
  const int RIGHT_PAD = 12;  // inner padding from the column's right edge
  const int RS = 12;         // spacing between radio and preview
  const int LABEL_H = 22; int GAP = 18;
  const int COL_X0 = BTN_PARAM_X;                    // left edge of right column
  const int COL_X1 = BTN_PARAM_X + BTN_PARAM_W;      // right edge of right column
  int WH = 60;                                       // preview height
  // Place radio to be tangent to the left edge, inside the column
  int radio_cx = COL_X0 + LEFT_PAD + RADIO_R;
  // Compute preview left and width to fit to the right, inside the column
  int WX0 = radio_cx + RADIO_R + RS;
  int WW  = COL_X1 - RIGHT_PAD - WX0;
  if (WW < 100) {
    WW = 100; // minimum preview width for legibility
    WX0 = COL_X1 - RIGHT_PAD - WW;
    // Ensure preview doesn't overlap the radio
    int min_WX0 = COL_X0 + LEFT_PAD + RADIO_DIAM + RS;
    if (WX0 < min_WX0) WX0 = min_WX0;
  }

  // Vertical placement (bottom-up) to avoid overlapping Parameters button
  int max_bottom = BTN_PARAM_Y - 12; // keep content above Parameters with padding
  int CH = WH + LABEL_H; // content height (preview + label)
  // bottom-up layout to guarantee no overlap with Parameters button
  int WY2 = max_bottom - CH;
  int WY1 = WY2 - GAP - CH;
  int WY0 = WY1 - GAP - CH;
  if (WY0 < 80) { // if crowded, reduce gaps
    int shift = 80 - WY0; WY0 += shift; WY1 += shift; WY2 += shift; if (GAP > 10) GAP = 10;
  }
  // Sine
  draw_wave_preview(WX0, WY0, WW, WH, FG_SINE);
  draw_radio(radio_cx, WY0 + WH/2, g_fg_wave==FG_SINE);
  draw_centered_in_rect(WX0, WY0+WH+2, WW, LABEL_H, "Sine", C_TXT);
  // Triangle
  draw_wave_preview(WX0, WY1, WW, WH, FG_TRI);
  draw_radio(radio_cx, WY1 + WH/2, g_fg_wave==FG_TRI);
  draw_centered_in_rect(WX0, WY1+WH+2, WW, LABEL_H, "Triangle", C_TXT);
  // Saw
  draw_wave_preview(WX0, WY2, WW, WH, FG_SAW);
  draw_radio(radio_cx, WY2 + WH/2, g_fg_wave==FG_SAW);
  draw_centered_in_rect(WX0, WY2+WH+2, WW, LABEL_H, "Sawtooth", C_TXT);

  // Bottom controls like main: START/STOP, Menu (center), Parameters (right)
  // START/STOP on left
  g_gfx.fillRect(BTN_START_X, BTN_START_Y, BTN_W, BTN_H, C_BTN);
  g_gfx.drawRect(BTN_START_X, BTN_START_Y, BTN_W, BTN_H, C_TXT);
  draw_centered_in_rect(BTN_START_X, BTN_START_Y, BTN_W, BTN_H, g_fg_running ? "STOP" : "START", C_BTN_TXT);
  // Menu center
  g_gfx.fillRect(BTN_MENU_X, BTN_MENU_Y, BTN_MENU_W, BTN_MENU_H, C_BTN);
  g_gfx.drawRect(BTN_MENU_X, BTN_MENU_Y, BTN_MENU_W, BTN_MENU_H, C_TXT);
  draw_centered_in_rect(BTN_MENU_X, BTN_MENU_Y, BTN_MENU_W, BTN_MENU_H, "Menu", C_BTN_TXT);
  // Parameters right
  g_gfx.fillRect(BTN_PARAM_X, BTN_PARAM_Y, BTN_PARAM_W, BTN_PARAM_H, C_BTN);
  g_gfx.drawRect(BTN_PARAM_X, BTN_PARAM_Y, BTN_PARAM_W, BTN_PARAM_H, C_TXT);
  draw_centered_in_rect(BTN_PARAM_X, BTN_PARAM_Y, BTN_PARAM_W, BTN_PARAM_H, "Parameters", C_BTN_TXT);
}

// Redraw only the left parameters (frequency, amplitude/rise/fall) and routing buttons
static void draw_funcgen_left_params_only() {
  int PX = 30, PY = 100;
  // Clear only the left column tightly: from x=0 to the right edge of the plus button,
  // and from y=80 down to the bottom edge of the lowest row's steppers.
  int stepH = FG_ROW_H - FG_STEP_VSHRINK; if (stepH < 20) stepH = 20;
  int mx1 = PX + FG_STEP_MX;                   // minus x
  int px1 = mx1 + FG_STEP_W + FG_STEP_G;       // plus x
  int right_edge = px1 + FG_STEP_W;            // right edge of plus
  int PADX = 8; int PADY = 6;
  int x0 = 0; int y0 = 80;
  int yRowBottom;
  if (g_fg_wave == FG_SAW) {
    // Bottom aligned with bottom of Fall % steppers
    yRowBottom = (PY + 180) + FG_STEP_YSHIFT + stepH;
  } else {
    // Bottom aligned with bottom of Amplitude steppers
    yRowBottom = (PY + 90) + FG_STEP_YSHIFT + stepH;
  }
  int x1 = right_edge + PADX; if (x1 > SCR_W) x1 = SCR_W;
  int y1 = yRowBottom + PADY; if (y1 > BTN_PARAM_Y - 12) y1 = BTN_PARAM_Y - 12; if (y1 > SCR_H) y1 = SCR_H;
  int w = x1 - x0; if (w < 0) w = 0; int h = y1 - y0; if (h < 0) h = 0;
  g_gfx.fillRect(x0, y0, w, h, C_BG);
  // Frequency
  char buf[48]; String s; float f = g_fg_freq;
  if (f >= 1000000.0f) { s = String(f/1000000.0f, 3); while (s.endsWith("0")) s.remove(s.length()-1); if (s.endsWith(".")) s.remove(s.length()-1); s += " MHz"; }
  else if (f >= 1000.0f) { s = String(f/1000.0f, 3); while (s.endsWith("0")) s.remove(s.length()-1); if (s.endsWith(".")) s.remove(s.length()-1); s += " kHz"; }
  else { s = String(f, 0); s += " Hz"; }
  draw_fg_value("Frequency", s.c_str(), PX, PY);
  // Visible steppers for Frequency, shorter and shifted up
  { int y=PY + FG_STEP_YSHIFT; if (y<0) y=0; int stepH = FG_ROW_H - FG_STEP_VSHRINK; if (stepH < 20) stepH = 20; int mx1 = PX + FG_STEP_MX; int px1 = mx1 + FG_STEP_W + FG_STEP_G;
    g_gfx.drawRect(mx1, y, FG_STEP_W, stepH, C_TXT); draw_big_symbol(mx1, y, FG_STEP_W, stepH, "-", C_BTN_TXT);
    g_gfx.drawRect(px1, y, FG_STEP_W, stepH, C_TXT); draw_big_symbol(px1, y, FG_STEP_W, stepH, "+", C_BTN_TXT); }
  // Secondary values
  if (g_fg_wave == FG_SAW) {
    snprintf(buf, sizeof(buf), "%d %%", g_fg_rise); draw_fg_value("Rise", buf, PX, PY+90);
    snprintf(buf, sizeof(buf), "%d %%", g_fg_fall); draw_fg_value("Fall", buf, PX, PY+180);
    // Steppers for Rise and Fall, shorter and shifted up
    { int y=PY+90 + FG_STEP_YSHIFT; if (y<0) y=0; int stepH = FG_ROW_H - FG_STEP_VSHRINK; if (stepH < 20) stepH = 20; int mx1 = PX + FG_STEP_MX; int px1 = mx1 + FG_STEP_W + FG_STEP_G;
      g_gfx.drawRect(mx1, y, FG_STEP_W, stepH, C_TXT); draw_big_symbol(mx1, y, FG_STEP_W, stepH, "-", C_BTN_TXT);
      g_gfx.drawRect(px1, y, FG_STEP_W, stepH, C_TXT); draw_big_symbol(px1, y, FG_STEP_W, stepH, "+", C_BTN_TXT); }
    { int y=PY+180 + FG_STEP_YSHIFT; if (y<0) y=0; int stepH = FG_ROW_H - FG_STEP_VSHRINK; if (stepH < 20) stepH = 20; int mx1 = PX + FG_STEP_MX; int px1 = mx1 + FG_STEP_W + FG_STEP_G;
      g_gfx.drawRect(mx1, y, FG_STEP_W, stepH, C_TXT); draw_big_symbol(mx1, y, FG_STEP_W, stepH, "-", C_BTN_TXT);
      g_gfx.drawRect(px1, y, FG_STEP_W, stepH, C_TXT); draw_big_symbol(px1, y, FG_STEP_W, stepH, "+", C_BTN_TXT); }
  } else {
    snprintf(buf, sizeof(buf), "%d %%", g_fg_amp); draw_fg_value("Amplitude", buf, PX, PY+90);
    // Steppers for Amplitude, shorter and shifted up
    { int y=PY+90 + FG_STEP_YSHIFT; if (y<0) y=0; int stepH = FG_ROW_H - FG_STEP_VSHRINK; if (stepH < 20) stepH = 20; int mx1 = PX + FG_STEP_MX; int px1 = mx1 + FG_STEP_W + FG_STEP_G;
      g_gfx.drawRect(mx1, y, FG_STEP_W, stepH, C_TXT); draw_big_symbol(mx1, y, FG_STEP_W, stepH, "-", C_BTN_TXT);
      g_gfx.drawRect(px1, y, FG_STEP_W, stepH, C_TXT); draw_big_symbol(px1, y, FG_STEP_W, stepH, "+", C_BTN_TXT); }
  }
  // Routing moved to FG Parameters screen; nothing else to draw here
  // Redraw FG output status (area was cleared by this partial redraw)
  draw_fg_status();
}

// Redraw only the right-hand waveform stack (radios + previews + labels)
static void draw_funcgen_right_stack_only() {
  const int RADIO_R = 10; const int RADIO_DIAM = 2*RADIO_R;
  const int LEFT_PAD = 12; const int RIGHT_PAD = 12; const int RS = 12;
  const int LABEL_H = 22; int GAP = 18; int WH = 60;
  const int COL_X0 = BTN_PARAM_X; const int COL_X1 = BTN_PARAM_X + BTN_PARAM_W;
  // Clear the right column region above Parameters
  int clear_x = COL_X0 - 4; if (clear_x < 0) clear_x = 0;
  g_gfx.fillRect(clear_x, 80, (COL_X1 - COL_X0) + 8, BTN_PARAM_Y - 80, C_BG);
  int radio_cx = COL_X0 + LEFT_PAD + RADIO_R;
  int WX0 = radio_cx + RADIO_R + RS;
  int WW  = COL_X1 - RIGHT_PAD - WX0;
  if (WW < 100) { WW = 100; WX0 = COL_X1 - RIGHT_PAD - WW; int min_WX0 = COL_X0 + LEFT_PAD + RADIO_DIAM + RS; if (WX0 < min_WX0) WX0 = min_WX0; }
  int max_bottom = BTN_PARAM_Y - 12; int CH = WH + LABEL_H;
  int WY2 = max_bottom - CH; int WY1 = WY2 - GAP - CH; int WY0 = WY1 - GAP - CH;
  if (WY0 < 80) { int shift = 80 - WY0; WY0 += shift; WY1 += shift; WY2 += shift; if (GAP > 10) GAP = 10; }
  // Draw previews and radios
  draw_wave_preview(WX0, WY0, WW, WH, FG_SINE);
  draw_radio(radio_cx, WY0 + WH/2, g_fg_wave==FG_SINE);
  draw_centered_in_rect(WX0, WY0+WH+2, WW, LABEL_H, "Sine", C_TXT);
  draw_wave_preview(WX0, WY1, WW, WH, FG_TRI);
  draw_radio(radio_cx, WY1 + WH/2, g_fg_wave==FG_TRI);
  draw_centered_in_rect(WX0, WY1+WH+2, WW, LABEL_H, "Triangle", C_TXT);
  draw_wave_preview(WX0, WY2, WW, WH, FG_SAW);
  draw_radio(radio_cx, WY2 + WH/2, g_fg_wave==FG_SAW);
  draw_centered_in_rect(WX0, WY2+WH+2, WW, LABEL_H, "Sawtooth", C_TXT);
  // Make sure FG status remains visible
  draw_fg_status();
}

// Redraw only routing buttons area
// (routing-only redraw removed; routing lives in FG Parameters screen)

// Redraw only the START/STOP button at bottom-left
static void draw_funcgen_start_only() {
  g_gfx.fillRect(BTN_START_X, BTN_START_Y, BTN_W, BTN_H, C_BTN);
  g_gfx.drawRect(BTN_START_X, BTN_START_Y, BTN_W, BTN_H, C_TXT);
  draw_centered_in_rect(BTN_START_X, BTN_START_Y, BTN_W, BTN_H, g_fg_running ? "STOP" : "START", C_BTN_TXT);
  // Keep FG status fresh on start/stop redraws
  draw_fg_status();
}

// ----- Function Generator Parameters screen (routing) -----
static void draw_fg_params_screen() {
  g_gfx.fillScreen(C_BASE);
  // Header
  g_gfx.setFont(FONT_HDR); g_gfx.setTextSize(1); g_gfx.setTextColor(C_TXT);
  g_gfx.setCursor(20, 42); g_gfx.print("FG Parameters");
  // (No OUTPUT status on FG Parameters per request)

  // Routing options
  int PX = 30, RY = 120, RW = 220, RH = 60, GAP = 20;
  auto drawRouteBig = [&](int x, int y, const char* t, bool on){ g_gfx.fillRect(x,y,RW,RH, C_BTN); g_gfx.drawRect(x,y,RW,RH, on?C_OK:C_TXT); draw_centered_in_rect(x,y,RW,RH,t,C_BTN_TXT); };
  drawRouteBig(PX,          RY,            "DAC1", g_fg_out==FG_DAC1);
  drawRouteBig(PX,          RY+RH+GAP,     "DAC2", g_fg_out==FG_DAC2);
  drawRouteBig(PX,          RY+2*(RH+GAP), "Both", g_fg_out==FG_BOTH);

  // Back right only (reuse Parameters button geometry)
  g_gfx.fillRect(BTN_PARAM_X, BTN_PARAM_Y, BTN_PARAM_W, BTN_PARAM_H, C_BTN);
  g_gfx.drawRect(BTN_PARAM_X, BTN_PARAM_Y, BTN_PARAM_W, BTN_PARAM_H, C_TXT);
  draw_centered_in_rect(BTN_PARAM_X, BTN_PARAM_Y, BTN_PARAM_W, BTN_PARAM_H, "Back", C_BTN_TXT);
}

// ----- Parameters screen -----
// Make input boxes narrower by ~60px
static int IB_W=260, IB_H=56; // input box
static int IB_FREQ_X, IB_FREQ_Y, IB_DUTY_X, IB_DUTY_Y;
// Keypad grid 3x4
static int KP_X, KP_Y, KP_W=120, KP_H=70, KP_G=10;
static int BTN_APPLY_X, BTN_APPLY_Y, BTN_APPLY_W=220, BTN_APPLY_H=60;
static int BTN_CANCEL_X, BTN_CANCEL_Y, BTN_CANCEL_W=220, BTN_CANCEL_H=60;
// Unit buttons
static int UNIT_W=100, UNIT_H=50;
static int BTN_UNIT_HZ_X, BTN_UNIT_KHZ_X, BTN_UNIT_MHZ_X, UNIT_Y;
// Duty adjust buttons
static int ADJ_W=120, ADJ_H=50;
static int ADJ_COL_G=10, ADJ_ROW_G=10;
static int BTN_DN10_X, BTN_DN1_X, BTN_UP1_X, BTN_UP10_X, ADJ_ROW1_Y, ADJ_ROW2_Y;

static void draw_input_box(int x, int y, const char* label, const String& val, bool selected) {
  g_gfx.setFont(FONT_HDR);
  g_gfx.setTextSize(1);
  g_gfx.setTextColor(C_TXT);
  g_gfx.setCursor(x, y-8);
  g_gfx.print(label);
  g_gfx.drawRect(x, y, IB_W, IB_H, selected ? C_OK : C_TXT);
  g_gfx.setFont(FONT_VAL);
  g_gfx.setTextSize(1);
  g_gfx.setTextColor(C_TXT);
  g_gfx.setCursor(x+10, y+IB_H-16);
  g_gfx.print(val);
}

static void draw_key_label(int cx, int cy, const char* txt) {
  g_gfx.drawRect(cx, cy, KP_W, KP_H, C_TXT);
  draw_centered_in_rect(cx, cy, KP_W, KP_H, txt, C_BTN_TXT);
}

static void draw_params() {
  g_gfx.fillScreen(C_BASE);
  // Header
  g_gfx.setFont(FONT_HDR);
  g_gfx.setTextSize(1);
  g_gfx.setTextColor(C_TXT);
  g_gfx.setCursor(20, 42);
  g_gfx.print("Parameters");

  // Input boxes
  const char* unitLbl = (g_freq_unit==UNIT_HZ?"Frequency (Hz)":(g_freq_unit==UNIT_KHZ?"Frequency (kHz)":"Frequency (MHz)"));
  draw_input_box(IB_FREQ_X, IB_FREQ_Y, unitLbl, g_freq_khz_str, g_field==FIELD_FREQ);
  draw_input_box(IB_DUTY_X, IB_DUTY_Y, "Duty (%)", g_duty_str, g_field==FIELD_DUTY);

  if (g_field == FIELD_FREQ) {
    // Keypad
    const char* keys[4][3] = { {"1","2","3"}, {"4","5","6"}, {"7","8","9"}, {".","0","BKSP"} };
    for (int r=0;r<4;r++){
      for (int c=0;c<3;c++){
        int x = KP_X + c*(KP_W+KP_G);
        int y = KP_Y + r*(KP_H+KP_G);
        g_gfx.fillRect(x, y, KP_W, KP_H, C_BTN);
        draw_key_label(x, y, keys[r][c]);
      }
    }
    // Unit buttons
    g_gfx.fillRect(BTN_UNIT_HZ_X, UNIT_Y, UNIT_W, UNIT_H, C_BTN);
    g_gfx.drawRect(BTN_UNIT_HZ_X, UNIT_Y, UNIT_W, UNIT_H, C_TXT);
    draw_centered_in_rect(BTN_UNIT_HZ_X, UNIT_Y, UNIT_W, UNIT_H, "Hz", C_BTN_TXT);
    g_gfx.fillRect(BTN_UNIT_KHZ_X, UNIT_Y, UNIT_W, UNIT_H, C_BTN);
    g_gfx.drawRect(BTN_UNIT_KHZ_X, UNIT_Y, UNIT_W, UNIT_H, C_TXT);
    draw_centered_in_rect(BTN_UNIT_KHZ_X, UNIT_Y, UNIT_W, UNIT_H, "kHz", C_BTN_TXT);
    g_gfx.fillRect(BTN_UNIT_MHZ_X, UNIT_Y, UNIT_W, UNIT_H, C_BTN);
    g_gfx.drawRect(BTN_UNIT_MHZ_X, UNIT_Y, UNIT_W, UNIT_H, C_TXT);
    draw_centered_in_rect(BTN_UNIT_MHZ_X, UNIT_Y, UNIT_W, UNIT_H, "MHz", C_BTN_TXT);
  } else {
    // Duty adjust buttons instead of keypad
    // Swap +1% and -1% positions: top-left becomes -1%, top-right becomes +1%
    g_gfx.fillRect(BTN_DN10_X, ADJ_ROW1_Y, ADJ_W, ADJ_H, C_BTN);
    g_gfx.drawRect(BTN_DN10_X, ADJ_ROW1_Y, ADJ_W, ADJ_H, C_TXT);
    draw_centered_in_rect(BTN_DN10_X, ADJ_ROW1_Y, ADJ_W, ADJ_H, "-1%", C_BTN_TXT);
    g_gfx.fillRect(BTN_DN1_X, ADJ_ROW1_Y, ADJ_W, ADJ_H, C_BTN);
    g_gfx.drawRect(BTN_DN1_X, ADJ_ROW1_Y, ADJ_W, ADJ_H, C_TXT);
    draw_centered_in_rect(BTN_DN1_X, ADJ_ROW1_Y, ADJ_W, ADJ_H, "+1%", C_BTN_TXT);
    g_gfx.fillRect(BTN_UP1_X, ADJ_ROW2_Y, ADJ_W, ADJ_H, C_BTN);
    g_gfx.drawRect(BTN_UP1_X, ADJ_ROW2_Y, ADJ_W, ADJ_H, C_TXT);
    draw_centered_in_rect(BTN_UP1_X, ADJ_ROW2_Y, ADJ_W, ADJ_H, "-10%", C_BTN_TXT);
    g_gfx.fillRect(BTN_UP10_X, ADJ_ROW2_Y, ADJ_W, ADJ_H, C_BTN);
    g_gfx.drawRect(BTN_UP10_X, ADJ_ROW2_Y, ADJ_W, ADJ_H, C_TXT);
    draw_centered_in_rect(BTN_UP10_X, ADJ_ROW2_Y, ADJ_W, ADJ_H, "+10%", C_BTN_TXT);
  }

  // Apply/Cancel
  g_gfx.fillRect(BTN_APPLY_X, BTN_APPLY_Y, BTN_APPLY_W, BTN_APPLY_H, C_BTN);
  g_gfx.drawRect(BTN_APPLY_X, BTN_APPLY_Y, BTN_APPLY_W, BTN_APPLY_H, C_TXT);
  draw_centered_in_rect(BTN_APPLY_X, BTN_APPLY_Y, BTN_APPLY_W, BTN_APPLY_H, "Apply", C_BTN_TXT);

  g_gfx.fillRect(BTN_CANCEL_X, BTN_CANCEL_Y, BTN_CANCEL_W, BTN_CANCEL_H, C_BTN);
  g_gfx.drawRect(BTN_CANCEL_X, BTN_CANCEL_Y, BTN_CANCEL_W, BTN_CANCEL_H, C_TXT);
  draw_centered_in_rect(BTN_CANCEL_X, BTN_CANCEL_Y, BTN_CANCEL_W, BTN_CANCEL_H, "Cancel", C_BTN_TXT);
}

// Partial redraw: only refresh the Frequency input box (label + box + value)
static void redraw_params_freq_box_only() {
  const char* unitLbl = (g_freq_unit==UNIT_HZ?"Frequency (Hz)":(g_freq_unit==UNIT_KHZ?"Frequency (kHz)":"Frequency (MHz)"));
  // Clear a safe region that covers the label area above the box and the box itself
  int cx = IB_FREQ_X - 6;
  int cy = IB_FREQ_Y - 28; // label sits at y-8; add padding
  int cw = IB_W + 12;
  int ch = IB_H + 40;
  if (cx < 0) cx = 0; if (cy < 0) cy = 0; if (cx+cw > SCR_W) cw = SCR_W - cx; if (cy+ch > SCR_H) ch = SCR_H - cy;
  g_gfx.fillRect(cx, cy, cw, ch, C_BG);
  // Redraw just the input box with current value
  draw_input_box(IB_FREQ_X, IB_FREQ_Y, unitLbl, g_freq_khz_str, g_field==FIELD_FREQ);
}

void setup() {
  // Try to boot CM4 early (in case option bytes don't autoboot)
  #ifdef RCC_BOOT_C2
    HAL_RCCEx_EnableBootCore(RCC_BOOT_C2);
  #endif
  // No RPC here; UI runs standalone while M4 stub runs output
  Serial.begin(115200);
  g_gfx.begin();
  g_gfx.byteSwap();
  g_gfx.setRotation(ROTATION);
  g_bl.begin(100);

  Wire1.begin();
  Wire1.setClock(400000);
  bool touch_ok = g_touch.begin();

  SCR_W = g_gfx.width();
  SCR_H = g_gfx.height();
  BTN_START_X = 20; BTN_START_Y = SCR_H - BTN_H - 20;
  BTN_STOP_X  = SCR_W - BTN_W - 20; BTN_STOP_Y = SCR_H - BTN_H - 20;
  // Menu button layout (center)
  BTN_MENU_Y = BTN_START_Y;
  BTN_MENU_X = (SCR_W - BTN_MENU_W)/2;
  // Parameters button at old STOP position, same size
  BTN_PARAM_W = BTN_W; BTN_PARAM_H = BTN_H; BTN_PARAM_X = BTN_STOP_X;
  BTN_PARAM_Y = BTN_STOP_Y;
  // Params screen layout
  IB_FREQ_X = 20; IB_FREQ_Y = 100;
  IB_DUTY_X = 20; IB_DUTY_Y = IB_FREQ_Y + IB_H + 40;
  KP_X = SCR_W - (3*KP_W + 2*KP_G) - 20;
  KP_Y = 20; // 20px from top of screen
  BTN_APPLY_Y = SCR_H - BTN_APPLY_H - 20; BTN_APPLY_X = 20;
  BTN_CANCEL_Y = BTN_APPLY_Y; BTN_CANCEL_X = SCR_W - BTN_CANCEL_W - 20;
  // Unit buttons under duty box (when freq selected)
  UNIT_Y = IB_DUTY_Y + IB_H + 20;
  BTN_UNIT_HZ_X  = IB_DUTY_X;
  BTN_UNIT_KHZ_X = BTN_UNIT_HZ_X + UNIT_W + 16;
  BTN_UNIT_MHZ_X = BTN_UNIT_KHZ_X + UNIT_W + 16;
  // Duty adjust buttons should occupy the keypad area on the right
  int KP_AREA_W = 3*KP_W + 2*KP_G;
  int KP_AREA_H = 4*KP_H + 3*KP_G;
  ADJ_COL_G = KP_G; ADJ_ROW_G = KP_G;
  ADJ_W = (KP_AREA_W - ADJ_COL_G) / 2;
  ADJ_H = (KP_AREA_H - ADJ_ROW_G) / 2;
  ADJ_ROW1_Y = KP_Y;
  ADJ_ROW2_Y = KP_Y + ADJ_H + ADJ_ROW_G;
  BTN_DN10_X = KP_X;
  BTN_DN1_X  = KP_X + ADJ_W + ADJ_COL_G;
  BTN_UP1_X  = KP_X;
  BTN_UP10_X = KP_X + ADJ_W + ADJ_COL_G;

  C_BG      = g_gfx.color565(0, 0, 0);
  C_BTN     = g_gfx.color565(40, 40, 40);
  C_BTN_TXT = g_gfx.color565(255, 255, 255);
  C_TXT     = g_gfx.color565(180, 220, 255);
  C_OK      = g_gfx.color565(0, 220, 60);
  C_WARN    = g_gfx.color565(240, 80, 80);
  C_WHITE   = g_gfx.color565(255, 255, 255);
  // Diagnostic backdrop selection
  if (g_diag_backdrop_white) {
    C_BASE = C_WHITE;     // full-screen clears go white
    C_BTN  = C_BG;        // keep areas (buttons, clears) black for conflict diagnosis
  } else {
    C_BASE = C_BG;
  }

  draw_main();
  if (!touch_ok) {
    g_gfx.setTextSize(2);
    g_gfx.setTextColor(C_WARN);
    g_gfx.setCursor(20, SCR_H - 120);
    g_gfx.print("Touch init failed");
  }
  // Initialize pulse power core (no output yet)
  g_core_ok = PulsePower_begin();
  if (g_core_ok) {
    // Program initial timing, but do NOT overwrite init status if it fails
    bool upd = PulsePower_update(g_freq, g_duty);
    Serial.print("[ui] core_update="); Serial.println(upd ? "ok" : "fail");
  }
  Serial.print("[ui] touch="); Serial.print(touch_ok ? "ok" : "fail");
  Serial.print(", core="); Serial.println(g_core_ok ? "ok" : "fail");
}

void loop() {
  GDTpoint_t pts[GT911_MAX_CONTACTS];
  uint8_t n = g_touch.getTouchPoints(pts);
  static bool touch_down = false;
  static uint32_t next_allowed_ms = 0;
  uint32_t now_ms = millis();
  // (swipe removed)
  if (n > 0 && !touch_down && now_ms >= next_allowed_ms) {
    touch_down = true;
    uint16_t rr_x, rr_y; rotated_raw(pts[0].x, pts[0].y, rr_x, rr_y);
    int mx, my; map_calibrated(rr_x, rr_y, mx, my);
    // Track press start for tap hit-testing (swipe removed)
    g_press_x = mx; g_press_y = my;
    if (g_screen == SCREEN_MAIN && in_rect(mx, my, BTN_PARAM_X - 10, BTN_PARAM_Y - 10, BTN_PARAM_W + 20, BTN_PARAM_H + 20)) {
      // Press feedback
      g_gfx.fillRect(BTN_PARAM_X, BTN_PARAM_Y, BTN_PARAM_W, BTN_PARAM_H, g_gfx.color565(60,60,60));
      g_gfx.drawRect(BTN_PARAM_X, BTN_PARAM_Y, BTN_PARAM_W, BTN_PARAM_H, C_TXT);
      draw_centered_in_rect(BTN_PARAM_X, BTN_PARAM_Y, BTN_PARAM_W, BTN_PARAM_H, "Parameters", C_BTN_TXT);
      delay(60);
      // Enter parameters screen
      g_screen = SCREEN_PARAMS;
      // Seed edit boxes: freq in kHz with trimmed decimals; duty as integer
      // Seed edit boxes: freq with trimmed decimals; duty as integer
      if (g_freq >= 1000000.0f) { g_freq_unit = UNIT_MHZ; g_freq_khz_str = String(g_freq/1000000.0f, 3); }
      else if (g_freq >= 1000.0f) { g_freq_unit = UNIT_KHZ; g_freq_khz_str = String(g_freq/1000.0f, 3); }
      else { g_freq_unit = UNIT_HZ; g_freq_khz_str = String(g_freq, 3); }
      while (g_freq_khz_str.endsWith("0")) g_freq_khz_str.remove(g_freq_khz_str.length()-1);
      if (g_freq_khz_str.endsWith(".")) g_freq_khz_str.remove(g_freq_khz_str.length()-1);
      g_duty_str = String((int)g_duty);
      g_field = FIELD_FREQ;
      draw_params();
    }
    else if (g_screen == SCREEN_MAIN && in_rect(mx, my, BTN_MENU_X - 10, BTN_MENU_Y - 10, BTN_MENU_W + 20, BTN_MENU_H + 20)) {
      // Menu pressed
      g_gfx.fillRect(BTN_MENU_X, BTN_MENU_Y, BTN_MENU_W, BTN_MENU_H, g_gfx.color565(60,60,60));
      g_gfx.drawRect(BTN_MENU_X, BTN_MENU_Y, BTN_MENU_W, BTN_MENU_H, C_TXT);
      draw_centered_in_rect(BTN_MENU_X, BTN_MENU_Y, BTN_MENU_W, BTN_MENU_H, "Menu", C_BTN_TXT);
      delay(60);
      g_screen = SCREEN_MENU;
      draw_menu();
    }
    else if (g_screen == SCREEN_MAIN && in_rect(mx, my, BTN_START_X - 10, BTN_START_Y - 10, BTN_W + 20, BTN_H + 20)) {
      // Press feedback on START/STOP toggle
      const char* lbl = g_running ? "STOP" : "START";
      g_gfx.fillRect(BTN_START_X, BTN_START_Y, BTN_W, BTN_H, g_gfx.color565(60,60,60));
      g_gfx.drawRect(BTN_START_X, BTN_START_Y, BTN_W, BTN_H, C_TXT);
      draw_centered_in_rect(BTN_START_X, BTN_START_Y, BTN_W, BTN_H, lbl, C_BTN_TXT);
      delay(60);
      // Single toggle button: START when off, STOP when on
      if (!g_running) {
        if (g_core_ok) {
          // Ensure latest requested values are applied before start
          PulsePower_update(g_freq, g_duty);
          if (PulsePower_start()) {
            g_running = true;
            Serial.println("[ui] toggle -> START (core)");
          }
        } else {
          g_running = true; // UI-only fallback
          Serial.println("[ui] toggle -> START (ui-only)");
        }
      } else {
#if STOP_TAP_DIAG
        Serial.println("[ui] STOP tap detected (diag only)");
#else
        if (g_core_ok) {
          PulsePower_stop();
          Serial.println("[ui] toggle -> STOP (core)");
        }
        g_running = false;
        if (!g_core_ok) Serial.println("[ui] toggle -> STOP (ui-only)");
#endif
      }
      draw_main();
    }
    // Main screen selection and live adjust
    else if (g_screen == SCREEN_MAIN) {
      // +/- buttons geometry must match draw_main_adjust_buttons()
      int bw = BTN_W, bh = BTN_H; int gap = 12; int plus_x = SCR_W - 20 - bw; int minus_x = plus_x - gap - bw; int y = 110;
      const int PAD = 10;
      // Selection hitboxes limited to left text area only (avoid overlapping +/- buttons)
      int sel_w = minus_x - 20; if (sel_w < 0) sel_w = 0;
      if (in_rect(mx, my, 10, 100, sel_w, 50)) { g_main_sel = MAIN_SEL_FREQ; draw_freq_line(); draw_duty_line(); }
      else if (in_rect(mx, my, 10, 160, sel_w, 50)) { g_main_sel = MAIN_SEL_DUTY; draw_freq_line(); draw_duty_line(); }
      else if (in_rect(mx, my, minus_x - PAD, y - PAD, bw + 2*PAD, bh + 2*PAD)) {
        // Press feedback for '-'
        g_gfx.fillRect(minus_x, y, bw, bh, g_gfx.color565(60,60,60));
        g_gfx.drawRect(minus_x, y, bw, bh, C_TXT);
        draw_big_symbol(minus_x, y, bw, bh, "-", C_BTN_TXT);
        delay(40);
        if (g_main_sel==MAIN_SEL_FREQ) {
          float step = freq_step_for_unit();
          float nf = g_freq - step;
          if (nf < FREQ_MIN_HZ) nf = FREQ_MIN_HZ;
          // snap to grid based on step
          nf = roundf(nf / step) * step;
          if (nf < FREQ_MIN_HZ) nf = FREQ_MIN_HZ;
          g_freq = nf;
        } else {
          int nd = (int)g_duty - 1; if (nd < 1) nd = 1; g_duty = (float)nd;
        }
        if (g_core_ok) PulsePower_update(g_freq, g_duty);
        if (g_main_sel==MAIN_SEL_FREQ) draw_freq_line(); else draw_duty_line();
        // restore +/- buttons
        draw_main_adjust_buttons();
      } else if (in_rect(mx, my, plus_x - PAD, y - PAD, bw + 2*PAD, bh + 2*PAD)) {
        // Press feedback for '+'
        g_gfx.fillRect(plus_x, y, bw, bh, g_gfx.color565(60,60,60));
        g_gfx.drawRect(plus_x, y, bw, bh, C_TXT);
        draw_big_symbol(plus_x, y, bw, bh, "+", C_BTN_TXT);
        delay(40);
        if (g_main_sel==MAIN_SEL_FREQ) {
          float step = freq_step_for_unit();
          float nf = g_freq + step;
          if (nf > FREQ_MAX_HZ) nf = FREQ_MAX_HZ;
          // snap to grid based on step
          nf = roundf(nf / step) * step;
          if (nf > FREQ_MAX_HZ) nf = FREQ_MAX_HZ;
          g_freq = nf;
        } else {
          int nd = (int)g_duty + 1; if (nd > 99) nd = 99; g_duty = (float)nd;
        }
        if (g_core_ok) PulsePower_update(g_freq, g_duty);
        if (g_main_sel==MAIN_SEL_FREQ) draw_freq_line(); else draw_duty_line();
        // restore +/- buttons
        draw_main_adjust_buttons();
      }
    }
    else if (g_screen == SCREEN_MENU) {
      // Menu selections
      int MW = 300, MH = 120; int MX1=40, MY1=120; int MX2=SCR_W-40-MW, MY2=120; const int PAD=10;
      if (in_rect(mx, my, MX1 - PAD, MY1 - PAD, MW + 2*PAD, MH + 2*PAD)) {
        // Press feedback
        g_gfx.fillRect(MX1, MY1, MW, MH, g_gfx.color565(60,60,60));
        g_gfx.drawRect(MX1, MY1, MW, MH, C_TXT);
        draw_centered_in_rect(MX1, MY1, MW, MH, "PWM Output", C_BTN_TXT);
        delay(60);
        g_screen = SCREEN_MAIN; draw_main();
      }
      else if (in_rect(mx, my, MX2 - PAD, MY2 - PAD, MW + 2*PAD, MH + 2*PAD)) {
        // Press feedback
        g_gfx.fillRect(MX2, MY2, MW, MH, g_gfx.color565(60,60,60));
        g_gfx.drawRect(MX2, MY2, MW, MH, C_TXT);
        draw_centered_in_rect(MX2, MY2, MW, MH, "Function Generator", C_BTN_TXT);
        delay(60);
        g_screen = SCREEN_FUNCGEN; draw_funcgen();
      }
    } else if (g_screen == SCREEN_FUNCGEN) {
      // Touch handling for function generator
      const int PAD=10; const int RADIO_R=10; const int LABEL_H=22; int GAP=18;
      const int LEFT_PAD=12; const int RIGHT_PAD=12; const int RS=12; const int RADIO_DIAM=2*RADIO_R;
      const int COL_X0 = BTN_PARAM_X; const int COL_X1 = BTN_PARAM_X + BTN_PARAM_W;
      int WH = 60;
      // Radio tangent to left edge inside the right column; preview fills to the right
      int radio_cx = COL_X0 + LEFT_PAD + RADIO_R;
      int WX0 = radio_cx + RADIO_R + RS;
      int WW  = COL_X1 - RIGHT_PAD - WX0;
      if (WW < 100) { WW = 100; WX0 = COL_X1 - RIGHT_PAD - WW; int min_WX0 = COL_X0 + LEFT_PAD + RADIO_DIAM + RS; if (WX0 < min_WX0) WX0 = min_WX0; }
      int max_bottom = BTN_PARAM_Y - 12; int CH = WH + LABEL_H;
      int WY2 = max_bottom - CH; int WY1 = WY2 - GAP - CH; int WY0 = WY1 - GAP - CH;
      if (WY0 < 80) { int shift = 80 - WY0; WY0 += shift; WY1 += shift; WY2 += shift; if (GAP > 10) GAP = 10; }
      // Wave selects (hit preview or radio)
      if (in_rect(mx,my, WX0-PAD, WY0-PAD, WW+2*PAD, WH+2*PAD) || in_rect(mx,my, radio_cx-15, WY0+WH/2-15, 30,30)) { g_fg_wave = FG_SINE; draw_funcgen_right_stack_only(); draw_funcgen_left_params_only(); }
      else if (in_rect(mx,my, WX0-PAD, WY1-PAD, WW+2*PAD, WH+2*PAD) || in_rect(mx,my, radio_cx-15, WY1+WH/2-15, 30,30)) { g_fg_wave = FG_TRI; draw_funcgen_right_stack_only(); draw_funcgen_left_params_only(); }
      else if (in_rect(mx,my, WX0-PAD, WY2-PAD, WW+2*PAD, WH+2*PAD) || in_rect(mx,my, radio_cx-15, WY2+WH/2-15, 30,30)) { g_fg_wave = FG_SAW; draw_funcgen_right_stack_only(); draw_funcgen_left_params_only(); }
      else {
        // Parameters area on left
        int PX = 30, PY = 100;
        // +/- buttons next to each value (use bigger geometry)
        auto hitPlus  = [&](int yRow){ int bw=FG_STEP_W,bh=(FG_ROW_H-FG_STEP_VSHRINK); if(bh<20) bh=20; int yBtn = yRow + FG_STEP_YSHIFT; if(yBtn<0) yBtn=0; int x = PX + FG_STEP_MX + FG_STEP_W + FG_STEP_G; return in_rect(mx,my,x,yBtn,bw,bh); };
        auto hitMinus = [&](int yRow){ int bw=FG_STEP_W,bh=(FG_ROW_H-FG_STEP_VSHRINK); if(bh<20) bh=20; int yBtn = yRow + FG_STEP_YSHIFT; if(yBtn<0) yBtn=0; int x = PX + FG_STEP_MX; return in_rect(mx,my,x,yBtn,bw,bh); };
        // Frequency +/- (magnitude step derived from current FG frequency)
        if (hitMinus(PY)) {
          float step = freq_step_for_value(g_fg_freq);
          // Soften boundary when just above 1 kHz or 1 MHz to avoid large jumps
          if (step == 1000.0f && g_fg_freq <= 1001.0f) step = 1.0f;
          if (step == 1000000.0f && g_fg_freq <= 1000000.0f + 1000.0f) step = 1000.0f;
          float nf = g_fg_freq - step;
          // Snap to grid of the (possibly softened) step and clamp
          nf = floorf(nf / step) * step;
          if (nf < 1.0f) nf = 1.0f;
          g_fg_freq = nf;
          draw_funcgen_left_params_only();
        }
        else if (hitPlus(PY)) {
          float step = freq_step_for_value(g_fg_freq);
          float nf = g_fg_freq + step;
          // Snap up to grid and clamp to max
          nf = ceilf(nf / step) * step;
          if (nf > 5000000.0f) nf = 5000000.0f;
          g_fg_freq = nf;
          draw_funcgen_left_params_only();
        }
        else if (g_fg_wave != FG_SAW) {
          // Amplitude +/-
          if (hitMinus(PY+90)) { g_fg_amp -= 1; if (g_fg_amp < 0) g_fg_amp = 0; draw_funcgen_left_params_only(); }
          else if (hitPlus(PY+90)) { g_fg_amp += 1; if (g_fg_amp > 100) g_fg_amp = 100; draw_funcgen_left_params_only(); }
        } else {
          if (hitMinus(PY+90)) { g_fg_rise -= 1; if (g_fg_rise < 0) g_fg_rise = 0; draw_funcgen_left_params_only(); }
          else if (hitPlus(PY+90)) { g_fg_rise += 1; if (g_fg_rise > 100) g_fg_rise = 100; draw_funcgen_left_params_only(); }
          else if (hitMinus(PY+180)) { g_fg_fall -= 1; if (g_fg_fall < 0) g_fg_fall = 0; draw_funcgen_left_params_only(); }
          else if (hitPlus(PY+180)) { g_fg_fall += 1; if (g_fg_fall > 100) g_fg_fall = 100; draw_funcgen_left_params_only(); }
        }
        // (Routing removed from FG main; lives in FG Parameters screen)
        // Bottom controls: START/STOP, Menu, Parameters
        const int PADB=10;
        if (in_rect(mx,my, BTN_START_X-PADB, BTN_START_Y-PADB, BTN_W+2*PADB, BTN_H+2*PADB)) {
          // feedback
          g_gfx.fillRect(BTN_START_X, BTN_START_Y, BTN_W, BTN_H, g_gfx.color565(60,60,60));
          g_gfx.drawRect(BTN_START_X, BTN_START_Y, BTN_W, BTN_H, C_TXT);
          draw_centered_in_rect(BTN_START_X, BTN_START_Y, BTN_W, BTN_H, g_fg_running?"STOP":"START", C_BTN_TXT);
          delay(60);
          // toggle (UI only)
          g_fg_running = !g_fg_running; draw_funcgen_start_only();
        } else if (in_rect(mx,my, BTN_MENU_X-PADB, BTN_MENU_Y-PADB, BTN_MENU_W+2*PADB, BTN_MENU_H+2*PADB)) {
          // feedback
          g_gfx.fillRect(BTN_MENU_X, BTN_MENU_Y, BTN_MENU_W, BTN_MENU_H, g_gfx.color565(60,60,60));
          g_gfx.drawRect(BTN_MENU_X, BTN_MENU_Y, BTN_MENU_W, BTN_MENU_H, C_TXT);
          draw_centered_in_rect(BTN_MENU_X, BTN_MENU_Y, BTN_MENU_W, BTN_MENU_H, "Menu", C_BTN_TXT);
          delay(60);
          g_screen = SCREEN_MENU; draw_menu();
        }
      }
    }
    
    else if (g_screen == SCREEN_PARAMS) {
      // Input box selection
      if (in_rect(mx, my, IB_FREQ_X, IB_FREQ_Y, IB_W, IB_H)) { g_field = FIELD_FREQ; draw_params(); }
      else if (in_rect(mx, my, IB_DUTY_X, IB_DUTY_Y, IB_W, IB_H)) { g_field = FIELD_DUTY; draw_params(); }
      // Keypad or adjust handling
      if (g_field == FIELD_FREQ) {
        bool key_handled = false;
        for (int r=0;r<4 && !key_handled;r++){
          for (int c=0;c<3 && !key_handled;c++){
            int x = KP_X + c*(KP_W+KP_G);
            int y = KP_Y + r*(KP_H+KP_G);
            if (in_rect(mx, my, x, y, KP_W, KP_H)){
              String key;
              if (r<3) key = String(char('1'+(r*3+c)));
              else if (c==0) key = "."; else if (c==1) key = "0"; else key = "BKSP";
              String& target = g_freq_khz_str;
              if (key == "BKSP") { if (target.length()>0) target.remove(target.length()-1); }
              else if (key == ".") { bool hasDot=false; for(size_t j=0;j<target.length();++j){ if(target[j]=='.'){ hasDot=true; break; } } if (!hasDot) target += "."; }
              else { target += key; }
              // Only redraw the frequency input box, not the entire screen
              redraw_params_freq_box_only();
              key_handled = true;
            }
          }
        }
        // Unit buttons
        if (in_rect(mx, my, BTN_UNIT_HZ_X, UNIT_Y, UNIT_W, UNIT_H)) { g_freq_unit = UNIT_HZ; draw_params(); }
        else if (in_rect(mx, my, BTN_UNIT_KHZ_X, UNIT_Y, UNIT_W, UNIT_H)) { g_freq_unit = UNIT_KHZ; draw_params(); }
        else if (in_rect(mx, my, BTN_UNIT_MHZ_X, UNIT_Y, UNIT_W, UNIT_H)) { g_freq_unit = UNIT_MHZ; draw_params(); }
      } else {
        // Duty adjust buttons (top-left "-1%", top-right "+1%")
        if (in_rect(mx, my, BTN_DN10_X, ADJ_ROW1_Y, ADJ_W, ADJ_H)) { int v=g_duty_str.toInt(); v-=1;  if(v<1)v=1;  g_duty_str=String(v); draw_params(); }
        else if (in_rect(mx, my, BTN_DN1_X, ADJ_ROW1_Y, ADJ_W, ADJ_H)) { int v=g_duty_str.toInt(); v+=1;  if(v>99)v=99; g_duty_str=String(v); draw_params(); }
        else if (in_rect(mx, my, BTN_UP1_X, ADJ_ROW2_Y, ADJ_W, ADJ_H))   { int v=g_duty_str.toInt(); v-=10; if(v<1)v=1;  g_duty_str=String(v); draw_params(); }
        else if (in_rect(mx, my, BTN_UP10_X, ADJ_ROW2_Y, ADJ_W, ADJ_H)) { int v=g_duty_str.toInt(); v+=10; if(v>99)v=99; g_duty_str=String(v); draw_params(); }
      }
      // Apply / Cancel (with slightly expanded hitbox for easier taps)
      const int PAD = 10;
      if (in_rect(mx, my, BTN_APPLY_X - PAD, BTN_APPLY_Y - PAD, BTN_APPLY_W + 2*PAD, BTN_APPLY_H + 2*PAD)){
        // visual press feedback
        g_gfx.fillRect(BTN_APPLY_X, BTN_APPLY_Y, BTN_APPLY_W, BTN_APPLY_H, g_gfx.color565(60,60,60));
        g_gfx.drawRect(BTN_APPLY_X, BTN_APPLY_Y, BTN_APPLY_W, BTN_APPLY_H, C_TXT);
        draw_centered_in_rect(BTN_APPLY_X, BTN_APPLY_Y, BTN_APPLY_W, BTN_APPLY_H, "Apply", C_BTN_TXT);
        delay(60);
        // Parse values
        float fval = g_freq_khz_str.toFloat();
        int duty = g_duty_str.toInt();
        if (fval <= 0) {
          fval = (g_freq_unit==UNIT_HZ? g_freq : (g_freq_unit==UNIT_KHZ? g_freq/1000.0f : g_freq/1000000.0f));
        }
        if (duty < 1) duty = (int)g_duty;
        float newf = (g_freq_unit==UNIT_HZ? fval : (g_freq_unit==UNIT_KHZ? fval*1000.0f : fval*1000000.0f));
        if (newf < FREQ_MIN_HZ) newf = FREQ_MIN_HZ;
        if (newf > FREQ_MAX_HZ) newf = FREQ_MAX_HZ;
        int newd = duty; if (newd < 1) newd = 1; if (newd > 99) newd = 99;
        g_freq = newf; g_duty = (float)newd;
        if (g_core_ok) { PulsePower_update(g_freq, g_duty); }
        g_screen = SCREEN_MAIN;
        draw_main();
      } else if (in_rect(mx, my, BTN_CANCEL_X - PAD, BTN_CANCEL_Y - PAD, BTN_CANCEL_W + 2*PAD, BTN_CANCEL_H + 2*PAD)){
        // visual press feedback
        g_gfx.fillRect(BTN_CANCEL_X, BTN_CANCEL_Y, BTN_CANCEL_W, BTN_CANCEL_H, g_gfx.color565(60,60,60));
        g_gfx.drawRect(BTN_CANCEL_X, BTN_CANCEL_Y, BTN_CANCEL_W, BTN_CANCEL_H, C_TXT);
        draw_centered_in_rect(BTN_CANCEL_X, BTN_CANCEL_Y, BTN_CANCEL_W, BTN_CANCEL_H, "Cancel", C_BTN_TXT);
        delay(60);
        g_screen = SCREEN_MAIN;
        draw_main();
      }
      }
      // Refractory period to avoid repeated triggers from brief releases/noise
      next_allowed_ms = now_ms + 180;
  } else if (n == 0) {
    if (touch_down) {
      // Treat as tap; use press start coordinates for hit detection
      int sx = g_press_x, sy = g_press_y;
      const int PADB = 10;
      if (g_screen == SCREEN_FUNCGEN) {
        if (in_rect(sx, sy, BTN_PARAM_X-PADB, BTN_PARAM_Y-PADB, BTN_PARAM_W+2*PADB, BTN_PARAM_H+2*PADB)) {
          g_gfx.fillRect(BTN_PARAM_X, BTN_PARAM_Y, BTN_PARAM_W, BTN_PARAM_H, g_gfx.color565(60,60,60));
          g_gfx.drawRect(BTN_PARAM_X, BTN_PARAM_Y, BTN_PARAM_W, BTN_PARAM_H, C_TXT);
          draw_centered_in_rect(BTN_PARAM_X, BTN_PARAM_Y, BTN_PARAM_W, BTN_PARAM_H, "Parameters", C_BTN_TXT);
          delay(60);
          g_screen = SCREEN_FG_PARAMS; draw_fg_params_screen();
          next_allowed_ms = now_ms + 180;
        }
      } else if (g_screen == SCREEN_FG_PARAMS) {
        // Hit-testing for routing buttons and Back
        int PX = 30, RY = 120, RW = 220, RH = 60, GAP = 20;
        // DAC1
        if (in_rect(sx, sy, PX-PADB, RY-PADB, RW+2*PADB, RH+2*PADB)) {
          g_fg_out = FG_DAC1;
          draw_fg_params_screen();
          next_allowed_ms = now_ms + 150;
        }
        // DAC2
        else if (in_rect(sx, sy, PX-PADB, RY+RH+GAP-PADB, RW+2*PADB, RH+2*PADB)) {
          g_fg_out = FG_DAC2;
          draw_fg_params_screen();
          next_allowed_ms = now_ms + 150;
        }
        // Both
        else if (in_rect(sx, sy, PX-PADB, RY+2*(RH+GAP)-PADB, RW+2*PADB, RH+2*PADB)) {
          g_fg_out = FG_BOTH;
          draw_fg_params_screen();
          next_allowed_ms = now_ms + 150;
        }
        // Back
        else if (in_rect(sx, sy, BTN_PARAM_X-PADB, BTN_PARAM_Y-PADB, BTN_PARAM_W+2*PADB, BTN_PARAM_H+2*PADB)) {
          g_gfx.fillRect(BTN_PARAM_X, BTN_PARAM_Y, BTN_PARAM_W, BTN_PARAM_H, g_gfx.color565(60,60,60));
          g_gfx.drawRect(BTN_PARAM_X, BTN_PARAM_Y, BTN_PARAM_W, BTN_PARAM_H, C_TXT);
          draw_centered_in_rect(BTN_PARAM_X, BTN_PARAM_Y, BTN_PARAM_W, BTN_PARAM_H, "Back", C_BTN_TXT);
          delay(60);
          g_screen = SCREEN_FUNCGEN; draw_funcgen();
          next_allowed_ms = now_ms + 180;
        }
      }
      touch_down = false;
    }
    static uint32_t last = 0;
    if (millis() - last > 500) {
      last = millis();
      if (g_screen == SCREEN_MAIN) draw_values();
      // Do not auto-redraw Function Generator; only redraw on interaction to avoid flicker
    }
    delay(10);
  }
}


    

