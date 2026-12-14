# 10 - Hooks and error handling: ErrorHook, PreTaskHook, PostTaskHook

## What this example shows
Every OS service returns a `StatusType`; in addition, `ErrorHook` is called for any failure (`OSErrorGetServiceId()` tells which service). `PreTaskHook` / `PostTaskHook` surround each task execution. A task that forgets `TerminateTask` is detected (`E_OS_MISSINGEND`) and cleaned up.

Services used: ErrorHook, OSErrorGetServiceId, PreTaskHook, PostTaskHook, E_OS_ID / E_OS_NOFUNC / E_OS_MISSINGEND.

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
cd examples/10_hooks_errors
make
make flash        # NUCLEO-C562RE connected through ST-LINK
```
The binary is in `build/examples/10_hooks_errors/` (at the root of the project).

## Expected result
- **Green LED steadily on**: the example ran as expected.
- **LED blinking fast**: the sequence differs from the expected one (failure).
- **LED off**: the example did not finish (or the board is not flashed).

For the details, start the debugger (Cortex-Debug, `-m 1`) on `build/examples/10_hooks_errors/10_hooks_errors.elf`, let it run for a second, pause, and look at the variable **`Ex_LogBuf`** (character array). It must contain:

```
ANrMP
```

`A` ActivateTask with a wrong identifier - `N` ReleaseResource without GetResource - `r` EX_RET runs - `M` it forgot TerminateTask - `P` the Pre/Post hooks were called.

## Try it
Add `(void)GetTaskState(EX_MAIN, NULL_PTR);`: `E_OS_VALUE` makes the log receive a `?`.
