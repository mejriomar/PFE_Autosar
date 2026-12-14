# 11 - Autostart and application mode

## What this example shows
Tasks and alarms can start by themselves at `StartOS`, depending on the application mode (`OSDEFAULTAPPMODE` here). `GetActiveApplicationMode` tells which mode the OS runs in.

Services used: autostart (task and alarm), GetActiveApplicationMode, StartOS.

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
cd examples/11_autostart_appmode
make
make flash        # NUCLEO-C562RE connected through ST-LINK
```
The binary is in `build/examples/11_autostart_appmode/` (at the root of the project).

## Expected result
- **Green LED steadily on**: the example ran as expected.
- **LED blinking fast**: the sequence differs from the expected one (failure).
- **LED off**: the example did not finish (or the board is not flashed).

For the details, start the debugger (Cortex-Debug, `-m 1`) on `build/examples/11_autostart_appmode/11_autostart_appmode.elf`, let it run for a second, pause, and look at the variable **`Ex_LogBuf`** (character array). It must contain:

```
IamT
```

`I` Init (priority 5) - `a` EX_AUTO started by itself - `m` the active mode is OSDEFAULTAPPMODE - `T` the autostart alarm activated EX_LATE at 20 ms.

## Try it
Set `autostart: false` for EX_AUTO: `a` and `m` disappear.
