# 13 - ShutdownOS and ShutdownHook

## What this example shows
`ShutdownOS(code)` stops the OS cleanly: it calls `ShutdownHook(code)` and then stops (no task runs any more). The code says why (`E_OK` = requested shutdown; the OS itself uses `E_OS_STACKFAULT`, etc.).

Services used: ShutdownOS, ShutdownHook.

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
cd examples/13_shutdown
make
make flash        # NUCLEO-C562RE connected through ST-LINK
```
The binary is in `build/examples/13_shutdown/` (at the root of the project).

## Expected result
- **Green LED steadily on**: the example ran as expected.
- **LED blinking fast**: the sequence differs from the expected one (failure).
- **LED off**: the example did not finish (or the board is not flashed).

For the details, start the debugger (Cortex-Debug, `-m 1`) on `build/examples/13_shutdown/13_shutdown.elf`, let it run for a second, pause, and look at the variable **`Ex_LogBuf`** (character array). It must contain:

```
sH0
```

`s` - `H` the hook is called - `0` the reason is E_OK. The LED stays on, then nothing runs any more (expected).

## Try it
Call `ShutdownOS(E_OS_VALUE)`: the hook receives E_OS_VALUE (the `0` disappears from the log: adapt the verdict).
