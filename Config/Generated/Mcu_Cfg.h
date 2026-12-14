/* GENERATED FILE - DO NOT EDIT.
 * Generator : cfggen 0.1.0
 * Source    : config_default.yaml (sha256 11ba58fcf057)
 * Module    : Mcu
 */
#ifndef MCU_CFG_H
#define MCU_CFG_H

#include "Std_Types.h"

#define MCU_DEV_ERROR_DETECT       (STD_ON)

/* Clock configuration identifiers */
#define MCU_CLOCK_CONFIG_DEFAULT   ((Mcu_ClockType)0U)
#define MCU_CLOCK_CONFIG_COUNT     (1U)

/* SYSCLK 144000000 Hz : HSE 24000000 Hz -> PSI -> PSIS */
#define MCU_SYSCLK_HZ              (144000000UL)

#endif /* MCU_CFG_H */
