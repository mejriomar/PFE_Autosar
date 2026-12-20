# Sujet 1 v0 - AUTOSAR-like socle for STM32C562RE (NUCLEO-C562RE)
#
#   make                build the firmware (generates the configuration first)
#   make gen            regenerate Config/Generated from CONFIG
#   make test           host unit tests + generator tests + layering check
#   make check-stub     verify the host register stub against the real CMSIS header
#   (examples/NN_name/ have their own Makefile and only *use* the variables APP_MAIN, APP_TASKS,
#    EXTRA_SRCS, EXTRA_INC, EXTRA_DEFS, CONFIG, BUILD, GEN, PROJECT; this Makefile does not know them)
#   make flash          flash build/s1_v0.elf with STM32CubeProgrammer CLI (ST-LINK)
#   make clean
#
#   make CONFIG=Config/yaml/config_alt.yaml     build with another configuration

.DEFAULT_GOAL := all
PROJECT ?= s1_v0
BUILD   ?= build
CONFIG  ?= Config/yaml/config_default.yaml
GEN     ?= Config/Generated
PYTHON  ?= python
CFGGEN  := $(PYTHON) Tools/cfggen/cfggen.py

# ---------------------------------------------------------------- target build
CROSS   := arm-none-eabi-
CC      := $(CROSS)gcc
OBJCOPY := $(CROSS)objcopy
SIZE    := $(CROSS)size

CPU     := -mcpu=cortex-m33 -mthumb -mfloat-abi=hard -mfpu=fpv5-sp-d16
# __INITIAL_SP / __STACK_LIMIT: symbols expected by ST's startup file, provided by the linker script
EXTRA_DEFS ?=
EXTRA_INC  ?=
EXTRA_SRCS ?=
DEFS    := -DSTM32C562xx -D__INITIAL_SP=__StackTop -D__STACK_LIMIT=__StackLimit $(EXTRA_DEFS)
WARN    := -Wall -Wextra -Wshadow -Wundef -Wcast-align -Wstrict-prototypes -Werror
CFLAGS  := $(CPU) -std=gnu11 -Os -g3 $(WARN) -ffunction-sections -fdata-sections $(DEFS)

INCS := -IApp -IBsw/Common -IBsw/Det -IBsw/SchM -IBsw/EcuM -IBsw/Os \
        -IMcal/Mcu -IMcal/Port -IMcal/Dio -I$(GEN) \
        -isystem Stm32/CMSIS/Core/Include -isystem Stm32/Device/Include -isystem Stm32/Drivers/Include \
        $(EXTRA_INC)

APP_TASKS ?= App/App_Tasks.c
APP_MAIN  ?= App/main.c
SRCS := $(APP_MAIN) $(APP_TASKS) $(EXTRA_SRCS) \
        Bsw/Det/Det.c Bsw/SchM/SchM.c Bsw/EcuM/EcuM.c \
        Bsw/Os/Os.c Bsw/Os/Os_Alarm.c Bsw/Os/Os_SchedTbl.c Bsw/Os/Os_Port_Stm32.c \
        Mcal/Mcu/Mcu.c Mcal/Port/Port.c Mcal/Dio/Dio.c \
        $(GEN)/Mcu_PBcfg.c $(GEN)/Port_PBcfg.c $(GEN)/Dio_PBcfg.c $(GEN)/Os_Lcfg.c \
        Stm32/Device/Source/system_stm32c5xx.c Stm32/Device/Source/startup_stm32c562xx.c
ASMS :=

OBJDIR := $(BUILD)/obj
OBJS := $(addprefix $(OBJDIR)/,$(SRCS:.c=.o)) $(addprefix $(OBJDIR)/,$(ASMS:.s=.o))
LDFLAGS := $(CPU) -T Stm32/Linker/stm32c562xe_flash.ld --specs=nano.specs --specs=nosys.specs \
           -Wl,--gc-sections -Wl,-Map=$(BUILD)/$(PROJECT).map

GENERATED := $(GEN)/Det_Cfg.h $(GEN)/Mcu_Cfg.h $(GEN)/Mcu_PBcfg.c $(GEN)/Port_Cfg.h \
             $(GEN)/Port_PBcfg.c $(GEN)/Dio_Cfg.h $(GEN)/Dio_PBcfg.c $(GEN)/Os_Cfg.h $(GEN)/Os_Lcfg.c

.PHONY: all gen test test-host test-gen check-layering check-stub flash clean

all: $(BUILD)/$(PROJECT).elf $(BUILD)/$(PROJECT).bin
	$(SIZE) $(BUILD)/$(PROJECT).elf

gen:
	$(CFGGEN) --config $(CONFIG) --out $(GEN)

# Remember which configuration file the generated code comes from, so that
# `make CONFIG=other.yaml` regenerates even if the files are newer.
CONFIG_STAMP := $(GEN)/.config_used
.PHONY: FORCE
FORCE:
$(CONFIG_STAMP): FORCE
	@mkdir -p $(GEN)
	@echo "$(CONFIG)" | cmp -s - $@ || echo "$(CONFIG)" > $@

# Regenerate whenever the configuration, the tool or a template changes.
$(GENERATED): $(CONFIG) $(CONFIG_STAMP) Tools/cfggen/cfggen.py $(wildcard Tools/cfggen/templates/*.j2) \
              Tools/cfggen/devices/stm32c562re.yaml Tools/cfggen/schema/config.schema.json
	$(CFGGEN) --config $(CONFIG) --out $(GEN)

$(OBJDIR)/%.o: %.c $(GENERATED)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(INCS) -c $< -o $@

# Vendored ST files are compiled unmodified, without -Werror
$(OBJDIR)/Stm32/%.o: CFLAGS := $(CPU) -std=gnu11 -Os -g3 -Wall -ffunction-sections -fdata-sections $(DEFS)

$(OBJDIR)/%.o: %.s
	@mkdir -p $(dir $@)
	$(CC) $(CPU) -x assembler-with-cpp -c $< -o $@

$(BUILD)/$(PROJECT).elf: $(OBJS)
	$(CC) $(OBJS) $(LDFLAGS) -o $@

$(BUILD)/$(PROJECT).bin: $(BUILD)/$(PROJECT).elf
	$(OBJCOPY) -O binary $< $@

flash: $(BUILD)/$(PROJECT).elf
	STM32_Programmer_CLI -c port=SWD -w $< -v -rst

# ------------------------------------------------------------------ host tests
HOST_CC    := gcc
TEST_GEN   := $(BUILD)/test_gen
TEST_CONF  := Test/config/config_test.yaml
HOST_FLAGS := -std=gnu11 -g -Wall -Wextra -Wshadow -Wundef -Werror -DSTM32C562xx -DUNIT_TEST -DMCU_TIMEOUT_LOOPS=1000UL \
              -DECUM_PLL_LOCK_TIMEOUT=1000UL
# Test/host/stub must come first: its core_cm33.h and stm32c5xx.h wrapper make the REAL ST device
# header and the REAL LL drivers (Stm32/Device, Stm32/Drivers) usable on the PC.
HOST_INCS  := -ITest/host/stub -ITest/host -IBsw/Common -IBsw/Det -IBsw/SchM -IBsw/EcuM -IBsw/Os \
              -IMcal/Mcu -IMcal/Port -IMcal/Dio -I$(TEST_GEN) \
              -isystem Stm32/Device/Include -isystem Stm32/Drivers/Include
STUB       := Test/host/stub/stm32c5xx_stub.c

DET_SRC  := Bsw/Det/Det.c Bsw/SchM/SchM.c
TESTS    := test_det test_dio test_port test_mcu test_os test_ecum

$(TEST_GEN)/Det_Cfg.h: $(TEST_CONF) Tools/cfggen/cfggen.py $(wildcard Tools/cfggen/templates/*.j2)
	$(CFGGEN) --config $(TEST_CONF) --out $(TEST_GEN)

$(BUILD)/test_det:  Test/host/test_det.c  $(DET_SRC) $(STUB)
$(BUILD)/test_dio:  Test/host/test_dio.c  Mcal/Dio/Dio.c $(TEST_GEN)/Dio_PBcfg.c $(DET_SRC) $(STUB)
$(BUILD)/test_port: Test/host/test_port.c Mcal/Port/Port.c $(TEST_GEN)/Port_PBcfg.c $(DET_SRC) $(STUB)
$(BUILD)/test_mcu:  Test/host/test_mcu.c  Mcal/Mcu/Mcu.c $(TEST_GEN)/Mcu_PBcfg.c $(DET_SRC) $(STUB)
$(BUILD)/test_os:   Test/host/test_os.c   Bsw/Os/Os.c Bsw/Os/Os_Alarm.c Bsw/Os/Os_SchedTbl.c Test/host/Os_Port_Host.c \
                    $(TEST_GEN)/Os_Lcfg.c $(DET_SRC) $(STUB)
$(BUILD)/test_ecum: Test/host/test_ecum.c Bsw/EcuM/EcuM.c Mcal/Mcu/Mcu.c Mcal/Port/Port.c Mcal/Dio/Dio.c \
                    $(TEST_GEN)/Mcu_PBcfg.c $(TEST_GEN)/Port_PBcfg.c $(TEST_GEN)/Dio_PBcfg.c $(DET_SRC) $(STUB)

$(addprefix $(BUILD)/,$(TESTS)): $(TEST_GEN)/Det_Cfg.h
	@mkdir -p $(BUILD)
	$(HOST_CC) $(HOST_FLAGS) $(HOST_INCS) $(filter %.c,$^) -o $@

test-host: $(addprefix $(BUILD)/,$(TESTS))
	@fail=0; for t in $(TESTS); do echo "== $$t"; $(BUILD)/$$t || fail=1; done; \
	if [ $$fail -ne 0 ]; then echo "HOST TESTS FAILED"; exit 1; else echo "HOST TESTS PASSED"; fi

test-gen:
	$(PYTHON) -I -m unittest discover -s Test/cfggen -p 'test_*.py' -v

# Architecture rules: no HAL anywhere; ST LL drivers only in Mcal/ (and generated Mcal config);
# no STM32 header in the application; no direct register access in Mcal/ or Bsw/ (LL calls only).
REGS := (MODER|OTYPER|OSPEEDR|PUPDR|IDR|ODR|BSRR|BRR|AFR|CR1|CR2|CFGR1|CFGR2|AHB2ENR|RSR|ACR)
check-layering:
	@echo "== layering"; ok=1; \
	if grep -rnE 'stm32c5xx_hal|HAL_' App Bsw Mcal; then echo "FAIL: HAL used"; ok=0; fi; \
	if grep -rnE 'stm32c5xx_ll' App Bsw; then echo "FAIL: LL driver used outside Mcal/"; ok=0; fi; \
	if grep -rnE '#include *"(stm32|core_cm|cmsis)' App; then echo "FAIL: STM32 header in App/"; ok=0; fi; \
	if grep -rnE '#include *"stm32' Bsw --include=*.c --include=*.h | grep -v 'Os_Port_Stm32.c\|SchM_Port.h'; then \
	    echo "FAIL: STM32 header in Bsw/ outside the port files"; ok=0; fi; \
	if grep -rnE '(RCC|GPIO[A-H]|FLASH|SysTick)->' App Bsw Mcal | grep -v 'Bsw/Os/Os_Port_Stm32.c'; then \
	    echo "FAIL: direct peripheral register access (use the LL API)"; ok=0; fi; \
	if grep -rnE '(->|\.)$(REGS)\b' App Bsw Mcal | grep -v 'Bsw/Os/Os_Port_Stm32.c'; then \
	    echo "FAIL: direct register field access (use the LL API)"; ok=0; fi; \
	if [ $$ok -eq 1 ]; then echo "layering OK"; else exit 1; fi

test: check-layering test-host test-gen

clean:
	rm -rf $(BUILD)

.PHONY: gui
gui:        ## graphical configuration editor (needs PyQt6: pip install -r Tools/cfggen/requirements-gui.txt)
	$(PYTHON) Tools/cfggen/gui.py $(CONFIG)
