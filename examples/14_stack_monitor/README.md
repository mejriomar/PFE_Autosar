# 14 - Stack monitoring (canary)

## What this example shows
Each task has its own stack with a "canary" word at its end. At every task switch the OS checks that it is intact; otherwise it calls `ShutdownOS(E_OS_STACKFAULT)`. This is detection, not memory protection: it does not repair the damage but prevents running on with a corrupted stack.

Services used: stack_check (config), E_OS_STACKFAULT, ShutdownHook.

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
cd examples/14_stack_monitor
make
make flash        # NUCLEO-C562RE connected through ST-LINK
```
The binary is in `build/examples/14_stack_monitor/` (at the root of the project).

## Expected result
- **Green LED steadily on**: the example ran as expected.
- **LED blinking fast**: the sequence differs from the expected one (failure).
- **LED off**: the example did not finish (or the board is not flashed).

For the details, start the debugger (Cortex-Debug, `-m 1`) on `build/examples/14_stack_monitor/14_stack_monitor.elf`, let it run for a second, pause, and look at the variable **`Ex_LogBuf`** (character array). It must contain:

```
bHF
```

`b` - `H` the ShutdownHook is called - `F` the reason is E_OS_STACKFAULT.

## Try it
Set `stack_check: false`: no shutdown any more, the corruption goes unnoticed.
