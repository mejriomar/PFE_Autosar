#include "utest.h"
#include "Mcu.h"
#include "Det.h"
#include "stm32c5xx.h"

static void setup(void)
{
    Stub_ResetAll();
    Det_Init(NULL_PTR);
}

static void expect_last_det(uint8 api, uint8 err)
{
    Det_EntryType e;

    CHECK_EQ(Det_GetLastError(&e), E_OK);
    CHECK_EQ(e.ModuleId, MCU_MODULE_ID);
    CHECK_EQ(e.ApiId, api);
    CHECK_EQ(e.ErrorId, err);
}

/* Must run first: the driver is still uninitialised. */
static void test_uninit_is_reported(void)
{
    setup();
    CHECK_EQ(Mcu_InitClock(MCU_CLOCK_CONFIG_DEFAULT), E_NOT_OK);
    expect_last_det(MCU_INITCLOCK_ID, MCU_E_UNINIT);
    CHECK_EQ(Mcu_GetPllStatus(), MCU_PLL_STATUS_UNDEFINED);
    expect_last_det(MCU_GETPLLSTATUS_ID, MCU_E_UNINIT);
    CHECK_EQ(Mcu_DistributePllClock(), E_NOT_OK);
    expect_last_det(MCU_DISTRIBUTEPLLCLOCK_ID, MCU_E_UNINIT);
    Mcu_PerformReset();                              /* SWS_Mcu_00125: no reset, DET only */
    expect_last_det(MCU_PERFORMRESET_ID, MCU_E_UNINIT);
    CHECK_EQ(Mcu_GetRamState(), MCU_RAMSTATE_VALID);
    expect_last_det(MCU_GETRAMSTATE_ID, MCU_E_UNINIT);
}

static void test_enum_values_follow_sws(void)
{
    CHECK_EQ((int)MCU_PLL_LOCKED, 0);
    CHECK_EQ((int)MCU_PLL_UNLOCKED, 1);
    CHECK_EQ((int)MCU_PLL_STATUS_UNDEFINED, 2);
    CHECK_EQ((int)MCU_POWER_ON_RESET, 0);
    CHECK_EQ((int)MCU_WATCHDOG_RESET, 1);
    CHECK_EQ((int)MCU_SW_RESET, 2);
    CHECK_EQ((int)MCU_RESET_UNDEFINED, 3);
}

static void test_init_null_pointer(void)
{
    setup();
    Mcu_Init(NULL_PTR);
    expect_last_det(MCU_INIT_ID, MCU_E_PARAM_POINTER);
}

static void test_reset_reason_decoded_and_cleared(void)
{
    setup();
    RCC->RSR = RCC_RSR_IWDGRSTF;
    Mcu_Init(&Mcu_Config);
    CHECK_EQ(Mcu_GetResetReason(), MCU_WATCHDOG_RESET);
    CHECK((RCC->RSR & RCC_RSR_RMVF) == 0U);         /* RMVF pulse done: set then released */

    setup();
    RCC->RSR = RCC_RSR_PINRSTF | RCC_RSR_BORRSTF;   /* typical power-on: BOR + PIN */
    Mcu_Init(&Mcu_Config);
    CHECK_EQ(Mcu_GetResetReason(), MCU_POWER_ON_RESET);
}

static void test_clock_sequence_success(void)
{
    setup();
    RCC->CFGR2 = 0x00007777UL;                      /* non-reset prescalers */
    Mcu_Init(&Mcu_Config);
    CHECK_EQ(Mcu_GetSysClockHz(), 48000000UL);      /* reset state */

    CHECK_EQ(Mcu_InitClock(MCU_CLOCK_CONFIG_DEFAULT), E_OK);
    CHECK((RCC->CR1 & RCC_CR1_HSEON) != 0U);
    CHECK_EQ(RCC->CR2, 0x10300000UL);               /* PSI: HSE, 24 MHz ref, 144 MHz out */
    CHECK_EQ(FLASH->ACR, 0x24U);                    /* 4 wait states, programming delay 2 */
    CHECK((RCC->CR1 & RCC_CR1_PSISON) != 0U);
    CHECK_EQ(Mcu_GetPllStatus(), MCU_PLL_LOCKED);

    CHECK_EQ(Mcu_DistributePllClock(), E_OK);
    CHECK_EQ(RCC->CFGR1 & RCC_CFGR1_SW, RCC_CFGR1_SW);        /* SW = PSIS */
    CHECK_EQ(RCC->CFGR2 & (RCC_CFGR2_HPRE | RCC_CFGR2_PPRE1 | RCC_CFGR2_PPRE2 | RCC_CFGR2_PPRE3), 0U);
    CHECK_EQ(Mcu_GetSysClockHz(), 144000000UL);
    CHECK_EQ(Det_GetStoredCount(), 0U);
}

static void test_invalid_clock_id(void)
{
    setup();
    Mcu_Init(&Mcu_Config);
    CHECK_EQ(Mcu_InitClock(5U), E_NOT_OK);
    expect_last_det(MCU_INITCLOCK_ID, MCU_E_PARAM_CLOCK);
}

static void test_hse_timeout(void)
{
    setup();
    Stub_HseStuck = 1U;                              /* crystal never ready */
    Mcu_Init(&Mcu_Config);
    CHECK_EQ(Mcu_InitClock(MCU_CLOCK_CONFIG_DEFAULT), E_NOT_OK);
    expect_last_det(MCU_INITCLOCK_ID, MCU_E_TIMEOUT);
    CHECK_EQ(RCC->CR2, 0U);                          /* PSI never configured */
    CHECK_EQ(FLASH->ACR, 0U);
}

static void test_psi_never_ready(void)
{
    setup();
    Stub_PsiStuck = 1U;
    Mcu_Init(&Mcu_Config);
    CHECK_EQ(Mcu_InitClock(MCU_CLOCK_CONFIG_DEFAULT), E_OK);   /* started, not yet ready */
    CHECK_EQ(Mcu_GetPllStatus(), MCU_PLL_UNLOCKED);
    CHECK_EQ(Mcu_DistributePllClock(), E_NOT_OK);
    expect_last_det(MCU_DISTRIBUTEPLLCLOCK_ID, MCU_E_PLL_NOT_LOCKED);
    CHECK_EQ(RCC->CFGR1 & RCC_CFGR1_SW, 0U);         /* SYSCLK source unchanged */
}

static void test_distribute_requires_started_psi(void)
{
    setup();                                         /* InitClock never called */
    Mcu_Init(&Mcu_Config);
    CHECK_EQ(Mcu_DistributePllClock(), E_NOT_OK);
    expect_last_det(MCU_DISTRIBUTEPLLCLOCK_ID, MCU_E_PLL_NOT_LOCKED);
    CHECK_EQ(RCC->CFGR1 & RCC_CFGR1_SW, 0U);
}

static void test_switch_timeout(void)
{
    setup();
    Stub_SwitchStuck = 1U;                           /* SWS never follows SW */
    Mcu_Init(&Mcu_Config);
    CHECK_EQ(Mcu_InitClock(MCU_CLOCK_CONFIG_DEFAULT), E_OK);
    CHECK_EQ(Mcu_DistributePllClock(), E_NOT_OK);
    expect_last_det(MCU_DISTRIBUTEPLLCLOCK_ID, MCU_E_TIMEOUT);
}

static void test_psi_reconfig_refused_while_running(void)
{
    setup();
    RCC->CR1 = RCC_CR1_HSEON | RCC_CR1_PSISON | RCC_CR1_PSISRDY;   /* PSI already running */
    Mcu_Init(&Mcu_Config);
    CHECK_EQ(Mcu_InitClock(MCU_CLOCK_CONFIG_DEFAULT), E_NOT_OK);
    expect_last_det(MCU_INITCLOCK_ID, MCU_E_SEQUENCE);
    CHECK_EQ(RCC->CR2, 0U);                          /* configuration untouched */
}

static void test_perform_reset(void)
{
    setup();
    Mcu_PerformReset();
    CHECK_EQ(Stub_ResetCount, 1U);
}

int main(void)
{
    RUN(test_uninit_is_reported);
    RUN(test_enum_values_follow_sws);
    RUN(test_init_null_pointer);
    RUN(test_reset_reason_decoded_and_cleared);
    RUN(test_clock_sequence_success);
    RUN(test_invalid_clock_id);
    RUN(test_hse_timeout);
    RUN(test_psi_never_ready);
    RUN(test_distribute_requires_started_psi);
    RUN(test_switch_timeout);
    RUN(test_psi_reconfig_refused_while_running);
    RUN(test_perform_reset);
    return UT_RESULT();
}
