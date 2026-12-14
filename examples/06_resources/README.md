# 06 - Resources: immediate priority ceiling

## What this example shows
A resource protects a critical section shared between tasks. With the immediate priority ceiling protocol, the task that takes the resource is raised to the ceiling priority: no task sharing the resource can preempt it, so there is no deadlock and no priority inversion.

Services used: GetResource, ReleaseResource.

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
cd examples/06_resources
make
make flash        # NUCLEO-C562RE connected through ST-LINK
```
The binary is in `build/examples/06_resources/` (at the root of the project).

## Expected result
- **Green LED steadily on**: the example ran as expected.
- **LED blinking fast**: the sequence differs from the expected one (failure).
- **LED off**: the example did not finish (or the board is not flashed).

For the details, start the debugger (Cortex-Debug, `-m 1`) on `build/examples/06_resources/06_resources.elf`, let it run for a second, pause, and look at the variable **`Ex_LogBuf`** (character array). It must contain:

```
abHc
```

`a` - `b` (EX_HIGH is ready but could not preempt) - `H` right after `ReleaseResource` - `c`. Without the resource the log would be `aHbc`.

## Try it
Remove `GetResource`/`ReleaseResource` from EX_LOW (and the resource from config.yaml): `H` now comes before `b`.
