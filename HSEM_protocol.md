HSEM Protocol (M4 Core)

Overview

- Target: STM32H747 dual-core (CM7 + CM4); this document covers the CM4 side only.
- Mechanism: Hardware Semaphore (HSEM) used as a one-bit doorbell for command availability.
- Shared state: Command/telemetry block in D2 SRAM3 at `0x30047000` (non-cacheable region in both cores).
- Role: CM7 is the producer (writes commands, toggles semaphore), CM4 is the consumer (processes and re-arms).

Initialization (CM4)

- Enable `HSEM` peripheral clock: `__HAL_RCC_HSEM_CLK_ENABLE()`.
- Clear pending HSEM flags for the subscribed semaphore before enabling notifications: `__HAL_HSEM_CLEAR_FLAG(IPC_HSEM_MASK)` (guarded if macro available).
- Enable HSEM interrupt generation for the subscribed semaphore: `HAL_HSEM_ActivateNotification(IPC_HSEM_MASK)`.
- Configure NVIC for CM4 HSEM IRQ line: `HSEM2_IRQn`, set priority, and enable.
- Provide the CM4 interrupt handler and forward to HAL: `HSEM2_IRQHandler()` calls `HAL_HSEM_IRQHandler()`.
- Mark CM4 readiness in shared memory and insert a data memory barrier (`__DMB()`).
- Take the semaphore once to arm the first notification: `HAL_HSEM_FastTake(IPC_HSEM_ID)`.

Runtime Flow (CM4)

- CM7 writes command into shared memory and signals via HSEM by enforcing a lock→unlock transition.
- CM4 receives `HSEM2_IRQn`; HAL calls `HAL_HSEM_FreeCallback(mask)`.
- In the CM4 callback:
  - Set a flag (`g_cmd_irq = true`) and increment diagnostic counter in shared memory.
  - Immediately re-arm by taking the semaphore again: `HAL_HSEM_FastTake(IPC_HSEM_ID)`.
- In the CM4 main loop:
  - Check either the IRQ flag or the shared `seq` counter.
  - Issue a `__DMB()` before reading command fields to ensure visibility.
  - Apply the command (begin/update/start/stop) and write telemetry/ack back to shared memory.
  - Issue a `__DMB()` after updating telemetry to ensure visibility to CM7.

API/Registers Mapping (RM0399 compliance)

- Clock enable: HSEM peripheral clock gating via RCC per RM0399 (HSEM chapter, RCC section).
- Notification enable: HSEM CnIER (CPU2/CM4: C2IER) bitmask for selected semaphore ID through `HAL_HSEM_ActivateNotification(mask)` (RM0399 §11.4.3).
- Interrupt clear/status: CnICR, CnISR, CnMISR control pending flags (RM0399 §§11.4.4–11.4.6). Initial clear prevents spurious first IRQ.
- Interrupt line: CM4 uses `HSEM2_IRQn` (CPU2 interrupt) per RM0399 §11.3.7; ISR must call `HAL_HSEM_IRQHandler()` so HAL clears C2ICR and dispatches `HAL_HSEM_FreeCallback()`.
- Doorbell pattern: Consumer (CM4) performs an initial take (FASTTAKE). Producer (CM7) triggers by performing `take; release` (lock→unlock) so a transition exists to notify CM4 per the HSEM spec.
- Flag clearing: HAL handler clears HSEM ICR for the pending semaphore(s); initial explicit clear prevents spurious first interrupts.
- Process ID: HAL manages PROCID for take/release; CM4 only takes to re-arm and does not release in this protocol, which is allowed per RM0399.

Detailed CM4 Actions

- IPC_M4_Init
  - `__HAL_RCC_HSEM_CLK_ENABLE()`
  - `__HAL_HSEM_CLEAR_FLAG(IPC_HSEM_MASK)` (if available)
  - `HAL_HSEM_ActivateNotification(IPC_HSEM_MASK)`
  - `HAL_NVIC_SetPriority(HSEM2_IRQn, 0, 0)` and `HAL_NVIC_EnableIRQ(HSEM2_IRQn)`
  - Set `ipc_shared()->m4_ready = 1; __DMB();`
  - `HAL_HSEM_FastTake(IPC_HSEM_ID)` to arm first notification

- HSEM2_IRQHandler
  - Call `HAL_HSEM_IRQHandler()`

- HAL_HSEM_FreeCallback(mask)
  - If `mask` contains `IPC_HSEM_ID`:
    - Set `g_cmd_irq = true`
    - If shared memory is valid (`magic == IPC_MAGIC`), increment `hsem_cnt`
    - Re-arm: `HAL_HSEM_FastTake(IPC_HSEM_ID)`

- Main loop
  - If `g_cmd_irq` set or `seq` changed:
    - `__DMB()`
    - Read `cmd`, `freq_hz`, `duty_pct` and drive `PulsePower_*`
    - Write `ack`, telemetry (`eff_freq_hz`, `run`, `tele_seq`, `last_cmd`, `last_seq_m4`)
    - `__DMB()`

Notes and Rationale

- Initial take (arming): Required to receive a notification on the first CM7 release; otherwise the release from 0→0 produces no interrupt.
- Re-arming: Taking the semaphore again inside the callback ensures back-to-back CM7 releases continue to generate interrupts.
- Barriers: `__DMB()` is used before and after shared memory accesses to enforce ordering and visibility across cores.
- Cache coherence: D2 SRAM3 region is configured non-cacheable by both cores to avoid cache maintenance.

Relevant RM0399 Sections

- Chapter 11: Hardware semaphore (HSEM) — table of contents indicates detailed subsections.
- §11.3.3: Lock procedures (FASTTAKE/TAKE)
- §11.3.5: Unlock procedures (RELEASE)
- §11.3.7: HSEM interrupts and routing to CPU1/CPU2
- §11.4.3–11.4.6: CnIER, CnICR, CnISR, CnMISR registers

---

HSEM Protocol (M7 Core)

Overview

- Role: CM7 is the producer. It writes commands into shared memory and signals CM4 using HSEM.
- Signaling method: CM7 performs TAKE then RELEASE on the semaphore to generate a release event that triggers CM4's interrupt.
- Shared memory: Same D2 SRAM3 region at `0x30047000`, non-cacheable.

Initialization (CM7)

- Ensure D2 SRAM3 is non-cacheable (MPU) to maintain coherency with CM4.
- Enable HSEM peripheral clock: `__HAL_RCC_HSEM_CLK_ENABLE()`.
- Optionally wait for `m4_ready` flag in shared memory before first command.
- Initialize shared memory fields (magic, seq, cmd, defaults) and set `m7_ready`.

Runtime Flow (CM7)

- When sending a command:
  - Write `freq_hz`, `duty_pct`, `cmd`, bump `seq`.
  - Issue `__DMB()` (and `__DSB()` as needed) to ensure visibility before signaling.
  - Perform `HAL_HSEM_FastTake(IPC_HSEM_ID)`; if taken, immediately `HAL_HSEM_Release(IPC_HSEM_ID, 0)`.

API/Registers Mapping (RM0399 compliance)

- Clock enable: RCC HSEM clock required prior to HSEM register access.
- Lock/unlock: `HAL_HSEM_FastTake()` then `HAL_HSEM_Release(id, procid)` maps to RM0399 §11.3.3 and §11.3.5; the release to free generates an interrupt on CM4 when enabled in C2IER.
- PROCID value: Use a consistent PROCID (0 in this project). If a different PROCID is adopted later, both sides must match for release acceptance.
- Interrupt routing: CM7 does not enable C1IER; only CM4 enables C2IER and handles `HSEM2_IRQn`.

Source References (CM7)

- `src/PulsePowerCore_shm.cpp:65` — HSEM clock enable
- `src/PulsePowerCore_shm.cpp:17` — D2 SRAM3 MPU non-cacheable setup
- `src/PulsePowerCore_shm.cpp:34` — Shared-memory write sequence, barriers
- `src/PulsePowerCore_shm.cpp:49` — HSEM take+release doorbell from CM7

Conformance Check (to RM0399)

- CM7 TAKE+RELEASE to generate release event: yes (producer pattern).
- CM4 interrupt enable and IRQ handling path: yes (M4 C2IER + HSEM2_IRQn).
- Memory ordering barriers around shared memory updates: yes.

M7↔M4 Integration Notes / Conflicts

- PROCID consistency: Both cores use PROCID=0 currently. If PROCID changes on one side, update the other side accordingly.
- Doorbell semantics conflict: Current M4 code performs an initial FASTTAKE and re-TAKE in the callback, which keeps the semaphore busy and prevents CM7 from taking it. Per RM0399, the notifying core should perform TAKE then RELEASE; the notified core should not keep the semaphore taken. Action: remove FASTTAKE from CM4 init/callback and rely only on C2IER notifications.
- Interrupt ownership: Only CM4 enables HSEM interrupts; if CM7 later needs notifications, it must use C1IER and `HSEM1_IRQn` exclusively.

Source References (CM4)

- `src/main_m4_stub.cpp:6` — HAL includes
- `src/main_m4_stub.cpp:18` — HSEM clock enable
- `src/main_m4_stub.cpp:21` — Clear flags (if available) and activate notifications
- `src/main_m4_stub.cpp:24` — NVIC setup for `HSEM2_IRQn`
- `src/main_m4_stub.cpp:31` — Initial FASTTAKE to arm notifications
- `src/main_m4_stub.cpp:119` — `HAL_HSEM_FreeCallback` with re-arm logic

Conformance Check (to RM0399)

- Peripheral clock enabled before HSEM access: yes.
- CM4 (CPU2) interrupt source enabled in HSEM CIER: yes.
- NVIC configured on CM4 for HSEM2 IRQ: yes.
- ISR calls HAL handler to clear flags and dispatch: yes.
- Consumer-take/producer-release signaling pattern implemented: yes.
- Memory barriers around shared accesses: yes.
