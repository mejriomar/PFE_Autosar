# 02 - Priorities and preemption

## What this example shows
Preemptive fixed-priority scheduling (higher number = higher priority). As soon as a higher-priority task becomes ready, it takes the CPU without waiting for the running task to finish.

Services used: ActivateTask (preemption), priorities.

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
cd examples/02_priorities
make
make flash        # NUCLEO-C562RE connected through ST-LINK
```
The binary is in `build/examples/02_priorities/` (at the root of the project).

## Expected result
- **Green LED steadily on**: the example ran as expected.
- **LED blinking fast**: the sequence differs from the expected one (failure).
- **LED off**: the example did not finish (or the board is not flashed).

For the details, start the debugger (Cortex-Debug, `-m 1`) on `build/examples/02_priorities/02_priorities.elf`, let it run for a second, pause, and look at the variable **`Ex_LogBuf`** (character array). It must contain:

```
aMbHc
```

`a` EX_LOW starts - `M` EX_MID preempts EX_LOW at the activation - `b` EX_LOW resumes - `H` EX_HIGH preempts - `c` EX_LOW resumes.

## Try it
Set EX_MID to priority 1 (same as EX_LOW): there is no preemption any more, `M` only appears after EX_LOW ends (the verdict fails: the LED blinks).
