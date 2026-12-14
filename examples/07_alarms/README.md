# 07 - Alarms: relative, cyclic, absolute, cancel

## What this example shows
An alarm activates a task when a counter reaches a value. `SetRelAlarm` = in N ticks; `SetAbsAlarm` = at a given date; a non-zero cycle makes it periodic; `CancelAlarm` stops it. Here the counter is the system tick (1 ms).

Services used: SetRelAlarm, SetAbsAlarm, CancelAlarm, GetCounterValue.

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
cd examples/07_alarms
make
make flash        # NUCLEO-C562RE connected through ST-LINK
```
The binary is in `build/examples/07_alarms/` (at the root of the project).

## Expected result
- **Green LED steadily on**: the example ran as expected.
- **LED blinking fast**: the sequence differs from the expected one (failure).
- **LED off**: the example did not finish (or the board is not flashed).

For the details, start the debugger (Cortex-Debug, `-m 1`) on `build/examples/07_alarms/07_alarms.elf`, let it run for a second, pause, and look at the variable **`Ex_LogBuf`** (character array). It must contain:

```
ccOcAcc
```

Timeline in ms: 10 `c`, 20 `c`, 25 `O` (once), 30 `c`, 35 `A` (absolute), 40 `c`, 50 `c` (5th time: the cyclic alarm is cancelled).

## Try it
Remove the `CancelAlarm`: `c` keeps going forever (the log is full after 47 characters).
