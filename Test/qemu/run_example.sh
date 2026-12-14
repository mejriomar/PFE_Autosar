#!/bin/bash
# Run one example on QEMU (Cortex-M33, mps2-an505) with stubs for clock/GPIO. Needs: qemu-system-arm, arm-none-eabi-gcc.
#   Test/qemu/run_example.sh examples/01_tasks
# Prints the event log and "LED_ON(OK)" when the example reached its expected sequence.
set -e
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; cd "$ROOT"
EX="${1:?usage: run_example.sh examples/NN_name}"; NAME="$(basename "$EX")"
OUT="build/qemu/$NAME"; mkdir -p "$OUT"
python3 Tools/cfggen/cfggen.py --config "$EX/config.yaml" --out "$OUT/gen" >/dev/null
INC="-IApp -IBsw/Common -IBsw/Det -IBsw/SchM -IBsw/EcuM -IBsw/Os -IMcal/Mcu -IMcal/Port -IMcal/Dio -I$OUT/gen -Iexamples/common -isystem Stm32/CMSIS/Core/Include -isystem Stm32/Device/Include -isystem Stm32/Drivers/Include"
arm-none-eabi-gcc -mcpu=cortex-m33 -mthumb -mfloat-abi=hard -mfpu=fpv5-sp-d16 -std=gnu11 -Os -g -DSTM32C562xx $INC -nostartfiles \
  -T Test/qemu/q.ld -Wl,--gc-sections Test/qemu/qstart.c Test/qemu/ex_main.c "$EX/main.c" "$EX/app.c" examples/common/Ex_Log.c \
  Bsw/Det/Det.c Bsw/SchM/SchM.c Bsw/Os/Os.c Bsw/Os/Os_Alarm.c Bsw/Os/Os_SchedTbl.c Bsw/Os/Os_Port_Stm32.c "$OUT/gen/Os_Lcfg.c" -o "$OUT/q.elf"
timeout "${QEMU_TIMEOUT:-6}" qemu-system-arm -M mps2-an505 -cpu cortex-m33 -nographic -semihosting-config enable=on,target=native \
  -kernel "$OUT/q.elf" -monitor none -serial none 2>&1 | head -c 400 | tr -d '~' || true
echo
