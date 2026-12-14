/**
 * Mcu.h - MCU driver (v0): clock, PLL, reset reason.
 *
 * Public API, free of any STM32 register type. The configuration type is
 * opaque; its layout lives in Mcu_Types.h (driver and generated file only).
 *
 * Module/API/error identifiers follow AUTOSAR numbering as far as known;
 * values marked "project" are project-specific. To be confirmed against the
 * AUTOSAR SWS Mcu Driver.
 */
#ifndef MCU_H
#define MCU_H

#include "Std_Types.h"

#define MCU_MODULE_ID    (101U)
#define MCU_INSTANCE_ID  (0U)

/* API service IDs */
#define MCU_INIT_ID                  (0x00U)
#define MCU_INITCLOCK_ID             (0x02U)
#define MCU_DISTRIBUTEPLLCLOCK_ID    (0x03U)
#define MCU_GETPLLSTATUS_ID          (0x04U)
#define MCU_GETRESETREASON_ID        (0x05U)
#define MCU_PERFORMRESET_ID          (0x07U)

/* DET error IDs */
#define MCU_E_PARAM_CONFIG           (0x0AU)
#define MCU_E_PARAM_CLOCK            (0x0BU)
#define MCU_E_PLL_NOT_LOCKED         (0x0EU)
#define MCU_E_UNINIT                 (0x0FU)
#define MCU_E_PARAM_POINTER          (0x10U)
#define MCU_E_TIMEOUT                (0xA0U)  /* project: ready flag timeout */
#define MCU_E_SEQUENCE               (0xA1U)  /* project: invalid call order */

typedef uint8 Mcu_ClockType;

typedef enum
{
    MCU_PLL_UNLOCKED = 0,
    MCU_PLL_LOCKED   = 1
} Mcu_PllStatusType;

typedef enum
{
    MCU_RESET_UNDEFINED = 0,
    MCU_POWER_ON_RESET,     /* brown-out / power-on */
    MCU_PIN_RESET,
    MCU_SW_RESET,
    MCU_WATCHDOG_RESET,     /* IWDG */
    MCU_WINDOW_WATCHDOG_RESET,
    MCU_LOW_POWER_RESET
} Mcu_ResetType;

typedef struct Mcu_ConfigStruct Mcu_ConfigType;

#include "Mcu_Cfg.h"

extern const Mcu_ConfigType Mcu_Config;

void              Mcu_Init(const Mcu_ConfigType *ConfigPtr);
Std_ReturnType    Mcu_InitClock(Mcu_ClockType ClockSetting);
Mcu_PllStatusType Mcu_GetPllStatus(void);
Std_ReturnType    Mcu_DistributePllClock(void);
Mcu_ResetType     Mcu_GetResetReason(void);
void              Mcu_PerformReset(void);

/* Project extension: frequency of the clock currently distributed. */
uint32            Mcu_GetSysClockHz(void);

#endif /* MCU_H */
