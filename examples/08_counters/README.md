# 08 - Software counters: IncrementCounter, GetCounterValue, GetElapsedValue

## What this example shows
A counter is not necessarily time: here it is a software counter that advances when the code calls `IncrementCounter`, and wraps to 0 after `max_allowed_value` (modulo arithmetic). Alarms can be attached to any counter.

Services used: IncrementCounter, GetCounterValue, GetElapsedValue, alarm on a software counter.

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
cd examples/08_counters
make
make flash        # NUCLEO-C562RE connected through ST-LINK
```
The binary is in `build/examples/08_counters/` (at the root of the project).

## Expected result
- **Green LED steadily on**: the example ran as expected.
- **LED blinking fast**: the sequence differs from the expected one (failure).
- **LED off**: the example did not finish (or the board is not flashed).

For the details, start the debugger (Cortex-Debug, `-m 1`) on `build/examples/08_counters/08_counters.elf`, let it run for a second, pause, and look at the variable **`Ex_LogBuf`** (character array). It must contain:

```
12T3456789012E
```

The digits are the counter value after each step: `1 2`, then the alarm (3rd step) activates EX_HIT: `T`, then `3...9`, wrap to `0`, `1`, `2`. `E`: `GetElapsedValue` returns 2 (12 steps modulo 10).

## Try it
Change `max_allowed_value` to 4: the counter wraps every 5 steps (the `E` test and the log change).
