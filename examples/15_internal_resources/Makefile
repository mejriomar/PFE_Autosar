# Self-contained example.
#   make          build the example  -> ../../build/examples/15_internal_resources/15_internal_resources.elf
#   make flash    flash the board (STM32CubeProgrammer CLI)
#   make clean    remove the build output and the generated gen/ folder of this example
# Deleting this folder has no effect on the project (the project does not know the examples).
ROOT := ../..
NAME := $(notdir $(CURDIR))
OUT  := examples/$(NAME)/build

ROOTMAKE = $(MAKE) -C $(ROOT) \
    CONFIG=examples/$(NAME)/config.yaml \
    APP_MAIN=examples/$(NAME)/main.c \
    APP_TASKS=examples/$(NAME)/app.c \
    EXTRA_SRCS=examples/common/Ex_Log.c EXTRA_INC=-Iexamples/common \
    BUILD=$(OUT) GEN=examples/$(NAME)/gen PROJECT=$(NAME)

.PHONY: all flash clean
all:
	$(ROOTMAKE)
flash:
	$(ROOTMAKE) flash
clean:
	rm -rf $(ROOT)/$(OUT) gen
