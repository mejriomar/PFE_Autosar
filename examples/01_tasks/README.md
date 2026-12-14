# 01 - Tasks: ActivateTask, TerminateTask, GetTaskID, GetTaskState

## What this example shows
A task is activated, goes from SUSPENDED to READY and then RUNNING, and always ends with `TerminateTask`. Tasks of the same priority run in activation order (FIFO).

Services used: ActivateTask, TerminateTask, GetTaskID, GetTaskState.

## Files
| File | Role |
|---|---|
| `main.c` | entry point of this example: `EcuM_Init`, `StartOS`, `StartupHook` |
| `app.c` | the code of the example (tasks, hooks...), commented |
| `config.yaml` | configuration: hardware (LED) + the OS objects of the example (tasks, alarms, resources...) |
| `Makefile` | `make` builds, `make flash` flashes, `make clean` cleans |
| `gen/` | *(created by `make`)* C files generated from `config.yaml` (`Os_Cfg.h`, `Os_Lcfg.c`...) |

The example is **self-contained**: you can delete this folder, the main project and the other examples are not affected.

## Run
```
cd examples/01_tasks
make
make flash        # NUCLEO-C562RE connected through ST-LINK
```
The binary is in `build/examples/01_tasks/` (at the root of the project).

## Expected result
- **Green LED steadily on**: the example ran as expected.
- **LED blinking fast**: the sequence differs from the expected one (failure).
- **LED off**: the example did not finish (or the board is not flashed).

For the details, start the debugger (Cortex-Debug, `-m 1`) on `build/examples/01_tasks/01_tasks.elf`, let it run for a second, pause, and look at the variable **`Ex_LogBuf`** (character array). It must contain:

```
IrA=B
```

`I` Init starts - `r` EX_A is READY (it waits because Init has a higher priority) - `A` EX_A runs - `=` `GetTaskID` returns EX_A - `B` EX_B runs after EX_A (same priority, FIFO).

## Try it
Give EX_B priority 3: it runs as soon as EX_A calls `ActivateTask`, before EX_A ends. The log stays `IrA=B` here because EX_A logs nothing after the activation; add `Ex_Log('z')` after `ActivateTask(EX_B)` and compare.
