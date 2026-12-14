/**
 * Mcu_Types.h - configuration layout of the Mcu driver.
 * Included by Mcu.c and by the generated Mcu_PBcfg.c only.
 */
#ifndef MCU_TYPES_H
#define MCU_TYPES_H

#include "Std_Types.h"

typedef struct
{
    uint32 psiFreq;       /* LL_RCC_PSIFREQ_x  */
    uint32 psiRef;        /* LL_RCC_PSIREF_x   */
    uint32 psiSource;     /* LL_RCC_PSISOURCE_x */
    uint32 flashLatency;  /* LL_FLASH_LATENCY_xWS */
    uint32 flashProgDelay;/* LL_FLASH_PROGRAM_DELAY_x */
    uint32 sysclkHz;   /* resulting SYSCLK, informative and used by the OS        */
} Mcu_ClockConfigType;

struct Mcu_ConfigStruct
{
    const Mcu_ClockConfigType *clockConfigs;
    uint8                      clockConfigCount;
};

#endif /* MCU_TYPES_H */
