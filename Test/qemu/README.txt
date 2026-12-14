Simulated Cortex-M33 (QEMU) checks, development aid only (needs qemu-system-arm and arm-none-eabi-gcc).

  bash Test/qemu/run_example.sh examples/01_tasks

Compiles one example with stubs for the clock/GPIO (ex_main.c), runs it on `qemu-system-arm -M mps2-an505`
and prints the event log followed by LED_ON(OK) when the expected sequence was produced.
qstart.c reproduces the startup of ST (PSPLIM = main stack limit), which is what once caused a HardFault.
