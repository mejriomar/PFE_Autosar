/**
 * EcuM.c - start-up orchestration (v0).
 */
#include "EcuM.h"
#include "Det.h"
#include "Mcu.h"
#include "Port.h"
#include "Dio.h"

#ifndef ECUM_PLL_LOCK_TIMEOUT
#define ECUM_PLL_LOCK_TIMEOUT (100000UL)
#endif

static EcuM_StateType EcuM_State = ECUM_STATE_OFF;

static Std_ReturnType EcuM_InitClocks(void)
{
    uint32 n;

    if (Mcu_InitClock(MCU_CLOCK_CONFIG_DEFAULT) != E_OK)
    {
        return E_NOT_OK;
    }
    for (n = 0U; n < ECUM_PLL_LOCK_TIMEOUT; n++)       /* bounded wait */
    {
        if (Mcu_GetPllStatus() == MCU_PLL_LOCKED)
        {
            break;
        }
    }
    return Mcu_DistributePllClock();                    /* DET if not locked */
}

Std_ReturnType EcuM_Init(void)
{
    Det_Init();
    Mcu_Init(&Mcu_Config);

    EcuM_State = ECUM_STATE_STARTUP;

    if (EcuM_InitClocks() != E_OK)
    {
        (void)Det_ReportError(ECUM_MODULE_ID, ECUM_INSTANCE_ID,
                              ECUM_INIT_ID, ECUM_E_INIT_FAILED);
        EcuM_State = ECUM_STATE_ERROR;
        return E_NOT_OK;
    }

    Port_Init(&Port_Config);
    return E_OK;
}

void EcuM_StartupTwo(void)
{
    if (EcuM_State != ECUM_STATE_STARTUP)
    {
        (void)Det_ReportError(ECUM_MODULE_ID, ECUM_INSTANCE_ID,
                              ECUM_STARTUPTWO_ID, ECUM_E_BAD_STATE);
        return;
    }

    Dio_Init(&Dio_Config);
    /* Later subjects add their post-OS initialisation here (Gpt, Adc, ...). */

    EcuM_State = ECUM_STATE_RUN;
}

EcuM_StateType EcuM_GetState(void)
{
    return EcuM_State;
}
