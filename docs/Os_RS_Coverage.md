# Coverage of AUTOSAR_CP_RS_OS (R26-11) by our OS

Source: *Requirements on Operating System*, AUTOSAR CP R26-11 (Document UID 8, 40 pages).
Scope of our OS: single core, STM32C562RE (Cortex-M33), preemptive OSEK-style kernel (SC1-inspired).
Status of the code: see `Os_SWS_Conformity.md`. This file only answers: **which RS requirements do we cover, which not, and can we cover them?**

Important: the RS is a requirements document (the "what"). Real conformance is measured against the SWS (`AUTOSAR_CP_SWS_OS`: API, service ids, error codes, behaviour) and its tests. Covering the RS is necessary, not sufficient.

## 1. Summary

The RS contains 40 requirements: 27 for a single-core OS and 13 multi-core (section 4.9 to 4.14).

| Status | Single-core (27) | Multi-core (13) |
|---|---|---|
| Covered | 5 | 0 |
| Partially covered | 10 | 0 |
| Not covered | 12 | 13 (not applicable: one core) |

## 2. Requirement by requirement (single core)

Legend - Feasibility: **E** easy (days), **M** medium (1-2 weeks), **H** heavy (needs MPU / privileged split, redesign), **N** not meaningful on this target.

| Requirement | Subject | Status | What we have / what is missing | Feasibility |
|---|---|---|---|---|
| SRS_Os_00097 | API backward compatible with OSEK OS | Covered (core) | Tasks, events, resources, counters, alarms, hooks, interrupt control, app modes. To check: full OSEK service list and error codes against ISO 17356-3 | E (check) |
| SRS_Os_11001 | Partitions / OS-Applications (fault containment) | Not covered | No OS-Application object in the YAML/OS | M for the object model and ownership; H for real isolation |
| SRS_Os_11018 | Interrupt mask functions before StartOS and after ShutdownOS | Partial | The services exist; behaviour before StartOS / after ShutdownOS is not tested | E |
| SRS_Os_11019 | OS generator creates the interrupt vector table | Partial | cfggen knows ISR objects (`isrs:`) and generates the vector handler wrappers and NVIC setup; the vector table itself still comes from the ST startup file (weak aliases) | E-M: generate the table |
| SRS_Os_00098 | Statically configured schedule tables | Covered | `schedule_tables:` in the YAML (counter, duration, repeating, expiry points with task/event actions, autostart). StartScheduleTableRel/Abs, StopScheduleTable, GetScheduleTableStatus. Host tests + example 17 | done |
| SRS_Os_00099 | Switching between schedule tables | Covered | NextScheduleTable (chain at the end of the duration, replace, cancel by StopScheduleTable). Host tests + example 17 | done |
| SRS_Os_11002 | Synchronisation of schedule tables with a global time base | Not covered | Optional in SWS (explicit/implicit sync, hard/smooth). No global time source in the project | M (logic testable on PC; no real time base) |
| SRS_Os_11003 | Stack monitoring per task/ISR | Partial | Canary per task, checked at each switch and at termination. Missing: ISR/main stack, detection at the moment of overflow | E: set PSPLIM to the base of the running task's stack at each switch (Cortex-M33 hardware stack limit). Today PSPLIM is cleared to 0 |
| SRS_Os_11005 | Prevent an OS-Application from writing other applications' memory | Not covered | No memory protection | H (MPU, SC3); first check the MPU is present on STM32C562 |
| SRS_Os_11006 | Data exchange inside an OS-Application | Partial (trivial) | Global memory is shared, but there is no application scope | Follows 11001/11005 |
| SRS_Os_11007 | Shared code between OS-Applications | Covered | No restriction on shared code (reentrancy is the user's job) | - |
| SRS_Os_11000 | (may) read protection of application memory | Not covered | Optional | H (MPU), optional, can be dropped |
| SRS_Os_11008 | Timing protection (execution budget, inter-arrival time) | Not covered | No budget or arrival-rate monitoring | M-H: arrival rate via activation timestamps is easy; execution budget needs a timer (DWT cycle counter or a dedicated timer) and a hook in the switch path. SC2 |
| SRS_Os_13000 | Deferrable server reaction | Not covered | Depends on 11008 | M after 11008 |
| SRS_Os_11009 | A service call must never corrupt the OS | Partial | Parameter checks, E_OS_ID/STATE/CALLEVEL for tested cases. Missing: a complete table of allowed call contexts per service (task, ISR, hooks) with tests | E-M |
| SRS_Os_11010 | An application cannot modify objects it does not own | Not covered | Depends on OS-Applications | M in software (access check by owner); not enforceable against rogue code without privileges |
| SRS_Os_11011 | OS protects its control registers from applications | Not covered | Tasks run privileged | H: unprivileged tasks (CONTROL.nPRIV) + MPU + SVC system calls = redesign of the service layer |
| SRS_Os_11012 | Scalability of protection features | Partial | Compile switches exist (`OS_STACK_CHECK`), no formal scalability model | E |
| SRS_Os_11013 | Notify protection errors at runtime | Partial | Stack fault goes to ErrorHook + shutdown. No `ProtectionHook`, no mapping of fault exceptions (Usage/Mem/Bus/HardFault) | E: add ProtectionHook and route faults to it |
| SRS_Os_11014 | Error reaction at OS-, application- and task-level, selectable | Partial | Only OS level (shutdown). No "terminate the task" reaction | E for task level; application level needs 11001 |
| SRS_Os_11020 | Standard interface to tick a software counter | Covered | `IncrementCounter` (service) and `Os_IncrementCounter` (port tick) | - |
| SRS_Os_11021 | Cascade several software counters from one hardware counter | Partial | Several counters work; the cascade must be written by hand in a callback. No `ALARM_ACTION incrementcounter` | E: add the action type in schema, generator and kernel |
| SRS_Os_11016 | Scalability classes SC1 to SC4 configurable by the generator | Partial | We are below SC1 (no schedule tables). Features can be switched off (alarms optional, stack check), but there is no SC selection | SC1: E-M (after schedule tables); SC2: M-H; SC3/SC4: H |
| SRS_Os_11022 | Terminate an OS-Application as a unit | Not covered | Depends on 11001 (TerminateApplication, release of resources, disabling its ISRs) | M after 11001 |
| SRS_Os_12001 | Generate an ARTI module description file | Not covered | cfggen could emit it, no such template | M |
| SRS_Os_12003 | ARTI file must hold all ORTI containers | Not covered | Needs the OS to expose the OSEK ORTI information (task states, current task, stack...) | M |
| SRS_Os_12002 | ARTI hooks in the OS code | Not covered | PreTask/PostTask hooks exist but are not ARTI trace hooks | E: trace macros at activation, switch, event, alarm, resource |

## 3. Multi-core requirements: not applicable

SRS_Os_80001, 80003, 80005, 80006, 80007, 80008, 80011, 80013, 80015, 80016, 80018, 80020, 80021 describe the multi-core extension (cores, startup/shutdown synchronisation, cross-core activation, events, spinlocks, data exchange).
The NUCLEO-C562RE has one Cortex-M33 core, so these cannot be implemented or tested on this target. They should be declared "not applicable" in the project report. (Since R22-11 the RS also restricts its scope to cores running the AUTOSAR OS.)

## 4. What can we cover, in which order

1. **Close SC1**: schedule tables (00098, 00099) are done; remaining: a generated vector table (11019), interrupt control before StartOS / after ShutdownOS tested (11018), complete call-context checks (11009).
2. **Cheap protection gains** (no MPU, a few days): hardware stack limit with PSPLIM per task (11003), ProtectionHook plus fault-exception routing (11013), task-level error reaction (11014), `incrementcounter` alarm action (11021), formal scalability switches (11012).
3. **Tooling** (medium): ARTI/ORTI generation and trace hooks (12001-12003).
4. **SC2 (timing protection)**: arrival rate and execution budget (11008), then deferrable server (13000).
5. **SC3/SC4 (heavy, only if the PFE needs it)**: OS-Applications (11001, 11010, 11022), MPU memory protection (11005, 11000), unprivileged tasks (11011). Needs an MPU check on the STM32C562, a privileged/unprivileged split and an SVC-based service interface.
6. **Not possible here**: multi-core (13 requirements).

Realistic target for the PFE: SC1 completed (step 1) plus step 2, which brings the covered or partially covered count from 12/27 to about 22/27, with SC2/SC3 documented as future work.
