# 15 - Internal resources (OSEK 8.7)

## What this example shows
An internal resource groups tasks that must not preempt each other, without any `GetResource`/`ReleaseResource` call in the code. The ceiling is the highest priority of the group; a task occupies it automatically when it starts running and releases it when it terminates, calls `Schedule` or `WaitEvent`.

Services used: Schedule, ActivateTask (the internal resource itself is declared in `config.yaml`, `internal_resources:`).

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
cd examples/15_internal_resources
make
make flash        # NUCLEO-C562RE connected through ST-LINK
```
The binary is in `build/examples/15_internal_resources/` (at the root of the project).

## Expected result
- **Green LED steadily on**: the example ran as expected.
- **LED blinking fast**: the sequence differs from the expected one (failure).
- **LED off**: the example did not finish (or the board is not flashed).

For the details, start the debugger (Cortex-Debug, `-m 1`) on `build/examples/15_internal_resources/15_internal_resources.elf`, let it run for a second, pause, and look at the variable **`Ex_LogBuf`** (character array). It must contain:

```
abHxBc
```

`a` - EX_B (priority 2) is activated but is in the same group as EX_A (priority 1): no preemption, `b` - EX_HIGH (priority 3) is above the group ceiling (2): it runs at once, `H` - back in EX_A, `x` - `Schedule()` releases the group: EX_B runs, `B` - EX_A continues, `c`. Without the internal resource the log would be `aBbHxc`.

## Try it
Remove `internal_resources:` from `config.yaml`: EX_B (priority 2) now preempts EX_A at the first `ActivateTask`.
