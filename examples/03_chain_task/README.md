# 03 - ChainTask: terminate and chain

## What this example shows
`ChainTask(t)` terminates the calling task and activates `t` in a single operation. Code placed after the call is never executed.

Services used: ChainTask.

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
cd examples/03_chain_task
make
make flash        # NUCLEO-C562RE connected through ST-LINK
```
The binary is in `build/examples/03_chain_task/` (at the root of the project).

## Expected result
- **Green LED steadily on**: the example ran as expected.
- **LED blinking fast**: the sequence differs from the expected one (failure).
- **LED off**: the example did not finish (or the board is not flashed).

For the details, start the debugger (Cortex-Debug, `-m 1`) on `build/examples/03_chain_task/03_chain_task.elf`, let it run for a second, pause, and look at the variable **`Ex_LogBuf`** (character array). It must contain:

```
ABC
```

`A`, `B`, `C` follow each other. The `x` placed after `ChainTask` never appears.

## Try it
Replace `ChainTask(EX_B)` with `ActivateTask(EX_B); TerminateTask();`: same result, but two calls.
