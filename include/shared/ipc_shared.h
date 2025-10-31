#pragma once
#include <stdint.h>

// Shared memory region in D2 SRAM3 (32KB @ 0x30040000)
#ifndef IPC_SHM_BASE
#define IPC_SHM_BASE 0x30047000UL
#endif

// HSEM configuration
#ifndef IPC_HSEM_ID
#define IPC_HSEM_ID 7U
#endif
#ifndef IPC_HSEM_MASK
#define IPC_HSEM_MASK __HAL_HSEM_SEMID_TO_MASK(IPC_HSEM_ID)
#endif

// Command codes
enum {
  IPC_CMD_NOP    = 0,
  IPC_CMD_BEGIN  = 1,
  IPC_CMD_UPDATE = 2,
  IPC_CMD_START  = 3,
  IPC_CMD_STOP   = 4,
};

// Simple shared command block; sized to a cache line multiple
typedef struct __attribute__((packed, aligned(32))) {
  volatile uint32_t magic;     // magic to detect init
  volatile uint32_t seq;       // incremented by writer on each change
  volatile uint32_t ack;       // set by reader to last processed seq
  volatile uint32_t cmd;       // IPC_CMD_*
  volatile float    freq_hz;   // requested frequency
  volatile float    duty_pct;  // requested duty
  volatile uint32_t status;    // optional status/fault flags
  // Telemetry from M4 -> M7
  volatile float    eff_freq_hz; // effective frequency applied
  volatile uint32_t run;         // 1 if running
  volatile uint32_t tele_seq;    // increments on telemetry update
  // Diagnostics
  volatile uint32_t last_cmd;    // last cmd processed by M4
  volatile uint32_t last_seq_m4; // last seq processed by M4
  volatile uint32_t hsem_cnt;    // number of HSEM interrupts seen on M4
  volatile uint32_t m4_ready;    // set by M4 when IPC ready
  volatile uint32_t m7_ready;    // set by M7 when IPC ready
  volatile uint32_t rsv[1];      // pad
} ipc_shared_t;

#define IPC_MAGIC 0x504F5752UL /* 'POWR' */

static inline ipc_shared_t* ipc_shared() {
  return (ipc_shared_t*)(uintptr_t)IPC_SHM_BASE;
}
