# 12 - Interrupt control

## What this example shows
Three mechanisms: `Disable/EnableAllInterrupts` (simple, not nestable), `Suspend/ResumeAllInterrupts` and `Suspend/ResumeOSInterrupts` (nestable: interrupts are only restored at the last `Resume`). While interrupts are masked, the OS does not switch tasks.

Services used: Disable/EnableAllInterrupts, Suspend/ResumeAllInterrupts, Suspend/ResumeOSInterrupts.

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
cd examples/12_interrupt_control
make
make flash        # NUCLEO-C562RE connected through ST-LINK
```
The binary is in `build/examples/12_interrupt_control/` (at the root of the project).

## Expected result
- **Green LED steadily on**: the example ran as expected.
- **LED blinking fast**: the sequence differs from the expected one (failure).
- **LED off**: the example did not finish (or the board is not flashed).

For the details, start the debugger (Cortex-Debug, `-m 1`) on `build/examples/12_interrupt_control/12_interrupt_control.elf`, let it run for a second, pause, and look at the variable **`Ex_LogBuf`** (character array). It must contain:

```
DSOxH
```

`D` the tick is frozen during `DisableAllInterrupts` - `S` same with two nested `Suspend` and a single `Resume` - `O` same with `SuspendOSInterrupts` - `x` EX_HIGH is ready but waits - `H` it runs as soon as `EnableAllInterrupts` is called.

## Try it
Remove one of the two `SuspendAllInterrupts`: the `S` must stay; remove the final `ResumeAllInterrupts`: the tick never comes back (the system freezes!).
