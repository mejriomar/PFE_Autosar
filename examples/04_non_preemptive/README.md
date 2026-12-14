# 04 - Non-preemptive task and Schedule()

## What this example shows
A task configured with `schedule: non` is never preempted. Other tasks only run when it ends or when it calls `Schedule()` explicitly.

Services used: Schedule, non-preemptive task.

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
cd examples/04_non_preemptive
make
make flash        # NUCLEO-C562RE connected through ST-LINK
```
The binary is in `build/examples/04_non_preemptive/` (at the root of the project).

## Expected result
- **Green LED steadily on**: the example ran as expected.
- **LED blinking fast**: the sequence differs from the expected one (failure).
- **LED off**: the example did not finish (or the board is not flashed).

For the details, start the debugger (Cortex-Debug, `-m 1`) on `build/examples/04_non_preemptive/04_non_preemptive.elf`, let it run for a second, pause, and look at the variable **`Ex_LogBuf`** (character array). It must contain:

```
abHc
```

`a` - `b` (EX_HIGH is ready but waits) - `H` only after `Schedule()` - `c`.

## Try it
Remove `schedule: non` from config.yaml: `H` appears between `a` and `b`.
