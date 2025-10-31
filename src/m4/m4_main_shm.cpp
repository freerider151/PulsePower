// M4-side polling IPC: consume commands from shared memory and drive PulsePower
#include <Arduino.h>
#include "public/PulsePowerCore.h"
#include "shared/ipc_shared.h"

extern "C" {
#include "stm32h7xx_hal.h"
#include "stm32h7xx_hal_hsem.h"
}

static float g_freq = 200000.0f;
static float g_duty = 50.0f;
static bool  g_run  = false;
static volatile bool g_cmd_irq = false;


static void IPC_M4_Init(void) {
  __HAL_RCC_HSEM_CLK_ENABLE();
  // Clear any stale HSEM flags then enable notification for our semaphore (RM0399 HSEM init)
#ifdef __HAL_HSEM_CLEAR_FLAG
  __HAL_HSEM_CLEAR_FLAG(IPC_HSEM_MASK);
#endif
  HAL_HSEM_ActivateNotification(IPC_HSEM_MASK);
  HAL_NVIC_SetPriority(HSEM2_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(HSEM2_IRQn);
  // Mark ready and ensure visibility
  ipc_shared_t* sh = ipc_shared();
  sh->m4_ready = 1;
  __DMB();
}

static void apply_update() {
  PulsePower_update(g_freq, g_duty);
}

void setup() {
  // Optional: Serial
  // Serial.begin(115200);
  // while (!Serial && millis() < 1000) {}

  // Ensure D2 SRAM3 is non-cacheable on M4 as well
  {
    HAL_MPU_Disable();
    MPU_Region_InitTypeDef MPU_InitStruct;
    MPU_InitStruct.Enable = MPU_REGION_ENABLE;
    MPU_InitStruct.BaseAddress = 0x30040000U;
    MPU_InitStruct.Size = MPU_REGION_SIZE_32KB;
    MPU_InitStruct.AccessPermission = MPU_REGION_FULL_ACCESS;
    MPU_InitStruct.IsBufferable = MPU_ACCESS_NOT_BUFFERABLE;
    MPU_InitStruct.IsCacheable = MPU_ACCESS_NOT_CACHEABLE;
    MPU_InitStruct.IsShareable = MPU_ACCESS_NOT_SHAREABLE;
    // Cortex-M4 supports 8 regions (0..7). Pick a safe slot.
    MPU_InitStruct.Number = MPU_REGION_NUMBER1;
    MPU_InitStruct.TypeExtField = MPU_TEX_LEVEL1;
    MPU_InitStruct.SubRegionDisable = 0x00;
    MPU_InitStruct.DisableExec = MPU_INSTRUCTION_ACCESS_ENABLE;
    HAL_MPU_ConfigRegion(&MPU_InitStruct);
    HAL_MPU_Enable(MPU_PRIVILEGED_DEFAULT);
  }

  // Initialize IPC/HSEM early
  IPC_M4_Init();

  // Prepare engine but do not start
  PulsePower_begin();
  apply_update();
  // Diag: mark alive
  ipc_shared_t* sh = ipc_shared();
  sh->status = 0xBEEF0001;
  __DMB();
}

void loop() {
  ipc_shared_t* sh = ipc_shared();
  if (sh->magic != IPC_MAGIC) {
    delay(5);
    return;
  }
  static uint32_t last_seq = 0;
  bool pending = g_cmd_irq;
  uint32_t seq = sh->seq;
  if (pending || seq != last_seq) {
    last_seq = seq;
    g_cmd_irq = false;
    __DMB(); // ensure we see latest writes from M7
    switch (sh->cmd) {
      case IPC_CMD_BEGIN:
        PulsePower_begin();
        g_freq = sh->freq_hz; g_duty = sh->duty_pct; apply_update();
        g_run = false;
        break;
      case IPC_CMD_UPDATE:
        g_freq = sh->freq_hz; g_duty = sh->duty_pct; apply_update();
        break;
      case IPC_CMD_START:
        g_freq = sh->freq_hz; g_duty = sh->duty_pct; apply_update();
        PulsePower_start(); g_run = true;
        break;
      case IPC_CMD_STOP:
        PulsePower_stop(); g_run = false;
        break;
      default:
        break;
    }
    sh->ack = seq;
    // Telemetry update
    sh->eff_freq_hz = PulsePower_getFreqHz();
    sh->run         = g_run ? 1U : 0U;
    sh->tele_seq++;
    sh->last_cmd   = sh->cmd;
    sh->last_seq_m4= seq;
    __DMB(); // make telemetry visible to M7
  }
  delay(1);
}

void HAL_HSEM_FreeCallback(uint32_t SemMask) {
  if (SemMask & IPC_HSEM_MASK) {  // use the shared mask
    g_cmd_irq = true;
    ipc_shared_t* sh = ipc_shared();
    if (sh->magic == IPC_MAGIC) { sh->hsem_cnt++; }
  }
}

// NOTE: Do not define HSEM2_IRQHandler here.
// The Arduino mbed variant already provides HSEM2_IRQHandler that calls HAL_HSEM_IRQHandler().
// Keeping only HAL_HSEM_FreeCallback avoids multiple-definition linker errors.
