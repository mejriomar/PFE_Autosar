#include "utest.h"
#include "EcuM.h"
#include "Mcu.h"
#include "Dio.h"
#include "Det.h"
#include "stm32c5xx.h"

static void expect_det_at(uint8 index, uint16 module, uint8 api, uint8 err)
{
    Det_EntryType e;

    CHECK_EQ(Det_GetEntry(index, &e), E_OK);
    CHECK_EQ(e.ModuleId, module);
    CHECK_EQ(e.ApiId, api);
    CHECK_EQ(e.ErrorId, err);
}

static void test_startup_sequence(void)
{
    Stub_ResetAll();
    CHECK_EQ(EcuM_GetState(), ECUM_STATE_OFF);
    CHECK_EQ(EcuM_Init(), E_OK);
    CHECK_EQ(EcuM_GetState(), ECUM_STATE_STARTUP);

    /* Mcu: clock configured and distributed */
    CHECK_EQ(RCC->CR2, 0x10300000UL);
    CHECK_EQ(RCC->CFGR1 & RCC_CFGR1_SW, RCC_CFGR1_SW);
    CHECK_EQ(Mcu_GetSysClockHz(), 144000000UL);
    /* Port: pins configured, Dio NOT yet usable (post-OS step) */
    CHECK_EQ(RCC->AHB2ENR, 0x5U);
    CHECK_EQ((GPIOA->MODER >> 10) & 3UL, 1U);
    CHECK_EQ(Det_GetStoredCount(), 0U);

    EcuM_StartupTwo();
    CHECK_EQ(EcuM_GetState(), ECUM_STATE_RUN);
    Dio_WriteChannel(DIO_LED_GREEN, STD_HIGH);       /* Dio initialised by StartupTwo */
    CHECK_EQ(GPIOA->BSRR, 1UL << 5);
    CHECK_EQ(Det_GetStoredCount(), 0U);
}

static void test_startup_two_twice_is_reported(void)
{
    EcuM_StartupTwo();                               /* state is RUN already */
    CHECK_EQ(Det_GetStoredCount(), 1U);
    expect_det_at(0U, ECUM_MODULE_ID, ECUM_STARTUPTWO_ID, ECUM_E_BAD_STATE);
    CHECK_EQ(EcuM_GetState(), ECUM_STATE_RUN);
}

static void test_set_state_and_main_function(void)
{
    Stub_ResetAll();
    CHECK_EQ(EcuM_Init(), E_OK);
    EcuM_StartupTwo();
    CHECK_EQ(EcuM_GetState(), ECUM_STATE_RUN);
    CHECK_EQ((int)ECUM_STATE_STARTUP, 0x10);
    CHECK_EQ((int)ECUM_STATE_RUN, 0x32);

    EcuM_SetState(ECUM_STATE_POST_RUN);
    CHECK_EQ(EcuM_GetState(), ECUM_STATE_POST_RUN);
    EcuM_SetState((EcuM_StateType)0x77);
    CHECK_EQ(EcuM_GetState(), ECUM_STATE_POST_RUN);  /* refused */
    expect_det_at(0U, ECUM_MODULE_ID, ECUM_SETSTATE_ID, ECUM_E_STATE_PAR_OUT_OF_RANGE);
    EcuM_MainFunction();
    CHECK_EQ(Det_GetStoredCount(), 1U);
}

static void test_clock_failure_goes_to_error_state(void)
{
    Stub_ResetAll();
    Stub_HseStuck = 1U;                              /* crystal never ready: clock init times out */

    CHECK_EQ(EcuM_Init(), E_NOT_OK);
    CHECK_EQ(EcuM_GetState(), ECUM_STATE_ERROR);
    CHECK_EQ(Det_GetStoredCount(), 2U);
    expect_det_at(0U, MCU_MODULE_ID, MCU_INITCLOCK_ID, MCU_E_TIMEOUT);
    expect_det_at(1U, ECUM_MODULE_ID, ECUM_INIT_ID, ECUM_E_INIT_FAILED);
    CHECK_EQ(RCC->AHB2ENR, 0U);                      /* Port_Init was NOT executed */

    EcuM_StartupTwo();                               /* refused in ERROR state */
    CHECK_EQ(EcuM_GetState(), ECUM_STATE_ERROR);
    expect_det_at(2U, ECUM_MODULE_ID, ECUM_STARTUPTWO_ID, ECUM_E_BAD_STATE);
}

int main(void)
{
    RUN(test_startup_sequence);
    RUN(test_startup_two_twice_is_reported);
    RUN(test_set_state_and_main_function);
    RUN(test_clock_failure_goes_to_error_state);
    return UT_RESULT();
}
