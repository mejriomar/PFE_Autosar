# 16 - Interrupt service routine, category 2

## What this example shows
A category 2 ISR is an interrupt routine under the control of the OS: it may call `ActivateTask`, `SetEvent`, `GetResource`..., and when it returns the OS reschedules. It is declared in `config.yaml` (`isrs:`); the generator creates the vector wrapper (`EXTI0_IRQHandler`), and `StartOS` sets the NVIC priority and enables it. At the end of the ISR the OS checks that no resource is held and that interrupts are enabled again. A category 1 ISR (`category: 1`) is the vector itself, runs at priority 0 and must not call the OS.

Services used: ISR(), ActivateTask, GetResource, ReleaseResource from an ISR; a resource shared between a task and the ISR (`resources:` with `isrs:`).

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
cd examples/16_isr_category2
make
make flash        # NUCLEO-C562RE connected through ST-LINK
```
The binary is in `build/examples/16_isr_category2/` (at the root of the project).

## Expected result
- **Green LED steadily on**: the example ran as expected.
- **LED blinking fast**: the sequence differs from the expected one (failure).
- **LED off**: the example did not finish (or the board is not flashed).

For the details, start the debugger (Cortex-Debug, `-m 1`) on `build/examples/16_isr_category2/16_isr_category2.elf`, let it run for a second, pause, and look at the variable **`Ex_LogBuf`** (character array). It must contain:

```
aIHb
```

`a` - the task triggers the interrupt by software (`NVIC_SetPendingIRQ`), `I` - the ISR runs, takes and releases `RES_ISR` and activates EX_HIGH, `H` - the ISR has returned: EX_HIGH (priority 3) preempts the interrupted task, `b` - EX_LOW continues.

A resource shared with an ISR also masks the category 2 interrupts while a task holds it (BASEPRI). That masking is covered by the host tests; it is not shown by this example, because the QEMU model has only 3 priority bits.

## Try it
Remove the `isrs:` list from the resource and run again: `GetResource` in the ISR returns `E_OS_ACCESS` (the ISR is not configured for it).
