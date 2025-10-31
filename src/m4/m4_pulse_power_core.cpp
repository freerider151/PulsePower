\
/*
  HRTIM_D53_KnownGoodOrder
  Target: Arduino GIGA R1 (STM32H747XI), drive ~10 kHz @ 50% on D53 (PG7 -> HRTIM1 TE2).

  Adjustments:
  - Wake PG7 bank first with normal Arduino pinMode/digitalWrite (some domains stay off otherwise).
  - Explicit init order: GPIO wake -> HRTIM init -> timebase/output config -> start counters/outputs ->
    force PG7 into AF3_HRTIM1 at the very end so core can't steal it back.
*/
#include <Wire.h>
#include <math.h>
#include "mbed.h"

extern "C" {
  #include "stm32h7xx_hal.h"
  #include "stm32h7xx_hal_gpio.h"
  #include "stm32h7xx_hal_rcc.h"
  #include "stm32h7xx_hal_tim.h"
  #include "stm32h7xx_hal_hrtim.h"
}

static const double   F_OUT_HZ  = 100000.0;
static const uint8_t  DUTY_PCT  = 50;

static HRTIM_HandleTypeDef hhrtim1;
static bool hrtim_ready = false;
static bool hrtim_on    = false;

#define HRTIM_CLOCK_OVERRIDE_HZ 240000000UL //Use this to override if your clock is a different freq than typical. Useful for calibrating to some external clock freq.
#define HRTIM_GPIO_PORT GPIOG
#define HRTIM_GPIO_PIN  GPIO_PIN_7
#ifndef GPIO_AF2_HRTIM1
  #ifdef GPIO_AF3_HRTIM1
    #define HRTIM_GPIO_AF    GPIO_AF3_HRTIM1
  #else
    #define HRTIM_GPIO_AF    GPIO_AF2_HRTIM1
  #endif
#else
  #define HRTIM_GPIO_AF      GPIO_AF2_HRTIM1
#endif

#define DUTY_MIN  1    // minimum duty % allowed
#define DUTY_MAX  99   // maximum duty % allowed

static inline uint32_t clampU32(uint32_t v, uint32_t lo, uint32_t hi){ return (v<lo)?lo:((v>hi)?hi:v); }
static inline int      clampInt (int v, int lo, int hi){ return (v<lo)?lo:((v>hi)?hi:v); }
static inline uint8_t  clampU8  (uint8_t v, uint8_t lo, uint8_t hi){ return (v<lo)?lo:((v>hi)?hi:v); }
static String makeSpaces(int n){ String s; if(n<=0) return ""; s.reserve(n); while(n--) s+=' '; return s; }

typedef struct { uint32_t div; uint32_t hal; } presc_opt_t;
static const presc_opt_t H_OPTS[] = {
  {1,  HRTIM_PRESCALERRATIO_DIV1},
#if defined(HRTIM_PRESCALERRATIO_DIV2)
  {2,  HRTIM_PRESCALERRATIO_DIV2},
#endif
#if defined(HRTIM_PRESCALERRATIO_DIV4)
  {4,  HRTIM_PRESCALERRATIO_DIV4},
#endif
#if defined(HRTIM_PRESCALERRATIO_DIV8)
  {8,  HRTIM_PRESCALERRATIO_DIV8},
#endif
#if defined(HRTIM_PRESCALERRATIO_DIV16)
  {16, HRTIM_PRESCALERRATIO_DIV16},
#endif
#if defined(HRTIM_PRESCALERRATIO_DIV32)
  {32, HRTIM_PRESCALERRATIO_DIV32},
#endif
#if defined(HRTIM_PRESCALERRATIO_DIV64)
  {64, HRTIM_PRESCALERRATIO_DIV64},
#endif
#if defined(HRTIM_PRESCALERRATIO_DIV128)
  {128,HRTIM_PRESCALERRATIO_DIV128},
#endif
};
static size_t H_count() { return sizeof(H_OPTS)/sizeof(H_OPTS[0]); }

static uint32_t HRTIM_clock_hz(){
#if (HRTIM_CLOCK_OVERRIDE_HZ > 0)
  return (uint32_t)HRTIM_CLOCK_OVERRIDE_HZ;
#else
  #if defined(HAL_RCC_MODULE_ENABLED) && defined(RCC_PERIPHCLK_HRTIM1)
    uint32_t f = HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_HRTIM1);
    if (f > 0) return f;
  #endif
  return 240000000UL;
#endif
};

#define HRTIM_TIMER_INDEX     HRTIM_TIMERINDEX_TIMER_E
#define HRTIM_OUTPUT_MASK     HRTIM_OUTPUT_TE2
#ifndef HRTIM_TIMERID_TIMER_E
  #define HRTIM_TIMERID_TIMER_E  (1UL << HRTIM_TIMERINDEX_TIMER_E)
#endif
#define HRTIM_TIMER_ID        HRTIM_TIMERID_TIMER_E

static void HRTIM_GPIO_Init(){
  __HAL_RCC_GPIOG_CLK_ENABLE();
  GPIO_InitTypeDef gi = {0};
  gi.Pin       = HRTIM_GPIO_PIN;
  gi.Mode      = GPIO_MODE_AF_PP;
  gi.Pull      = GPIO_NOPULL;
  gi.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
  gi.Alternate = HRTIM_GPIO_AF;
  HAL_GPIO_Init(HRTIM_GPIO_PORT, &gi);
}

static bool HRTIM_InitAll(){
  __HAL_RCC_HRTIM1_CLK_ENABLE();
  hhrtim1.Instance = HRTIM1;
  if (HAL_HRTIM_Init(&hhrtim1) != HAL_OK) return false;

  HRTIM_TimeBaseCfgTypeDef tb = {0};
  tb.Period            = 1000 - 1;         // placeholder (N-1)
  tb.RepetitionCounter = 0;
  tb.PrescalerRatio    = H_OPTS[0].hal;    // prescaler finalized in Apply()
  tb.Mode              = HRTIM_MODE_CONTINUOUS;
  if (HAL_HRTIM_TimeBaseConfig(&hhrtim1, HRTIM_TIMER_INDEX, &tb) != HAL_OK) return false;

  HRTIM_OutputCfgTypeDef oc = {0};
  oc.Polarity                 = HRTIM_OUTPUTPOLARITY_HIGH;
  oc.SetSource                = HRTIM_OUTPUTSET_TIMPER;    // set at period start (CNT=0)
  oc.ResetSource              = HRTIM_OUTPUTRESET_TIMCMP1; // reset at compare1 (CNT=CMP1)
  oc.IdleMode                 = HRTIM_OUTPUTIDLEMODE_NONE;
  oc.IdleLevel                = HRTIM_OUTPUTIDLELEVEL_INACTIVE;
  oc.FaultLevel               = HRTIM_OUTPUTFAULTLEVEL_NONE;
  oc.ChopperModeEnable        = HRTIM_OUTPUTCHOPPERMODE_DISABLED;
  oc.BurstModeEntryDelayed    = HRTIM_OUTPUTBURSTMODEENTRY_REGULAR;
  if (HAL_HRTIM_WaveformOutputConfig(&hhrtim1, HRTIM_TIMER_INDEX, HRTIM_OUTPUT_MASK, &oc) != HAL_OK) return false;

  // Do NOT start counters here; start them when we first enable the output
  hrtim_ready = true;
  return true;
}

static inline uint8_t HRTIM_choose_presc(double f_hz, uint32_t f_clk, uint32_t& period_ticks){
  const size_t N = H_count();
  for (uint8_t i=0; i<N; ++i){
    double ticks = (double)f_clk / ((double)H_OPTS[i].div * f_hz);
    if (ticks < 3.0 || ticks > 65535.0) continue;
    uint32_t t = (uint32_t) llround(ticks);
    if (t < 3) t = 3; if (t > 65535) t = 65535;
    period_ticks = t; return i;
  }
  if (N){
    double ticks0 = (double)f_clk / ((double)H_OPTS[0].div * f_hz);
    double ticksN = (double)f_clk / ((double)H_OPTS[N-1].div * f_hz);
    if (ticks0 < 3.0){ period_ticks = 3; return 0; }
    period_ticks = 65535; return (uint8_t)(N-1);
  }
  period_ticks = 3; return 0;
}

static double HRTIM_program(double f_req_hz, uint8_t dutyPct){
  if (!hrtim_ready) return 0.0;
  dutyPct = clampU8(dutyPct, DUTY_MIN, DUTY_MAX);
  const uint32_t f_clk = HRTIM_clock_hz();

  uint32_t ticks=0; uint8_t pi = HRTIM_choose_presc(f_req_hz, f_clk, ticks);
  const presc_opt_t& P = H_OPTS[pi];

  // Program time base (Period = N-1)
  HRTIM_TimeBaseCfgTypeDef tb = {0};
  tb.Period            = ticks - 1;
  tb.RepetitionCounter = 0;
  tb.PrescalerRatio    = P.hal;
  tb.Mode              = HRTIM_MODE_CONTINUOUS;
  if (HAL_HRTIM_TimeBaseConfig(&hhrtim1, HRTIM_TIMER_INDEX, &tb) != HAL_OK) return 0.0;

  // Duty via CMP1 (Set@PER → high at CNT=0; Reset@CMP1 → low at CNT=CMP1)
  // Therefore: high_time_counts = CMP1
  uint32_t cmp = (uint32_t)(((uint64_t)ticks * (uint64_t)dutyPct) / 100ULL);
  if (cmp == 0) cmp = 1;
  if (cmp >= ticks) cmp = ticks - 1;

  HRTIM_CompareCfgTypeDef cc = {0};
  cc.CompareValue = cmp;
  if (HAL_HRTIM_WaveformCompareConfig(&hhrtim1, HRTIM_TIMER_INDEX, HRTIM_COMPAREUNIT_1, &cc) != HAL_OK) return 0.0;

  // Do not start outputs/counters here; only program timing.
  
  return (double)f_clk / ((double)P.div * (double)ticks);
}

static void HRTIM_stop(){
  if (!hrtim_ready) return;
  // Try to stop outputs and counters regardless of software state
  HAL_StatusTypeDef s1 = HAL_HRTIM_WaveformOutputStop(&hhrtim1, HRTIM_OUTPUT_MASK);
  HAL_StatusTypeDef s2 = HAL_HRTIM_WaveformCounterStop(&hhrtim1, HRTIM_TIMER_ID);
  hrtim_on = false;
}

// ---------------- Public API (see include/PulsePowerCore.h) ----------------
#include "public/PulsePowerCore.h"

static double s_freq_req_hz = 200000.0;
static double s_freq_eff_hz = 0.0;
static uint8_t s_duty_req_pct = 50; // 1..99

bool PulsePower_begin() {
  HRTIM_GPIO_Init();
  return HRTIM_InitAll();
}

bool PulsePower_update(float freq_Hz, float duty_pct) {
  if (!hrtim_ready) return false;
  // Cache requests
  s_freq_req_hz   = (freq_Hz > 0.0f) ? freq_Hz : s_freq_req_hz;
  uint8_t duty    = clampU8((uint8_t)lroundf(duty_pct), DUTY_MIN, DUTY_MAX);
  s_duty_req_pct  = duty;

  double f_eff = HRTIM_program(s_freq_req_hz, s_duty_req_pct);
  if (f_eff <= 0.0) return false;
  s_freq_eff_hz = f_eff;
  return true;
}

bool PulsePower_start() {
  if (!hrtim_ready) return false;
  if (hrtim_on) return true;
  // Ensure GPIO is configured to AF in case it was released on stop
  HRTIM_GPIO_Init();
  // Program timing before starting
  double f_eff = HRTIM_program(s_freq_req_hz, s_duty_req_pct);
  if (f_eff <= 0.0) return false;
  // Start counter first, then enable output
  if (HAL_HRTIM_WaveformCounterStart(&hhrtim1, HRTIM_TIMER_ID) != HAL_OK) return false;
  if (HAL_HRTIM_WaveformOutputStart(&hhrtim1, HRTIM_OUTPUT_MASK) != HAL_OK) return false;
  hrtim_on = true;
  s_freq_eff_hz = f_eff;
  return true;
}

bool PulsePower_stop() {
  if (!hrtim_ready) return true;
  HRTIM_stop();
  // Release PG7 to input (high-Z) per project rules
  GPIO_InitTypeDef gi = {0};
  gi.Pin  = HRTIM_GPIO_PIN;
  gi.Mode = GPIO_MODE_INPUT;
  gi.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(HRTIM_GPIO_PORT, &gi);
  return true;
}

float PulsePower_getFreqHz() {
  return (float)s_freq_eff_hz; 
}
float PulsePower_getDutyPct() { 
  return (float)s_duty_req_pct; 
}
bool  PulsePower_isRunning() { 
  return hrtim_on; 
}