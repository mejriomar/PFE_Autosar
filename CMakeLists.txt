cmake_minimum_required(VERSION 3.20)

# Two modes, same project:
#   target build (default, needs -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake)
#   host tests   (-DHOST_TESTS=ON, native compiler, run with ctest)
# See CMakePresets.json:  cmake --preset target / cmake --preset host-tests
option(HOST_TESTS "Build and register the PC unit tests instead of the firmware" OFF)

set(CONFIG "Config/yaml/config_default.yaml" CACHE STRING "YAML configuration (relative to the project root)")
set(EXAMPLE "" CACHE STRING "Build examples/<EXAMPLE> instead of App/ (for example 17_schedule_tables)")
set(PROJECT_ELF "s1_v0" CACHE STRING "Output name")

project(Sujet1 C)

# Same default as the Makefile (PYTHON ?= python); python3 is only the fallback.
# Force one with -DPython3_EXECUTABLE=<path>
if(Python3_EXECUTABLE)
  set(PY ${Python3_EXECUTABLE})
else()
  find_program(PY_FOUND NAMES python python3 REQUIRED)
  set(PY ${PY_FOUND})
endif()
set(ROOT ${CMAKE_CURRENT_SOURCE_DIR})
set(CFGGEN ${ROOT}/Tools/cfggen/cfggen.py)
file(GLOB CFGGEN_DEPS ${ROOT}/Tools/cfggen/templates/*.j2 ${ROOT}/Tools/cfggen/devices/stm32c562re.yaml
     ${ROOT}/Tools/cfggen/schema/config.schema.json)
set(INC_DIRS App Bsw/Common Bsw/Det Bsw/SchM Bsw/EcuM Bsw/Os Mcal/Mcu Mcal/Port Mcal/Dio)
list(TRANSFORM INC_DIRS PREPEND ${ROOT}/)

# ------------------------------------------------------------ host tests
if(HOST_TESTS)
  enable_testing()
  set(TG ${CMAKE_BINARY_DIR}/test_gen)
  set(TEST_CONF ${ROOT}/Test/config/config_test.yaml)
  set(TG_FILES Det_Cfg.h Mcu_Cfg.h Mcu_PBcfg.c Port_Cfg.h Port_PBcfg.c Dio_Cfg.h Dio_PBcfg.c Os_Cfg.h Os_Lcfg.c)
  list(TRANSFORM TG_FILES PREPEND ${TG}/ OUTPUT_VARIABLE TG_OUT)
  add_custom_command(OUTPUT ${TG_OUT}
    COMMAND ${PY} ${CFGGEN} --config ${TEST_CONF} --out ${TG}
    DEPENDS ${TEST_CONF} ${CFGGEN} ${CFGGEN_DEPS} COMMENT "cfggen (test configuration)")
  add_custom_target(test_gen DEPENDS ${TG_OUT})

  set(HF -std=gnu11 -g -Wall -Wextra -Wshadow -Wundef -Werror)
  set(HD STM32C562xx UNIT_TEST MCU_TIMEOUT_LOOPS=1000UL ECUM_PLL_LOCK_TIMEOUT=1000UL)
  set(STUB ${ROOT}/Test/host/stub/stm32c5xx_stub.c)
  set(DET ${ROOT}/Bsw/Det/Det.c ${ROOT}/Bsw/SchM/SchM.c)
  set(M ${ROOT}/Mcal)
  function(host_test name)
    add_executable(${name} ${ARGN} ${DET} ${STUB})
    add_dependencies(${name} test_gen)
    target_compile_options(${name} PRIVATE ${HF})
    target_compile_definitions(${name} PRIVATE ${HD})
    target_include_directories(${name} PRIVATE ${ROOT}/Test/host/stub ${ROOT}/Test/host ${INC_DIRS} ${TG})
    target_include_directories(${name} SYSTEM PRIVATE ${ROOT}/Stm32/Device/Include ${ROOT}/Stm32/Drivers/Include)
    add_test(NAME ${name} COMMAND ${name})
  endfunction()
  host_test(test_det  ${ROOT}/Test/host/test_det.c)
  host_test(test_dio  ${ROOT}/Test/host/test_dio.c  ${M}/Dio/Dio.c ${TG}/Dio_PBcfg.c)
  host_test(test_port ${ROOT}/Test/host/test_port.c ${M}/Port/Port.c ${TG}/Port_PBcfg.c)
  host_test(test_mcu  ${ROOT}/Test/host/test_mcu.c  ${M}/Mcu/Mcu.c ${TG}/Mcu_PBcfg.c)
  host_test(test_os   ${ROOT}/Test/host/test_os.c ${ROOT}/Bsw/Os/Os.c ${ROOT}/Bsw/Os/Os_Alarm.c
                      ${ROOT}/Bsw/Os/Os_SchedTbl.c ${ROOT}/Test/host/Os_Port_Host.c ${TG}/Os_Lcfg.c)
  host_test(test_ecum ${ROOT}/Test/host/test_ecum.c ${ROOT}/Bsw/EcuM/EcuM.c ${M}/Mcu/Mcu.c ${M}/Port/Port.c
                      ${M}/Dio/Dio.c ${TG}/Mcu_PBcfg.c ${TG}/Port_PBcfg.c ${TG}/Dio_PBcfg.c)
  add_test(NAME cfggen COMMAND ${PY} -I -m unittest discover -s Test/cfggen -p test_*.py
           WORKING_DIRECTORY ${ROOT})
  return()
endif()

# ------------------------------------------------------------ firmware
if(NOT CMAKE_CROSSCOMPILING)
  message(FATAL_ERROR "Firmware build: use -DCMAKE_TOOLCHAIN_FILE=cmake/arm-none-eabi.cmake (or: cmake --preset target)")
endif()

if(EXAMPLE)
  set(APP_MAIN  examples/${EXAMPLE}/main.c)
  set(APP_TASKS examples/${EXAMPLE}/app.c)
  set(EXTRA_SRCS examples/common/Ex_Log.c)
  set(EXTRA_INC examples/common)
  set(CONFIG examples/${EXAMPLE}/config.yaml)
  set(GEN ${ROOT}/examples/${EXAMPLE}/gen)
  set(PROJECT_ELF ${EXAMPLE})
else()
  set(APP_MAIN App/main.c)
  set(APP_TASKS App/App_Tasks.c)
  set(EXTRA_SRCS)
  set(EXTRA_INC)
  set(GEN ${ROOT}/Config/Generated)
endif()

set(GEN_FILES Det_Cfg.h Mcu_Cfg.h Mcu_PBcfg.c Port_Cfg.h Port_PBcfg.c Dio_Cfg.h Dio_PBcfg.c Os_Cfg.h Os_Lcfg.c)
list(TRANSFORM GEN_FILES PREPEND ${GEN}/ OUTPUT_VARIABLE GEN_OUT)
add_custom_command(OUTPUT ${GEN_OUT}
  COMMAND ${PY} ${CFGGEN} --config ${ROOT}/${CONFIG} --out ${GEN}
  DEPENDS ${ROOT}/${CONFIG} ${CFGGEN} ${CFGGEN_DEPS} COMMENT "cfggen (${CONFIG})")
add_custom_target(gen DEPENDS ${GEN_OUT})

set(CPU -mcpu=cortex-m33 -mthumb -mfloat-abi=hard -mfpu=fpv5-sp-d16)
set(DEFS STM32C562xx __INITIAL_SP=__StackTop __STACK_LIMIT=__StackLimit)

set(ST_SRCS Stm32/Device/Source/system_stm32c5xx.c Stm32/Device/Source/startup_stm32c562xx.c)
list(TRANSFORM ST_SRCS PREPEND ${ROOT}/)
set(OWN_SRCS ${APP_MAIN} ${APP_TASKS} ${EXTRA_SRCS}
    Bsw/Det/Det.c Bsw/SchM/SchM.c Bsw/EcuM/EcuM.c
    Bsw/Os/Os.c Bsw/Os/Os_Alarm.c Bsw/Os/Os_SchedTbl.c Bsw/Os/Os_Port_Stm32.c
    Mcal/Mcu/Mcu.c Mcal/Port/Port.c Mcal/Dio/Dio.c)
list(TRANSFORM OWN_SRCS PREPEND ${ROOT}/)
set(GEN_SRCS ${GEN}/Mcu_PBcfg.c ${GEN}/Port_PBcfg.c ${GEN}/Dio_PBcfg.c ${GEN}/Os_Lcfg.c)

add_executable(fw ${OWN_SRCS} ${GEN_SRCS} ${ST_SRCS})
set_target_properties(fw PROPERTIES OUTPUT_NAME ${PROJECT_ELF} SUFFIX .elf)
target_compile_definitions(fw PRIVATE ${DEFS})
target_compile_options(fw PRIVATE ${CPU} -std=gnu11 -Os -g3 -ffunction-sections -fdata-sections)
# Strict warnings for our code; vendored ST files are built unmodified without -Werror
set(STRICT -Wall -Wextra -Wshadow -Wundef -Wcast-align -Wstrict-prototypes -Werror)
set_source_files_properties(${OWN_SRCS} ${GEN_SRCS} PROPERTIES COMPILE_OPTIONS "${STRICT}")
set_source_files_properties(${ST_SRCS} PROPERTIES COMPILE_OPTIONS "-Wall")
target_include_directories(fw PRIVATE ${INC_DIRS} ${GEN})
if(EXTRA_INC)
  target_include_directories(fw PRIVATE ${ROOT}/${EXTRA_INC})
endif()
target_include_directories(fw SYSTEM PRIVATE ${ROOT}/Stm32/CMSIS/Core/Include ${ROOT}/Stm32/Device/Include
                           ${ROOT}/Stm32/Drivers/Include)
add_dependencies(fw gen)
target_link_options(fw PRIVATE ${CPU} -T${ROOT}/Stm32/Linker/stm32c562xe_flash.ld --specs=nano.specs --specs=nosys.specs
                    -Wl,--gc-sections -Wl,-Map=${CMAKE_BINARY_DIR}/${PROJECT_ELF}.map)
set_target_properties(fw PROPERTIES LINK_DEPENDS ${ROOT}/Stm32/Linker/stm32c562xe_flash.ld)

add_custom_command(TARGET fw POST_BUILD
  COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:fw> ${CMAKE_BINARY_DIR}/${PROJECT_ELF}.bin
  COMMAND ${CMAKE_SIZE} $<TARGET_FILE:fw>)
add_custom_target(flash COMMAND STM32_Programmer_CLI -c port=SWD -w $<TARGET_FILE:fw> -v -rst DEPENDS fw)
