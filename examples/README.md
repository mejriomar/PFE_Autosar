# OS examples

One example per OS feature. Each folder is **independent** (code, configuration, Makefile, README): deleting a folder affects neither the project nor the other examples. They only share `examples/common/` (a tiny `Ex_Log`/`Ex_Verdict` log helper).

## Usage
```
cd examples/01_tasks
make            # build
make flash      # flash the NUCLEO-C562RE
```
Result: **LED steadily on = OK**, **LED blinking fast = failure**. The details are in the variable `Ex_LogBuf` (debugger); each README gives the expected content.

Each example has its own `main.c`, `app.c`, `config.yaml` (the generated files go to its `gen/` folder) and `Makefile`.

## Debug in VS Code
Open an example's `main.c` or `app.c`, then select **Debug active OS example** in the Run and Debug panel and press F5. VS Code builds that example and starts its matching ELF; no launch configuration edits are needed when switching examples.

## List
| Folder | Feature |
|---|---|
| [`01_tasks`](01_tasks/) | Tasks: ActivateTask, TerminateTask, GetTaskID, GetTaskState |
| [`02_priorities`](02_priorities/) | Priorities and preemption |
| [`03_chain_task`](03_chain_task/) | ChainTask: terminate and chain |
| [`04_non_preemptive`](04_non_preemptive/) | Non-preemptive task and Schedule() |
| [`05_events`](05_events/) | Events: WaitEvent, SetEvent, GetEvent, ClearEvent |
| [`06_resources`](06_resources/) | Resources: immediate priority ceiling |
| [`07_alarms`](07_alarms/) | Alarms: relative, cyclic, absolute, cancel |
| [`08_counters`](08_counters/) | Software counters: IncrementCounter, GetCounterValue, GetElapsedValue |
| [`09_alarm_callback`](09_alarm_callback/) | Alarm with a callback (function called at expiry) |
| [`10_hooks_errors`](10_hooks_errors/) | Hooks and error handling: ErrorHook, PreTaskHook, PostTaskHook |
| [`11_autostart_appmode`](11_autostart_appmode/) | Autostart and application mode |
| [`12_interrupt_control`](12_interrupt_control/) | Interrupt control |
| [`13_shutdown`](13_shutdown/) | ShutdownOS and ShutdownHook |
| [`14_stack_monitor`](14_stack_monitor/) | Stack monitoring (canary) |
| [`15_internal_resources`](15_internal_resources/) | Internal resources (task groups that do not preempt each other) |
| [`16_isr_category2`](16_isr_category2/) | ISR category 2, resource shared with an ISR |
| [`17_schedule_tables`](17_schedule_tables/) | Schedule tables: expiry points, NextScheduleTable |
