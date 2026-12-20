# Configuration GUI (PyQt6)

```
pip install -r Tools/cfggen/requirements-gui.txt
python Tools/cfggen/gui.py [Config/yaml/config_default.yaml | x.arxml]     # or: make gui CONFIG=...
```

The tool edits the same configuration that `cfggen` reads. Nothing is checked twice: the
**Problems** panel shows the JSON-schema and semantic messages of `cfggen` itself, refreshed
250 ms after each edit, so a configuration shown as valid is accepted by `make`.

| Tab | Content |
|---|---|
| General | target, Det flags, Mcu clock (source, `hse_hz`, `sysclk_hz`) |
| Port / Dio | pin table (mode, output type, speed, pull, AF, init) and Dio channels (pin names from the Port tab) |
| Os | `tick_hz`, stack check, hooks, application modes, events |
| Tasks, Alarms, Counters, ISRs | one row per object; enumerations and names (tasks, events, counters) are drop-down lists you can also type in |
| Resources | standard and internal resources (task and ISR lists as `a, b`) |
| Schedule tables | tables on top, expiry points of the selected table below (actions: `TASK` or `TASK:EVENT`, comma separated) |

- **File > Open / Save / Save as**: YAML or ARXML (ECUC values), chosen by the extension.
- **Generate C files** (toolbar button or Ctrl+G): validates, saves the configuration file, and writes the nine generated files in one step, into `gen/` next to an example config or `Config/Generated` otherwise. **Generate C files to...** (Ctrl+Shift+G) lets you choose the folder.
- The right-hand **Preview** shows the current configuration as YAML or ARXML.
- Add / Remove / Up / Down act on the selected row. An empty optional cell removes the key.
- A value typed in the wrong type (for example text in a priority) is kept as typed and reported
  by the schema check.

Limits: no undo (use the files in git), and the device description is read from
`Tools/cfggen/devices/stm32c562re.yaml` only. Tests: `Test/cfggen/test_gui.py` (offscreen,
skipped without PyQt6).

## Using it with the examples

`make gui CONFIG=examples/17_schedule_tables/config.yaml` (or open the file from File > Open).
Each example has its `config.yaml` (used by the example Makefile) and an equivalent
`config.arxml`. Edit, Ctrl+S, then Generate: the proposed folder is the example's own `gen/`.
Build and run the example as before (`make -C examples/17_schedule_tables`). Saving an `.arxml`
does not change the `config.yaml` that the example Makefile reads: save the YAML, or call
`make CONFIG=...arxml` yourself.
