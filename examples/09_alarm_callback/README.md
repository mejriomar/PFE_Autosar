# 09 - Alarm with a callback (function called at expiry)

## What this example shows
Instead of activating a task, an alarm can call a function directly (`ALARMCALLBACK`). It runs in the tick interrupt: it is fast, but it must stay very short.

Services used: ALARMCALLBACK, callback alarm.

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
cd examples/09_alarm_callback
make
make flash        # NUCLEO-C562RE connected through ST-LINK
```
The binary is in `build/examples/09_alarm_callback/` (at the root of the project).

## Expected result
- **Green LED steadily on**: the example ran as expected.
- **LED blinking fast**: the sequence differs from the expected one (failure).
- **LED off**: the example did not finish (or the board is not flashed).

For the details, start the debugger (Cortex-Debug, `-m 1`) on `build/examples/09_alarm_callback/09_alarm_callback.elf`, let it run for a second, pause, and look at the variable **`Ex_LogBuf`** (character array). It must contain:

```
cccm
```

`c` x3 (three callback calls, at 10, 20 and 30 ms) then `m` (the task sees the counter and cancels the alarm).

## Try it
Use `CbCount < 5U` and `Ex_Verdict("cccccm")`.
