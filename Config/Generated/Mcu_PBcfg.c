/* GENERATED FILE - DO NOT EDIT.
 * Generator : cfggen 0.1.0
 * Source    : config_default.yaml (sha256 11ba58fcf057)
 * Module    : Mcu
 */
#include "stm32c5xx_ll_rcc.h"
#include "stm32c5xx_ll_flash.h"
#include "Mcu.h"
#include "Mcu_Types.h"

static const Mcu_ClockConfigType Mcu_ClockConfigs[MCU_CLOCK_CONFIG_COUNT] =
{
    {
        LL_RCC_PSIFREQ_144MHZ,      /* PSI output 144000000 Hz */
        LL_RCC_PSIREF_24MHZ,       /* PSI reference: HSE 24000000 Hz */
        LL_RCC_PSISOURCE_HSE,    /* PSI source */
        LL_FLASH_LATENCY_4WS, /* flash: 4 wait states */
        LL_FLASH_PROGRAM_DELAY_2,    /* flash programming delay */
        144000000UL    /* SYSCLK Hz */
    }
};

const Mcu_ConfigType Mcu_Config =
{
    Mcu_ClockConfigs,
    MCU_CLOCK_CONFIG_COUNT
};
