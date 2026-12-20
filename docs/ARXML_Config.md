# ARXML configuration (ECUC values)

`cfggen` accepts the configuration either as YAML or as AUTOSAR ARXML
(`ECUC-MODULE-CONFIGURATION-VALUES`). The ARXML reader (`Tools/cfggen/arxml.py`) builds the
same dictionary as the YAML loader, so the JSON schema, the semantic checks and the
templates are shared: **the generated C is identical** for the same configuration.

```
make CONFIG=Config/arxml/config_default.arxml            # build from ARXML
python Tools/cfggen/cfggen.py --config x.arxml --out gen # generate only
python Tools/cfggen/cfggen.py --config x.yaml --export-arxml x.arxml   # YAML -> ARXML
```

`Config/arxml/` and `examples/*/config.arxml` were produced by `--export-arxml`.
`Test/cfggen/test_arxml.py` checks, for the 17 examples, both configs and the test config,
that YAML -> C and YAML -> ARXML -> C give the same files.

## Definition paths

All five modules (Os, Mcu, Port, Dio, Det) use the **official** names of
`AUTOSAR_CP_MOD_ECUConfigurationParameters` R26-11 under `/AUTOSAR/EcucDefs/<Module>`, and every
mandatory parameter is written. What the official definitions do not have (STM32 pin attributes,
clock source, task entry function...) is written as **vendor parameters** under
`/Sujet1/EcucDefs/<Module>/...`. The reader takes the vendor parameter when it is present and
falls back on the official one, so a file written by hand or by a tool with only the official
parameters still loads (for pins: DIO mode only; direction and level come from `PortPinDirection`
and `PortPinLevelValue`).

`Tools/cfggen/ecuc_validate.py` checks a file against the official definitions (existence, DEST,
parent, enumeration literals, ranges, multiplicities):

```
python Tools/cfggen/ecuc_validate.py Config/arxml/config_default.arxml \
       AUTOSAR_CP_MOD_ECUConfigurationParameters.arxml
ECUC_DEFS=<path to that file> python Test/cfggen/test_arxml.py     # also runs the validator tests
```

The definitions file is not bundled with the project (AUTOSAR licence): download it from AUTOSAR.
Values are matched on the last segment of `DEFINITION-REF`, references on the last segment of
the target path.

## Mapping (Mcu, Port, Dio, Det)

| YAML | ECUC |
|---|---|
| `target` | Mcu / McuGeneralConfiguration / `McuTarget` (vendor) |
| `det.dev_error_detect`, `det.buffer_size` | Det / DetGeneral / `DetDevErrorDetect`, `DetBufferSize` (vendor; the official DetGeneral is empty). The flag is also written to `McuDevErrorDetect`, `PortDevErrorDetect`, `DioDevErrorDetect` |
| `mcu.clock.sysclk_hz` | McuModuleConfiguration / McuClockSettingConfig / McuClockReferencePoint / `McuClockReferencePointFrequency` |
| `mcu.clock.source`, `hse_hz` | McuClockSettingConfig / `McuClockSource`, `McuHseHz` (vendor) |
| `port.pins[]` | PortConfigSet / PortContainer / `PortPin` (container name = pin name). Official: `PortPinId` (index), `PortPinDirection`, `PortPinDirectionChangeable`, `PortPinInitialMode`, `PortPinLevelValue`, `PortPinMode`, `PortPinModeChangeable`. Vendor: `PortPinPin` (e.g. PA5), `PortPinGpioMode` (input/output/alternate/analog), `PortPinOutputType`, `PortPinSpeed`, `PortPinPull`, `PortPinInitLevel`, `PortPinAlternateFunction` |
| `dio.channels[]` | DioConfig / `DioPort` (`DioPortId` = port letter, A = 0) / `DioChannel` (`DioChannelId` = pin number; container name = channel name); vendor reference `DioChannelPortPinRef` to the Port pin |

## Mapping (Os)

| YAML | ECUC container / parameter |
|---|---|
| `tick_hz` | OsOS / `OsTickHz` (extra) |
| `stack_check` | OsOS / `OsStackMonitoring` |
| `hooks.*` | OsOS / OsHooks / `OsStartupHook`, `OsShutdownHook`, `OsErrorHook`, `OsPreTaskHook`, `OsPostTaskHook` |
| `app_modes`, `events` | `OsAppMode`, `OsEvent` containers (the event mask is assigned by order) |
| `counters` | `OsCounter` (`OsCounterMaxAllowedValue`, `OsCounterMinCycle`, `OsCounterTicksPerBase`); `OS_COUNTER_SYSTEM` is predefined and ignored on import |
| task | `OsTask`: `OsTaskPriority`, `OsTaskActivation`, `OsTaskSchedule` (FULL/NON), `OsTaskEventRef`, `OsTaskResourceRef`, sub-container `OsTaskAutostart`/`OsTaskAppModeRef`; extra: `OsTaskEntryName`, `OsTaskStackWords` |
| resources | `OsResource` + `OsResourceProperty` (STANDARD/INTERNAL); the users are listed by `OsTaskResourceRef` / `OsIsrResourceRef` |
| ISR | `OsIsr`: `OsIsrCategory`; extra: `OsIsrIrq`, `OsIsrVector`, `OsIsrPriority` |
| alarm | `OsAlarm`: `OsAlarmCounterRef`, `OsAlarmAction` (ActivateTask / SetEvent / Callback / IncrementCounter), `OsAlarmAutostart` |
| schedule table | `OsScheduleTable`: Duration, Repeating, CounterRef, `OsScheduleTableAutostart`, `OsScheduleTableExpiryPoint` with `OsScheduleTableTaskActivation` / `OsScheduleTableEventSetting` |

## Known limits

- The schema `AUTOSAR_00055.xsd` was not available: files are **not validated against the XSD**.
  They are checked against the official ECUC *definitions* instead (`ecuc_validate.py`), and the
  structure follows TPS_ECUConfiguration (listings 2.27-2.29).
- Written for each file and ignored on import (SC1 constants): `OsScalabilityClass`, `OsStatus`
  (EXTENDED), `OsUse*`, `McuNumberOfMcuModes`, `McuClockSrcFailureNotification`, Port mode
  parameters other than DIO / ADC. `OsStatus` is always EXTENDED because the OS has no
  standard/extended switch yet.
- An alarm that is not auto-started cannot keep `offset` / `cycle` (they only exist under
  `OsAlarmAutostart`); the generated tables then hold 0 for them, with no runtime effect.
- `OsResourceProperty = LINKED`, `SYNCHRON` schedule tables and multi-core / application /
  protection containers are not supported (outside SC1) and are rejected or ignored.
- The event mask `OsEventMask` is not written: masks are assigned by order of declaration.
- Resource order inside a resource follows the task order of the file.
