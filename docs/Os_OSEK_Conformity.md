# Conformity of our OS to OSEK/VDX OS 2.2.3 (ISO 17356-3)

Reference: *OSEK/VDX Operating System, Version 2.2.3, February 17th 2005* (the PDF provided with the project).
Method: the service list, status codes, legitimacy table (fig. 12-1), conformance classes (3.2), hooks (11) and start-up (11.3) of the specification were compared with `Bsw/Os/Os.h`, `Os_Types.h`, `Os.c`, `Os_Alarm.c` and the generator. Section numbers are those of the specification. Behaviour was read in the code, not re-tested one rule at a time against the specification.

**Conclusion: the OS now implements every service, status code, hook, macro and constant of OSEK OS 2.2.3 for class ECC2, including internal resources and ISR objects (section 4). It is not certified**: the OSEK conformance tests have not been run and the implementation documentation of 14.1.2 is not written (sections 5 and 6).

## 1. Conformance class (3.2)

| Attribute | Spec | Ours |
|---|---|---|
| Multiple activation | BT yes, ET no (ECC2) | Basic tasks: configurable. Extended tasks: generator rejects `max_activations != 1` |
| More than one task per priority | ECC2: yes | Yes (FIFO among equals) |
| Extended tasks, events | ECC1/ECC2 | Yes, 32-bit mask (minimum 8 events) |
| Minimum 16 tasks / 16 priorities / 8 resources | ECC2 | Limits to be checked in schema (not enforced as minimums) |
| Internal resources: minimum 2 | All classes | Implemented (any number up to 16 groups) |
| RES_SCHEDULER | All | Yes |

Result: ECC2 behaviour. Formal certification needs the complete class (3.2) and the conformance tests.

## 2. Services (chapter 13)

| Service | Spec status codes | Ours |
|---|---|---|
| ActivateTask | E_OS_LIMIT; ext. E_OS_ID | Implemented |
| TerminateTask | ext. E_OS_RESOURCE, E_OS_CALLEVEL | Implemented, E_OS_MISSINGEND for a task returning without it |
| ChainTask | E_OS_LIMIT; ext. ID, RESOURCE, CALLEVEL | Implemented |
| Schedule | ext. CALLEVEL, RESOURCE | Implemented, releases and re-occupies the internal resource |
| GetTaskID, GetTaskState | ext. E_OS_ID | Implemented, INVALID_TASK when no task runs |
| Enable/Disable/Suspend/Resume AllInterrupts, Suspend/ResumeOSInterrupts | none | Implemented, nested Suspend |
| GetResource / ReleaseResource | ACCESS, ID, NOFUNC | Implemented, immediate ceiling, LIFO |
| SetEvent, ClearEvent, GetEvent, WaitEvent | ACCESS, ID, STATE, CALLEVEL, RESOURCE | Implemented |
| GetAlarmBase, GetAlarm, SetRelAlarm, SetAbsAlarm, CancelAlarm | NOFUNC, STATE, ID, VALUE | Implemented |
| GetActiveApplicationMode, StartOS, ShutdownOS | - | Implemented |
| Error values E_OS_ACCESS..E_OS_VALUE = 1..8 | 13.1 | Same values |

## 3. Hooks, errors, start-up (chapter 11)

| Rule | Ours |
|---|---|
| ErrorHook called when a service returns != E_OK; never recursive | Yes (`Os_InErrorHook`) |
| ErrorHook also for errors in alarm expiry | Yes |
| `OSErrorGetServiceId()` mandatory | Yes |
| `OSError_<Service>_<Param>()` macros (first parameter if it is an object id) | Yes |
| PreTaskHook / PostTaskHook around RUNNING | Yes |
| StartupHook before the scheduler, user interrupts disabled | Yes (SysTick is started when entering the scheduler) |
| Autostart tasks and alarms started after StartupHook (11.3 step 5), tasks before alarms | Yes |
| ShutdownOS calls ShutdownHook then shuts down | Yes |

## 4. Status after the alignment work

| Item | Spec | Status |
|---|---|---|
| Internal resources | 8.7, fig. 3-3 | **Done**: `internal_resources:` in the configuration, ceiling = highest priority of the group, occupied at dispatch, released by TerminateTask, ChainTask, Schedule and WaitEvent (host test + example 15) |
| `DeclareTask/Resource/Event/Alarm` | 13.2.2, 13.4.2, 13.5.2, 13.6.2 | **Done** (valid repeatable declarations, no code) |
| `OSError_<Service>_<Param>()` macros | 11.2 | **Done** for the 15 services with parameters; filled only when the error hook is enabled, never overwritten by a call made inside ErrorHook |
| `OSMAXALLOWEDVALUE[_x]`, `OSTICKSPERBASE[_x]`, `OSMINCYCLE[_x]`, `OSTICKDURATION` | 13.6.4 | **Done**, generated (checked against GetAlarmBase in a test) |
| Autostart after StartupHook, tasks before alarms | 11.3 step 5 | **Done** (test: a task activated in the hook runs before the autostart task of the same priority) |
| ISR category 1 / 2 | chapter 6, 13.3.3 | **Done**: `isrs:` list, generated wrapper for category 2 (`Os_Isr2_Exit` checks resources and interrupt state at the end), NVIC priority and enable in StartOS, category 1 = the vector itself at priority 0 |
| Resources used by ISRs (8.6) | 8.6 | **Done in a simplified form**: a resource shared with a category 2 ISR masks all category 2 interrupts (BASEPRI) while it is held. This is correct mutual exclusion but coarser than one ceiling per interrupt level |
| OIL configuration | 12.1 / OIL spec | Not used, YAML generator instead (implementation specific, allowed by 14.1.1) |
| Messages (OSEK COM), ORTI | other specs | Out of scope |
| Documentation of parameters, performance, context handling | 14.1.2 | Not written (one stack per task; task switching time not measured) |
| Official OSEK test suite | - | Not run, only the project tests |

## 5. What is verified, and what is not

- Host tests (`Test/host/test_os.c`): 257 checks, including internal-resource scheduling, ISR resource rules, ISR exit checks, the `OSError_*` macros, start-up order and the generated constants. Mutations (internal ceiling not applied, ISR mask not raised) make the tests fail.
- Examples 15 and 16 run on a simulated Cortex-M33 (QEMU).
- **Verified on the board** (reported by the author): examples 15 and 16 give the expected log, so the internal resources and the category 2 ISR wrapper / NVIC setup work on the real chip. **Still not shown on the board**: the BASEPRI masking of category 2 interrupts while a task holds a resource shared with an ISR (host tests only).
- The hand-written service by service comparison with the specification was done by reading; the standard/extended error-check split of OSEK (13, "Status") is not modelled: our checks are always on.

## 6. Remaining before one can claim OSEK certification

1. Run the OSEK conformance tests (OSEK Test Suite) or write tests that follow the specification service by service in standard and extended status.
2. Write the implementation documentation required by 14.1.2.
3. Check the minimum numbers of fig. 3-3 are enforced or tested (16 tasks, 8 resources including RES_SCHEDULER, 2 internal resources, 8 events per task).
