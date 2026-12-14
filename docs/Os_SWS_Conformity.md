# Conformity of the OS to the AUTOSAR OS standard - actual status

Target: **AUTOSAR Classic OS, a subset of scalability class SC1, single core**, with OSEK OS semantics.
This document describes what is implemented and tested (host tests `Test/host/test_os.c`, the OS examples in `examples/`), and what is not.

**It is not a certified SC1 OS**: schedule tables (without synchronisation) and ISR objects are implemented, but service ids differ from the SWS, and the SWS tests have not been run. Call it "SC1-inspired / OSEK-style kernel covering the core services, with documented deviations".

| Area | Status | Remark |
|---|---|---|
| Basic / extended tasks | Implemented | multiple activations, states SUSPENDED/READY/RUNNING/WAITING |
| Fixed-priority preemptive scheduling, FIFO, non-preemptive tasks | Implemented | PendSV on target, ucontext on PC |
| Events | Implemented | Set/Clear/Get/WaitEvent, SetEvent from an alarm |
| Resources, immediate ceiling | Implemented | RES_SCHEDULER, LIFO, E_OS_RESOURCE/E_OS_ACCESS |
| Counters and alarms | Implemented | relative/absolute, cyclic, autostart per mode, task/event/callback actions, modulo |
| Hooks Startup/Shutdown/Error/PreTask/PostTask | Implemented | |
| Application modes | Implemented | |
| Interrupt control | Implemented | nested Suspend/Resume, BASEPRI |
| Stack monitoring (canary) | Implemented | extension, not a memory protection |
| Standard error codes | Implemented | values to be re-checked against the exact SWS |
| Service ids | Project numbering | **not** the SWS numbering: align if required |
| Schedule tables | Yes (no synchronisation) | `schedule_tables:`, StartScheduleTableRel/Abs, StopScheduleTable, NextScheduleTable, GetScheduleTableStatus, autostart, single-shot/repeating. Missing: SyncScheduleTable, StartScheduleTableSynchron, explicit/implicit sync |
| ISR category 1/2 as configured OS objects | Yes (OSEK model) | `isrs:` in the configuration, generated vector wrapper, NVIC setup. AUTOSAR-only services (GetISRID, Enable/DisableInterruptSource) are not provided |
| Other secondary services (ControlIdle, GetCoreID...) | No | exact list to check against the SWS version |
| OS-Applications, memory protection (MPU), timing protection | No | SC2-SC4 |
| Multicore, spinlocks, IOC | No | |
| Complete call-context checks (call from ISR/hook) | Partial | E_OS_CALLEVEL handled for the tested cases |
| Configuration from ARXML / OIL | No | project-specific YAML configuration |
| Official conformance tests (ACP/ACATS) | No | only the project's own tests |

## Verification level
- ARM compilation with `-Werror` and reviewed disassembly of PendSV: OK.
- Host tests: scheduling, events, resources, alarms, hooks, stack monitoring: OK.
- 17 examples (`examples/`) executed on a simulated Cortex-M33 (QEMU): OK. The firmware (cooperative version, then the preemptive version) was flashed on the NUCLEO and the LED blinks.
- Still to validate on the board: the examples (preemption, PendSV with FPU, BASEPRI).
