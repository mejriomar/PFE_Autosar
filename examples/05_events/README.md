# 05 - Events: WaitEvent, SetEvent, GetEvent, ClearEvent

## What this example shows
An extended task waits (WAITING) until an event arrives; it uses no CPU meanwhile. `SetEvent` wakes it up.

Services used: WaitEvent, SetEvent, GetEvent, ClearEvent, extended task.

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
cd examples/05_events
make
make flash        # NUCLEO-C562RE connected through ST-LINK
```
The binary is in `build/examples/05_events/` (at the root of the project).

## Expected result
- **Green LED steadily on**: the example ran as expected.
- **LED blinking fast**: the sequence differs from the expected one (failure).
- **LED off**: the example did not finish (or the board is not flashed).

For the details, start the debugger (Cortex-Debug, `-m 1`) on `build/examples/05_events/05_events.elf`, let it run for a second, pause, and look at the variable **`Ex_LogBuf`** (character array). It must contain:

```
wsgepz
```

`w` EX_WAITER waits - `s` the sender starts - `g` event GO received - `e` - `p` event STOP received (EX_WAITER ends) - `z` end of the sender.

## Try it
Send `EV_GO | EV_STOP` with a single `SetEvent`: EX_WAITER receives both at once (`g` and `p` back to back).
