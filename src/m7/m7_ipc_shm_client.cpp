// M7-side PulsePower wrapper using shared memory IPC
#include <Arduino.h>
#include "public/PulsePowerCore.h"
#include "shared/ipc_shared.h"


#ifdef CORE_CM7
extern "C" {
#include "stm32h7xx_hal.h"
#include "stm32h7xx_hal_hsem.h"
}

static bool s_inited = false;
static float s_freq = 200000.0f;
static float s_duty = 50.0f;
static bool  s_run  = false;

static void mpu_config_d2_nocache() {
  // Mark D2 SRAM3 (0x30040000, 32KB) non-cacheable to avoid coherency hassles
  HAL_MPU_Disable();
  MPU_Region_InitTypeDef MPU_InitStruct;
  MPU_InitStruct.Enable = MPU_REGION_ENABLE;
  MPU_InitStruct.BaseAddress = 0x30040000U;
  MPU_InitStruct.Size = MPU_REGION_SIZE_32KB;
  MPU_InitStruct.AccessPermission = MPU_REGION_FULL_ACCESS;
  MPU_InitStruct.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;
  MPU_InitStruct.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
  MPU_InitStruct.IsShareable = MPU_ACCESS_NOT_SHAREABLE;
  MPU_InitStruct.Number = MPU_REGION_NUMBER15;
  MPU_InitStruct.TypeExtField = MPU_TEX_LEVEL1;
  MPU_InitStruct.SubRegionDisable = 0x00;
  MPU_InitStruct.DisableExec = MPU_INSTRUCTION_ACCESS_ENABLE;
  HAL_MPU_ConfigRegion(&MPU_InitStruct);
  HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);
}

static void shm_send(uint32_t cmd) {
  ipc_shared_t* sh = ipc_shared();
  if (!s_inited) return;
  uint32_t seq = sh->seq + 1;
  sh->freq_hz  = s_freq;
  sh->duty_pct = s_duty;
  sh->cmd      = cmd;
  sh->seq      = seq;
  __DMB();
  __DSB();
  // Signal M4 via HSEM: perform TAKE then RELEASE to generate a release event (RM0399 §11.3.3, §11.3.5)
  HAL_HSEM_FastTake(IPC_HSEM_ID);
  HAL_HSEM_Release(IPC_HSEM_ID, 0);
  // Diag: one-line snapshot
  Serial.print("[ipc] cmd="); Serial.print((int)cmd);
  Serial.print(" seq="); Serial.print(seq);
  Serial.print(" ack="); Serial.print(sh->ack);
  Serial.print(" tele_seq="); Serial.print(sh->tele_seq);
  Serial.print(" run="); Serial.print(sh->run);
  Serial.print(" hsem_cnt="); Serial.print(sh->hsem_cnt);
  Serial.print(" status=0x"); Serial.print(sh->status, HEX);
  Serial.print(" last_cmd="); Serial.print((int)sh->last_cmd);
  Serial.print(" last_seq_m4="); Serial.println(sh->last_seq_m4);
}

bool PulsePower_begin() {
  // Ensure D2 SRAM3 is non-cacheable
  mpu_config_d2_nocache();
  // Bring up HSEM early and wait for M4
  __HAL_RCC_HSEM_CLK_ENABLE();
  ipc_shared_t* sh = ipc_shared();
  sh->m7_ready = 1; __DMB();
  {
    uint32_t start = millis();
    while (sh->m4_ready == 0 && (millis() - start) < 200) { }
  }
  // Initialize the block
  sh->magic   = IPC_MAGIC;
  sh->seq     = 0;
  sh->ack     = 0;
  sh->cmd     = IPC_CMD_NOP;
  sh->freq_hz = s_freq;
  sh->duty_pct= s_duty;
  sh->status  = 0;
  // Clear telemetry/diag
  sh->eff_freq_hz = 0.0f;
  sh->run         = 0;
  sh->tele_seq    = 0;
  sh->last_cmd    = 0;
  sh->last_seq_m4 = 0;
  sh->hsem_cnt    = 0;
  s_inited = true;
  shm_send(IPC_CMD_BEGIN);
  return true;
}

bool PulsePower_update(float freq_Hz, float duty_pct) {
  if (freq_Hz > 0) s_freq = freq_Hz;
  if (duty_pct > 0) s_duty = duty_pct;
  if (!s_inited) return false;
  shm_send(IPC_CMD_UPDATE);
  return true;
}

bool PulsePower_start() {
  s_run = true;
  if (!s_inited) return false;
  shm_send(IPC_CMD_START);
  return true;
}

bool PulsePower_stop() {
  s_run = false;
  if (!s_inited) return true;
  shm_send(IPC_CMD_STOP);
  return true;
}

float PulsePower_getFreqHz() {
  ipc_shared_t* sh = ipc_shared();
  if (sh->magic == IPC_MAGIC) return sh->eff_freq_hz;
  return s_freq;
}

float PulsePower_getDutyPct() { return s_duty; }
bool  PulsePower_isRunning() {
  ipc_shared_t* sh = ipc_shared();
  if (sh->magic == IPC_MAGIC) return sh->run != 0;
  return s_run;
}

#endif // CORE_CM7
