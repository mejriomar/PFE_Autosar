/**
 * Mcu.c - MCU driver for STM32C5. All register accesses go through ST's LL drivers
 * (stm32c5xx_ll_rcc.h, stm32c5xx_ll_flash.h); no HAL, no direct register access here.
 *
 * Clock chain (same sequence as ST's reference example for NUCLEO-C562RE):
 *   HSE (crystal) -> PSI (programmable synthesizer) -> PSIS -> SYSCLK
 *
 *   Mcu_InitClock()          HSE on, PSI configured, flash wait states, PSIS started
 *   Mcu_GetPllStatus()       poll until MCU_PLL_LOCKED (= PSIS ready, done by EcuM, bounded)
 *   Mcu_DistributePllClock() bus prescalers /1, switch SYSCLK to PSIS
 * Every wait on a ready flag has an explicit timeout reported to DET.
 *
 * "Pll" names are kept because AUTOSAR names them so: here they mean PSI.
 */
#include "Mcu.h"
#include "Mcu_Types.h"
#include "Det.h"
#include "stm32c5xx_ll_rcc.h"
#include "stm32c5xx_ll_flash.h"

#ifndef MCU_TIMEOUT_LOOPS
#define MCU_TIMEOUT_LOOPS (100000UL)
#endif

#define MCU_RESET_SYSCLK_HZ (48000000UL)      /* reset state: HSIDIV3 = 144 MHz / 3 */

/* Test seam: host unit tests simulate the hardware (ready flags follow enable bits). */
#ifdef UNIT_TEST
extern void Stub_RccModelStep(void);
#define MCU_SIM_STEP() Stub_RccModelStep()
#else
#define MCU_SIM_STEP() ((void)0)
#endif

#if (MCU_DEV_ERROR_DETECT == STD_ON)
#define MCU_DET(api, err) \
    ((void)Det_ReportError(MCU_MODULE_ID, MCU_INSTANCE_ID, (api), (err)))
#else
#define MCU_DET(api, err) ((void)0)
#endif

static const Mcu_ConfigType *Mcu_ConfigPtr;
static Mcu_ClockType         Mcu_ActiveClock;
static uint32                Mcu_SysClock;
static Mcu_ResetType         Mcu_ResetReason;
static Mcu_RawResetType      Mcu_ResetRaw;

/* Conditions polled with a timeout. */
static boolean Mcu_CondHseReady(uint32 arg)      { (void)arg; return LL_RCC_HSE_IsReady() != 0U; }
static boolean Mcu_CondLatency(uint32 arg)       { return LL_FLASH_GetLatency(FLASH) == arg; }
static boolean Mcu_CondSysClkIsPsis(uint32 arg)  { (void)arg; return LL_RCC_GetSysClkSource() == LL_RCC_SYS_CLKSOURCE_STATUS_PSIS; }

static boolean Mcu_WaitFor(boolean (*cond)(uint32), uint32 arg)
{
    uint32 n = MCU_TIMEOUT_LOOPS;

    MCU_SIM_STEP();
    while (!cond(arg))
    {
        if (n == 0U)
        {
            return FALSE;
        }
        n--;
        MCU_SIM_STEP();
    }
    return TRUE;
}

/* Raw reset flags, bit layout defined by the project (no raw RSR access through LL):
 * b0 LPWR, b1 WWDG, b2 IWDG, b3 SFT, b4 BOR, b5 PIN. */
static Mcu_RawResetType Mcu_ReadResetFlags(void)
{
    return ((LL_RCC_IsActiveFlag_LPWRRST() != 0U) ? 0x01UL : 0UL) |
           ((LL_RCC_IsActiveFlag_WWDGRST() != 0U) ? 0x02UL : 0UL) |
           ((LL_RCC_IsActiveFlag_IWDGRST() != 0U) ? 0x04UL : 0UL) |
           ((LL_RCC_IsActiveFlag_SFTRST() != 0U)  ? 0x08UL : 0UL) |
           ((LL_RCC_IsActiveFlag_BORRST() != 0U)  ? 0x10UL : 0UL) |
           ((LL_RCC_IsActiveFlag_PINRST() != 0U)  ? 0x20UL : 0UL);
}

static Mcu_ResetType Mcu_DecodeResetReason(void)
{
    if (LL_RCC_IsActiveFlag_LPWRRST() != 0U) { return MCU_LOW_POWER_RESET; }
    if (LL_RCC_IsActiveFlag_WWDGRST() != 0U) { return MCU_WINDOW_WATCHDOG_RESET; }
    if (LL_RCC_IsActiveFlag_IWDGRST() != 0U) { return MCU_WATCHDOG_RESET; }
    if (LL_RCC_IsActiveFlag_SFTRST() != 0U)  { return MCU_SW_RESET; }
    if (LL_RCC_IsActiveFlag_BORRST() != 0U)  { return MCU_POWER_ON_RESET; }
    if (LL_RCC_IsActiveFlag_PINRST() != 0U)  { return MCU_PIN_RESET; }
    return MCU_RESET_UNDEFINED;
}

void Mcu_Init(const Mcu_ConfigType *ConfigPtr)
{
    if (ConfigPtr == NULL_PTR)
    {
        MCU_DET(MCU_INIT_ID, MCU_E_PARAM_POINTER);
        return;
    }
    if ((ConfigPtr->clockConfigs == NULL_PTR) || (ConfigPtr->clockConfigCount == 0U))
    {
        MCU_DET(MCU_INIT_ID, MCU_E_PARAM_CONFIG);
        return;
    }

    Mcu_ConfigPtr   = ConfigPtr;
    Mcu_SysClock    = MCU_RESET_SYSCLK_HZ;
    Mcu_ResetRaw    = Mcu_ReadResetFlags();
    Mcu_ResetReason = Mcu_DecodeResetReason();
    LL_RCC_ForceClearResetFlags();                 /* RMVF pulse: set then release, as ST does */
    LL_RCC_ReleaseClearResetFlags();
}

Std_ReturnType Mcu_InitClock(Mcu_ClockType ClockSetting)
{
    const Mcu_ClockConfigType *cc;

    if (Mcu_ConfigPtr == NULL_PTR)
    {
        MCU_DET(MCU_INITCLOCK_ID, MCU_E_UNINIT);
        return E_NOT_OK;
    }
    if (ClockSetting >= Mcu_ConfigPtr->clockConfigCount)
    {
        MCU_DET(MCU_INITCLOCK_ID, MCU_E_PARAM_CLOCK);
        return E_NOT_OK;
    }
    cc = &Mcu_ConfigPtr->clockConfigs[ClockSetting];

    /* 1. HSE on (crystal; reference of the PSI) */
    LL_RCC_HSE_Enable();
    if (!Mcu_WaitFor(Mcu_CondHseReady, 0U))
    {
        MCU_DET(MCU_INITCLOCK_ID, MCU_E_TIMEOUT);
        return E_NOT_OK;
    }

    /* 2. The PSI can only be configured while all its outputs are off */
    if ((LL_RCC_PSIS_IsReady() != 0U) || (LL_RCC_PSIK_IsReady() != 0U))
    {
        MCU_DET(MCU_INITCLOCK_ID, MCU_E_SEQUENCE);
        return E_NOT_OK;
    }
    LL_RCC_ConfigPSI(cc->psiFreq, cc->psiRef, cc->psiSource);

    /* 3. Flash wait states BEFORE raising the frequency */
    LL_FLASH_SetLatency(FLASH, cc->flashLatency);
    if (!Mcu_WaitFor(Mcu_CondLatency, cc->flashLatency))
    {
        MCU_DET(MCU_INITCLOCK_ID, MCU_E_TIMEOUT);
        return E_NOT_OK;
    }
    LL_FLASH_SetProgrammingDelay(FLASH, cc->flashProgDelay);

    /* 4. Start PSIS (system output of the PSI) */
    LL_RCC_PSIS_Enable();

    Mcu_ActiveClock = ClockSetting;
    return E_OK;
}

Mcu_PllStatusType Mcu_GetPllStatus(void)
{
    if (Mcu_ConfigPtr == NULL_PTR)
    {
        MCU_DET(MCU_GETPLLSTATUS_ID, MCU_E_UNINIT);
        return MCU_PLL_STATUS_UNDEFINED;     /* SWS_Mcu_00132 */
    }
    MCU_SIM_STEP();
    return (LL_RCC_PSIS_IsReady() != 0U) ? MCU_PLL_LOCKED : MCU_PLL_UNLOCKED;
}

Std_ReturnType Mcu_DistributePllClock(void)
{
    if (Mcu_ConfigPtr == NULL_PTR)
    {
        MCU_DET(MCU_DISTRIBUTEPLLCLOCK_ID, MCU_E_UNINIT);
        return E_NOT_OK;
    }
    MCU_SIM_STEP();
    if (LL_RCC_PSIS_IsReady() == 0U)
    {
        MCU_DET(MCU_DISTRIBUTEPLLCLOCK_ID, MCU_E_PLL_NOT_LOCKED);
        return E_NOT_OK;
    }

    LL_RCC_SetAHBPrescaler(LL_RCC_HCLK_PRESCALER_1);   /* AHB and APB1/2/3 prescalers = 1 */
    LL_RCC_SetAPB1Prescaler(LL_RCC_APB1_PRESCALER_1);
    LL_RCC_SetAPB2Prescaler(LL_RCC_APB2_PRESCALER_1);
    LL_RCC_SetAPB3Prescaler(LL_RCC_APB3_PRESCALER_1);
    LL_RCC_SetSysClkSource(LL_RCC_SYS_CLKSOURCE_PSIS);
    if (!Mcu_WaitFor(Mcu_CondSysClkIsPsis, 0U))
    {
        MCU_DET(MCU_DISTRIBUTEPLLCLOCK_ID, MCU_E_TIMEOUT);
        return E_NOT_OK;
    }

    Mcu_SysClock = Mcu_ConfigPtr->clockConfigs[Mcu_ActiveClock].sysclkHz;
    return E_OK;
}

Mcu_ResetType Mcu_GetResetReason(void)
{
    if (Mcu_ConfigPtr == NULL_PTR)
    {
        MCU_DET(MCU_GETRESETREASON_ID, MCU_E_UNINIT);
        return MCU_RESET_UNDEFINED;
    }
    return Mcu_ResetReason;
}

void Mcu_PerformReset(void)
{
    if (Mcu_ConfigPtr == NULL_PTR)
    {
        MCU_DET(MCU_PERFORMRESET_ID, MCU_E_UNINIT);    /* SWS_Mcu_00125 */
        return;
    }
    NVIC_SystemReset();
}

Mcu_RawResetType Mcu_GetResetRawValue(void)
{
    if (Mcu_ConfigPtr == NULL_PTR)
    {
        MCU_DET(MCU_GETRESETRAWVALUE_ID, MCU_E_UNINIT);
        return 0x0FFFFFFFUL;                           /* SWS_Mcu_00135: not initialised */
    }
    return Mcu_ResetRaw;
}

/* v0: no low-power mode configured (McuModeSettingConf absent) -> every mode is invalid. */
void Mcu_SetMode(Mcu_ModeType McuMode)
{
    (void)McuMode;
    if (Mcu_ConfigPtr == NULL_PTR)
    {
        MCU_DET(MCU_SETMODE_ID, MCU_E_UNINIT);
        return;
    }
    MCU_DET(MCU_SETMODE_ID, MCU_E_PARAM_MODE);
}

/* v0: no RAM section configured -> every section id is invalid. */
Std_ReturnType Mcu_InitRamSection(Mcu_RamSectionType RamSection)
{
    (void)RamSection;
    if (Mcu_ConfigPtr == NULL_PTR)
    {
        MCU_DET(MCU_INITRAMSECTION_ID, MCU_E_UNINIT);
        return E_NOT_OK;
    }
    MCU_DET(MCU_INITRAMSECTION_ID, MCU_E_PARAM_RAMSECTION);
    return E_NOT_OK;
}

Mcu_RamStateType Mcu_GetRamState(void)
{
    if (Mcu_ConfigPtr == NULL_PTR)
    {
        MCU_DET(MCU_GETRAMSTATE_ID, MCU_E_UNINIT);
    }
    return MCU_RAMSTATE_VALID;      /* v0: RAM content never lost (no standby retention used) */
}

uint32 Mcu_GetSysClockHz(void)
{
    return Mcu_SysClock;
}
