# Conformity of the OS to AUTOSAR OS SWS R26-11, scalability class 1

Reference: *Specification of Operating System*, AUTOSAR CP **R26-11** (Document UID 34, `AUTOSAR_CP_SWS_OS`).
Target: **scalability class SC1, single core**. The SC1 content is given by table [SWS_Os_00241] (section 7.11):

| SC1 feature (SWS_Os_00241) | Status here |
|---|---|
| OSEK OS (all conformance classes) | Implemented, see `Os_OSEK_Conformity.md` |
| Counter interface: IncrementCounter | Implemented |
| SWFRT interface: GetCounterValue, GetElapsedValue | Implemented |
| ScheduleTables (7.3) | Implemented, without synchronisation (not part of SC1) |
| Stack monitoring (7.5) | Implemented |
| ProtectionHook, timing/memory protection, OS-Applications, service protection, trusted functions | Not SC1 (SC2-SC4): not implemented |
| Synchronisation of schedule tables (7.4), StartScheduleTableSynchron, SyncScheduleTable, SetScheduleTableAsync | Only SC2/SC4 ([SWS_Os_00525], 00526, 00527): not implemented |

Minimums of table 7.5 for SC1: 2 schedule tables (limit here: 16), 8 software counters (limit here: 16), 0 OS-Applications: met.

**Status: implemented and tested against the SWS text, not certified.** No official conformance test (ACATS) was run; tests are the project's own (`Test/host/test_os.c`, `Test/cfggen`, `examples/`).

## 1. Service identifiers (SWS chapter 8.4)
The SWS gives an identifier only to the AUTOSAR services. They now carry the SWS values:

| Service | Id | Service | Id |
|---|---|---|---|
| GetISRID | 0x01 | IncrementCounter | 0x0f |
| StartScheduleTableRel | 0x07 | GetCounterValue | 0x10 |
| StartScheduleTableAbs | 0x08 | GetElapsedValue | 0x11 |
| StopScheduleTable | 0x09 | DisableInterruptSource | 0x30 |
| NextScheduleTable | 0x0a | EnableInterruptSource | 0x31 |
| GetScheduleTableStatus | 0x0e | ClearPendingInterrupt | 0x32 |
| isOsStarted | 0x36 | | |

The OSEK services (ActivateTask...) have no identifier in the SWS. They use 0x40 and above, so no identifier is used twice. A test checks the values.

## 2. API available in SC1
| Service | Status | Remark |
|---|---|---|
| OSEK services (tasks, events, resources, alarms, hooks, interrupt control, application modes) | Done | `Os_OSEK_Conformity.md` |
| StartScheduleTableRel / Abs, StopScheduleTable, NextScheduleTable, GetScheduleTableStatus | Done | errors and states as in 8.4.9-8.4.16; NextScheduleTable on a chained or stopped table returns E_OS_NOFUNC |
| IncrementCounter, GetCounterValue, GetElapsedValue | Done | IncrementCounter on a hardware counter returns E_OS_ID; errors during alarm actions go to the ErrorHook and IncrementCounter returns E_OK ([SWS_Os_00321]) |
| GetISRID | Done | INVALID_ISR outside a category 2 ISR; ISR identifiers `ISRID_<name>` are generated |
| EnableInterruptSource, DisableInterruptSource, ClearPendingInterrupt | Done | category 2 ISRs only (E_OS_ID otherwise), E_OS_NOFUNC when enabled/disabled twice ([SWS_Os_00809]) |
| isOsStarted | Done | |
| ControlIdle | Not needed | removed from the SWS in R25-11 |
| OS-Application, multicore, spinlock, peripheral access, trusted function, IOC services | Not SC1 | not implemented |

## 3. Behaviour required by the SWS
| Requirement | Status |
|---|---|
| [SWS_Os_00001] API backward compatible with OSEK | Done |
| [SWS_Os_00242] alarm callbacks allowed in SC1 | Done |
| Declare* macros without functionality (7.1.2.1) | Done |
| [SWS_Os_00304] SetRelAlarm with increment 0 returns E_OS_VALUE | Done |
| [SWS_Os_00424/00425] StartOS does not return; ShutdownOS disables interrupts if the hook returns | Done on the target (host test returns by design) |
| [SWS_Os_00299] interrupt services before StartOS and after ShutdownOS | Done, tested |
| [SWS_Os_00301] alarm action IncrementCounter | Done: `action: increment_counter`, `target_counter:`; loops are refused by the generator |
| [SWS_Os_00476] autostart of absolute alarms | Done |
| [SWS_Os_00566] NULL pointer arguments return E_OS_ILLEGAL_ADDRESS | Done (before: E_OS_VALUE) |
| Schedule tables: [00401]-[00444], [00002], [00009], [00194], [00412], [00428], [00510] | Done: unique offsets, initial offset 0 or >= min cycle, delay between expiry points >= min cycle, final delay 0..max for single-shot and >= min cycle for repeating, activations before events inside an expiry point, restart from the beginning, autostart after tasks and alarms |
| [SWS_Os_00067/00068] stack fault: ShutdownOS(E_OS_STACKFAULT) | Done (no ProtectionHook in SC1) |
| [SWS_Os_00367] services without StatusType do not call the ErrorHook | Done |
| Error values | OSEK values 1..8 as in OSEK; the AUTOSAR codes (E_OS_ILLEGAL_ADDRESS...) are "assigned by implementation" in the SWS |

## 4. Deviations and limits (honest list)
- The SWS has "extended" and "standard" status; this OS always performs the extended checks (allowed: the checks are a superset).
- `GetScheduleTableStatus` and the other output-pointer services return E_OS_ILLEGAL_ADDRESS for NULL (extended check of [SWS_Os_00566]); E_OS_ID is returned for an invalid identifier.
- Call-context checks (table 7.1) are required only by service protection (SC3/SC4). The OSEK cases (TerminateTask/WaitEvent... from an ISR, E_OS_CALLEVEL) are implemented; the full table is not.
- Configuration is a project YAML file with a generator, not ARXML/OIL.
- Not run: the AUTOSAR conformance tests (ACATS) and the OSEK Test Suite. Validated on the NUCLEO board by the author (see section 5). Not shown on the board: the BASEPRI masking of category 2 interrupts while a task holds a resource shared with an ISR (example 16 does not exercise it; it is covered by the host tests only).

## 5. Verification level
- ARM compilation with `-Werror`; host tests: 571 checks (356 for the OS); generator tests: 10; 17 examples run on a simulated Cortex-M33 (QEMU).
- On the NUCLEO-C562RE (reported by the author, December 2026): the application of the current project runs and the LED blinks (preemptive OS); examples 15, 16 and 17 give the expected `Ex_LogBuf` (`abHxBc`, `aIHb`, `ABCD`). This covers PendSV preemption, internal resources, a category 2 ISR with its generated wrapper and NVIC setup, and schedule tables on the real chip.
