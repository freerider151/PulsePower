// No-op PulsePowerCore for M7 UI-only runs (avoids HRTIM conflicts)
#include <Arduino.h>
#include "public/PulsePowerCore.h"

static float s_freq_hz = 200000.0f;
static float s_duty_pct = 50.0f;
static bool  s_running = false;

bool  PulsePower_begin() { return true; }
bool  PulsePower_update(float f, float d) {
  if (f > 0) s_freq_hz = f; if (d > 0) s_duty_pct = d; return true;
}
bool  PulsePower_start() { s_running = true; return true; }
bool  PulsePower_stop()  { s_running = false; return true; }
float PulsePower_getFreqHz() { return s_freq_hz; }
float PulsePower_getDutyPct() { return s_duty_pct; }
bool  PulsePower_isRunning() { return s_running; }

