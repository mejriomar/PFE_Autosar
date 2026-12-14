# OS interface contract (Subject 1 -> Subject 2)

Status: **v1 - preemptive AUTOSAR-OS-SC1-style kernel (single core)**. Subject 2 may replace the implementation (Os.c, Os_Alarm.c, Os_SchedTbl.c, port) as long as this contract is respected. See also `Os_SWS_Conformity.md` (honest deviations from the SWS).

## Provided API (Os.h)
- Control: StartOS, ShutdownOS, GetActiveApplicationMode.
- Hooks (when enabled in the YAML): StartupHook, ShutdownHook, ErrorHook, PreTaskHook, PostTaskHook; OSErrorGetServiceId() for ErrorHook.
- Tasks: ActivateTask, TerminateTask, ChainTask, Schedule, GetTaskID, GetTaskState.
- Resources: GetResource, ReleaseResource (immediate priority ceiling; RES_SCHEDULER is predefined).
- Events (extended tasks): SetEvent, ClearEvent, GetEvent, WaitEvent.
- Counters/alarms: GetCounterValue, GetElapsedValue, IncrementCounter, GetAlarmBase, GetAlarm, SetRelAlarm, SetAbsAlarm, CancelAlarm.
- Interrupts: Disable/EnableAllInterrupts, Suspend/ResumeAllInterrupts, Suspend/ResumeOSInterrupts.

## Return codes (Os_Types.h, OSEK/AUTOSAR values)
E_OK 0, E_OS_ACCESS 1, E_OS_CALLEVEL 2, E_OS_ID 3, E_OS_LIMIT 4, E_OS_NOFUNC 5, E_OS_RESOURCE 6, E_OS_STATE 7, E_OS_VALUE 8, E_OS_SERVICEID 9, E_OS_ILLEGAL_ADDRESS 10, E_OS_MISSINGEND 11, E_OS_DISABLEDINT 12, E_OS_STACKFAULT 13.
Every service error is also reported to DET (OS module, codes 0xA0..0xAB: OS_E_*) and to ErrorHook. The numeric values must be re-checked against the exact SWS version targeted.

## Semantics
- Fixed-priority preemptive; higher number = higher priority; FIFO among equal priorities; a preempted task keeps its place at the head of its queue.
- Basic and extended tasks, `schedule: non` = non-preemptive, multiple activations (the count includes the running instance: max 1 + self-activation = E_OS_LIMIT).
- A task that returns without TerminateTask: E_OS_MISSINGEND (ErrorHook/DET), then forced termination.
- Stack monitoring by canary (when `stack_check`): E_OS_STACKFAULT -> ShutdownOS. The canary is checked at every task switch, including when a task terminates.

## Generated configuration (Os_Cfg.h / Os_Lcfg.c)
- Tasks {entry, priority, max activations, flags (extended/non-preemptive/autostart), mode mask, stack, size}. A task named OS_TASK_INIT is mandatory (activated in StartupHook).
- Resources {ceiling} computed from the declared tasks.
- Counters {max, ticks/base, min cycle, hardware}; OS_COUNTER_SYSTEM is driven by SysTick.
- Alarms {counter, action (task / event / callback), offset, cycle, autostart per mode}. A configuration may have no alarm at all.

## Port (Os_Internal.h)
Os_Port_InitSysTick, Os_Port_Idle, Os_Port_RequestSwitch, Os_Port_InIsr, Os_Port_InitContext, Os_Port_EnterIdle, Os_Port_Shutdown, Os_Port_DisableAll/RestoreAll, Os_Port_RaiseOsMask/RestoreOsMask.
Cortex-M33: tasks run on PSP, switching happens in PendSV (lazy FPU state saved), SysTick and PendSV have the lowest priority, BASEPRI is used for SuspendOSInterrupts (category 2 ISRs: priority >= 1). PSPLIM is cleared by Os_Port_EnterIdle because ST's startup sets it to the main stack limit while task stacks live in .bss.
Host test port: POSIX ucontext.

## Out of scope (see Os_SWS_Conformity.md)
Schedule tables, OS-Applications, memory/timing protection (SC2-SC4), multicore, spinlocks, configured ISR objects, IOC, trusted functions.
