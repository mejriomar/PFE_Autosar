# Subject 1 - AUTOSAR-like system base - Version 0 (STM32C562RE / NUCLEO-C562RE)

Target: **NUCLEO-C562RE** (STM32C562RE, Cortex-M33 + FPU, 512 KB flash, 128 KB RAM).
Clock: HSE 24 MHz -> PSI -> 144 MHz. LED LD1 = PA5, button B1 = PC13.
All register accesses of the MCAL drivers (Mcu, Port, Dio) go through the **ST LL API** (`stm32c5xx_ll_rcc/flash/gpio/bus.h`); no HAL, no direct register access. Only the CMSIS core functions (SysTick, WFI, PRIMASK, `NVIC_SystemReset`) are outside LL. ST files are vendored unmodified (see `Stm32/VENDORED.md`).

## Contents
```
App/            main.c, demonstration tasks (100 ms LED)
Bsw/            Common (types), SchM, Det, EcuM, Os (preemptive AUTOSAR-OS-SC1-style kernel)
Mcal/           Mcu, Port, Dio (STM32C5)
Tools/cfggen/   configuration generator (YAML + JSON schema + Jinja2 -> C/H), devices/stm32c562re.yaml
Config/         yaml/ (default, alternative, 4 invalid), Generated/ (output)
Stm32/          CMSIS core, headers/startup/system/linker of the STM32C5 DFP (ST)
Test/           C host tests (simulated registers), Python generator tests, QEMU helper (Test/qemu)
examples/       one self-contained example per OS feature (own main.c, config, Makefile, README)
docs/           OS interface contract (Subject 2), SWS conformity status, sequence diagrams (docs/diagrams)
```

## Commands
| Command | Effect |
|---|---|
| `make gen` | regenerate Config/Generated from Config/yaml/config_default.yaml |
| `make` | build the firmware -> build/s1_v0.elf / .bin (`make CONFIG=Config/yaml/config_alt.yaml` for the other configuration) |
| `make test` | layering check + host tests + generator tests |
| `make flash` | `STM32_Programmer_CLI -c port=SWD -w build/s1_v0.elf -v -rst` (STM32CubeProgrammer required) |

Requirements: `gcc-arm-none-eabi` (tested with 13.2.1), `gcc`, `make`, Python 3 with `pyyaml`, `jinja2`, `jsonschema`.
Expected behaviour: the green LED LD1 toggles every 100 ms.

## Configuration GUI

`pip install -r Tools/cfggen/requirements-gui.txt` then `make gui` (PyQt6 editor with live validation). See [docs/GUI.md](docs/GUI.md).

## ARXML configuration

The configuration can also be given as ARXML (ECUC values): `make CONFIG=Config/arxml/config_default.arxml`. See [docs/ARXML_Config.md](docs/ARXML_Config.md).

## Build with CMake + Ninja (alternative to make)
`CMakeLists.txt`, `CMakePresets.json` and `cmake/arm-none-eabi.cmake` build the same firmware; the Makefile is kept. Same flags, same sources: the ELF size is identical (text 6152 / data 8 / bss 5616 for the default application).
```
cmake --preset target                      # configure (Ninja, ARM toolchain)
cmake --build --preset target              # build -> build/cmake-target/s1_v0.elf (+ .bin, size)
cmake --build build/cmake-target --target flash
cmake --preset target -DCONFIG=Config/yaml/config_alt.yaml     # another configuration
cmake --preset target -DEXAMPLE=17_schedule_tables             # an example (use another build dir, e.g. -B build/ex17)
cmake --preset host-tests && cmake --build --preset host-tests && ctest --preset host-tests   # PC tests + generator tests
```
The generator is run with `python` (like the Makefile), falling back to `python3`; to force one, add `-DPython3_EXECUTABLE=<path>`. `make check-layering` (architecture rules) is not part of ctest yet.

## Status per module
| Module | v0 functions | Host tests |
|---|---|---|
| Det | ring buffer, hook, read-out | yes |
| SchM | nested critical sections (PRIMASK) | via Det/Dio |
| Mcu | HSE -> PSI -> SYSCLK, bounded timeouts, reset cause (RCC_RSR), reset | yes (simulated clock model + injected faults) |
| Port | pin init (MODER last), SetPinDirection | yes |
| Dio | channel Read/Write/Flip (atomic BSRR) | yes |
| EcuM | Init / StartupTwo / states, error -> DET | yes |
| Os | single-core AUTOSAR-OS-SC1-style kernel: basic/extended tasks, preemption (PendSV), events, resources, counters/alarms, hooks, stack monitoring (see `docs/Os_SWS_Conformity.md`) | yes (19 tests + stack tests, ucontext port) |
| OS examples | `examples/NN_name/`: one self-contained example per OS feature (code, config, Makefile, README) | QEMU + target build |
| cfggen | validation (pin conflicts, AF, clock limits, OS references) | yes |

## Where the C5 values come from
- Clock sequence, 4 wait states at 144 MHz, programming delay 2, PA5/PC13: ST examples `hal/gpio/toggle` and `hal/gpio/exti` for NUCLEO-C562RE (STM32CubeC5).
- Bit values and LL functions: original ST files (`stm32c562xx.h`, LL), unmodified; Port.c checks with `_Static_assert` that the PORT_* constants equal the LL_GPIO_* constants.
- Programming delay versus flash frequency: comments of `stm32c5xx_ll_flash.h`.

## Deviations from AUTOSAR (accepted)
- `Dio_Init` exists (AUTOSAR has none); no Dio ports or groups in v0.
- Os: SC1 subset only (schedule tables without synchronisation; no OS-Applications, protection, multicore); service ids follow the SWS R26-11 for the AUTOSAR services (`docs/Os_SWS_Conformity.md`).
- The Port module enables the GPIO clock. The names `Mcu_GetPllStatus`/`DistributePllClock` designate the PSI here.
- No RTE, no Com, no formal category 1/2 ISRs.
