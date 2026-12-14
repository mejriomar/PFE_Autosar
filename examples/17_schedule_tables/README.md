# 17 - Schedule tables

## What this example shows
A schedule table is a static list of expiry points on a counter. Each expiry point has an offset from the start of the table and activates tasks (or sets events). It is declared in `config.yaml` (`schedule_tables:`); the OS drives it from the counter tick. A single-shot table stops at the end of its duration, a repeating one (`repeating: true`) restarts. `NextScheduleTable(From, To)` chains a second table that starts exactly when the first one ends.

Here `ST_FIRST` (duration 6) activates EX_A at +0, EX_B at +2, EX_C at +4; `ST_SECOND` (duration 3) is chained and activates EX_D at +1.

Services used: StartScheduleTableRel, NextScheduleTable, GetScheduleTableStatus. Not implemented: explicit synchronisation (SyncScheduleTable, StartScheduleTableSynchron).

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
cd examples/17_schedule_tables
make
make flash        # NUCLEO-C562RE connected through ST-LINK
```
The binary is in `build/examples/17_schedule_tables/` (at the root of the project).

## Expected result
- **Green LED steadily on**: the example ran as expected.
- **LED blinking fast**: the sequence differs from the expected one (failure).
- **LED off**: the example did not finish (or the board is not flashed).

For the details, start the debugger (Cortex-Debug, `-m 1`) on `build/examples/17_schedule_tables/17_schedule_tables.elf`, let it run for a second, pause, and look at the variable **`Ex_LogBuf`** (character array). It must contain:

```
ABCD
```

The table starts one tick after `Ex_Init`: A at tick 1, B at tick 3, C at tick 5. ST_FIRST ends at tick 7, ST_SECOND starts there and D runs at tick 8.

## Try it
Add `repeating: true` to `ST_FIRST` and remove `NextScheduleTable`: A, B, C then repeat every 6 ticks (the verdict is never reached, watch `Ex_LogBuf`).
