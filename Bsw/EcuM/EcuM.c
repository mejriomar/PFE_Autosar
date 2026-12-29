/**
 * EcuM.c - start-up orchestration (v0).
 */
#include "EcuM.h"
#include "Det.h"
#include "SchM.h"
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
    SchM_Init();
    Det_Init(NULL_PTR);
    Det_Start();
    Mcu_Init(&Mcu_Config);

    EcuM_State = ECUM_STATE_STARTUP;

    if (EcuM_InitClocks() != E_OK)
    {
        (void)Det_ReportError(ECUM_MODULE_ID, ECUM_INSTANCE_ID,
                              ECUM_INIT_ID, ECUM_E_INIT_FAILED);
        EcuM_ErrorHook(ECUM_E_INIT_FAILED);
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

/* v0 callout: fatal error -> safe state (the application loops in main, OS never started). */
void EcuM_ErrorHook(uint16 reason)
{
    (void)reason;
    EcuM_State = ECUM_STATE_ERROR;
}

/* The target state is requested by BswM in the SWS; no BswM in v0, so the state is only recorded.
 * Accepted targets: RUN, POST_RUN, SHUTDOWN, SLEEP (SWS_EcuM_04123). */
void EcuM_SetState(EcuM_StateType State)
{
    if ((EcuM_State == ECUM_STATE_OFF) || (EcuM_State == ECUM_STATE_ERROR))
    {
        (void)Det_ReportError(ECUM_MODULE_ID, ECUM_INSTANCE_ID, ECUM_SETSTATE_ID, ECUM_E_UNINIT);
        return;
    }
    if ((State != ECUM_STATE_RUN) && (State != ECUM_STATE_POST_RUN) &&
        (State != ECUM_STATE_SHUTDOWN) && (State != ECUM_STATE_SLEEP))
    {
        (void)Det_ReportError(ECUM_MODULE_ID, ECUM_INSTANCE_ID, ECUM_SETSTATE_ID,
                              ECUM_E_STATE_PAR_OUT_OF_RANGE);
        return;
    }
    EcuM_State = State;
}

/* No wakeup source in v0: nothing to evaluate. */
void EcuM_MainFunction(void)
{
    if ((EcuM_State == ECUM_STATE_OFF) || (EcuM_State == ECUM_STATE_ERROR))
    {
        (void)Det_ReportError(ECUM_MODULE_ID, ECUM_INSTANCE_ID, ECUM_MAINFUNCTION_ID, ECUM_E_UNINIT);
    }
}
