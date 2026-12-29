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
#define MCU_INITRAMSECTION_ID        (0x01U)
#define MCU_INITCLOCK_ID             (0x02U)
#define MCU_DISTRIBUTEPLLCLOCK_ID    (0x03U)
#define MCU_GETPLLSTATUS_ID          (0x04U)
#define MCU_GETRESETREASON_ID        (0x05U)
#define MCU_GETRESETRAWVALUE_ID      (0x06U)
#define MCU_PERFORMRESET_ID          (0x07U)
#define MCU_SETMODE_ID               (0x08U)
#define MCU_GETRAMSTATE_ID           (0x0AU)

/* DET error IDs */
#define MCU_E_PARAM_CONFIG           (0x0AU)
#define MCU_E_PARAM_CLOCK            (0x0BU)
#define MCU_E_PARAM_MODE             (0x0CU)  /* SWS_Mcu_00019 */
#define MCU_E_PARAM_RAMSECTION       (0x0DU)
#define MCU_E_PLL_NOT_LOCKED         (0x0EU)
#define MCU_E_UNINIT                 (0x0FU)
#define MCU_E_PARAM_POINTER          (0x10U)
#define MCU_E_INIT_FAILED            (0x11U)
#define MCU_E_TIMEOUT                (0xA0U)  /* project: ready flag timeout */
#define MCU_E_SEQUENCE               (0xA1U)  /* project: invalid call order */

typedef uint8 Mcu_ClockType;

/* SWS_Mcu_00250 */
typedef enum
{
    MCU_PLL_LOCKED    = 0x00,
    MCU_PLL_UNLOCKED  = 0x01,
    MCU_PLL_STATUS_UNDEFINED = 0x02
} Mcu_PllStatusType;

/* SWS_Mcu_00252: standard values first, project extensions after */
typedef enum
{
    MCU_POWER_ON_RESET = 0,     /* brown-out / power-on */
    MCU_WATCHDOG_RESET = 1,     /* IWDG */
    MCU_SW_RESET       = 2,
    MCU_RESET_UNDEFINED = 3,
    MCU_PIN_RESET,              /* project extension */
    MCU_WINDOW_WATCHDOG_RESET,  /* project extension */
    MCU_LOW_POWER_RESET         /* project extension */
} Mcu_ResetType;

typedef uint32 Mcu_RawResetType;
typedef uint8  Mcu_ModeType;
typedef uint8  Mcu_RamSectionType;
typedef enum { MCU_RAMSTATE_INVALID = 0, MCU_RAMSTATE_VALID = 1 } Mcu_RamStateType;

typedef struct Mcu_ConfigStruct Mcu_ConfigType;

#include "Mcu_Cfg.h"

extern const Mcu_ConfigType Mcu_Config;

void              Mcu_Init(const Mcu_ConfigType *ConfigPtr);
Std_ReturnType    Mcu_InitClock(Mcu_ClockType ClockSetting);
Mcu_PllStatusType Mcu_GetPllStatus(void);
Std_ReturnType    Mcu_DistributePllClock(void);
Mcu_ResetType     Mcu_GetResetReason(void);
void              Mcu_PerformReset(void);
Mcu_RawResetType  Mcu_GetResetRawValue(void);
void              Mcu_SetMode(Mcu_ModeType McuMode);
Std_ReturnType    Mcu_InitRamSection(Mcu_RamSectionType RamSection);
Mcu_RamStateType  Mcu_GetRamState(void);

/* Project extension: frequency of the clock currently distributed. */
uint32            Mcu_GetSysClockHz(void);

#endif /* MCU_H */
