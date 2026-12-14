#include "utest.h"
#include "Dio.h"
#include "Det.h"
#include "stm32c5xx.h"

extern uint32 SchM_Test_Primask;

/* Fresh state: registers cleared, DET empty. */
static void setup(void)
{
    Stub_ResetAll();
    Det_Init();
}

static void expect_last_det(uint8 api, uint8 err)
{
    Det_EntryType e;

    CHECK_EQ(Det_GetLastError(&e), E_OK);
    CHECK_EQ(e.ModuleId, DIO_MODULE_ID);
    CHECK_EQ(e.InstanceId, DIO_INSTANCE_ID);
    CHECK_EQ(e.ApiId, api);
    CHECK_EQ(e.ErrorId, err);
}

/* Must run first: the driver is still uninitialised. */
static void test_uninit_is_reported(void)
{
    setup();
    CHECK_EQ(Dio_ReadChannel(DIO_LED_GREEN), STD_LOW);
    expect_last_det(DIO_READCHANNEL_ID, DIO_E_UNINIT);

    Dio_WriteChannel(DIO_LED_GREEN, STD_HIGH);
    expect_last_det(DIO_WRITECHANNEL_ID, DIO_E_UNINIT);
    CHECK_EQ(GPIOA->BSRR, 0U);                      /* no register access */

    CHECK_EQ(Dio_FlipChannel(DIO_LED_GREEN), STD_LOW);
    expect_last_det(DIO_FLIPCHANNEL_ID, DIO_E_UNINIT);
}

static void test_init_null_pointer(void)
{
    setup();
    Dio_Init(NULL_PTR);
    expect_last_det(DIO_INIT_ID, DIO_E_PARAM_POINTER);
    Dio_WriteChannel(DIO_LED_GREEN, STD_HIGH);      /* still uninitialised */
    expect_last_det(DIO_WRITECHANNEL_ID, DIO_E_UNINIT);
}

static void test_write_uses_bsrr(void)
{
    setup();
    Dio_Init(&Dio_Config);

    Dio_WriteChannel(DIO_LED_GREEN, STD_HIGH);
    CHECK_EQ(GPIOA->BSRR, 1UL << 5);                /* set bit 5   */
    Dio_WriteChannel(DIO_LED_GREEN, STD_LOW);
    CHECK_EQ(GPIOA->BRR, 1UL << 5);                 /* LL reset writes BRR */
    CHECK_EQ(Det_GetStoredCount(), 0U);
}

static void test_read_channel(void)
{
    setup();
    Dio_Init(&Dio_Config);

    *(volatile uint32_t *)&GPIOC->IDR = 1UL << 13;   /* hardware drives IDR */
    CHECK_EQ(Dio_ReadChannel(DIO_BTN_USER), STD_HIGH);
    *(volatile uint32_t *)&GPIOC->IDR = 0U;   /* hardware drives IDR */
    CHECK_EQ(Dio_ReadChannel(DIO_BTN_USER), STD_LOW);
}

static void test_flip_channel(void)
{
    setup();
    Dio_Init(&Dio_Config);

    GPIOA->ODR = 0U;
    CHECK_EQ(Dio_FlipChannel(DIO_LED_GREEN), STD_HIGH);
    CHECK_EQ(GPIOA->BSRR, 1UL << 5);

    GPIOA->ODR = 1UL << 5;
    CHECK_EQ(Dio_FlipChannel(DIO_LED_GREEN), STD_LOW);
    CHECK_EQ(GPIOA->BSRR, 1UL << 21);               /* toggle: ODR high -> BSRR reset half */

    CHECK_EQ(SchM_Test_Primask, 0U);                /* critical section released */
}

static void test_invalid_channel_id(void)
{
    setup();
    Dio_Init(&Dio_Config);

    Dio_WriteChannel(DIO_CHANNEL_COUNT, STD_HIGH);
    expect_last_det(DIO_WRITECHANNEL_ID, DIO_E_PARAM_INVALID_CHANNEL_ID);
    CHECK_EQ(GPIOA->BSRR, 0U);                      /* nothing written */

    CHECK_EQ(Dio_ReadChannel(200U), STD_LOW);
    expect_last_det(DIO_READCHANNEL_ID, DIO_E_PARAM_INVALID_CHANNEL_ID);

    CHECK_EQ(Dio_FlipChannel(200U), STD_LOW);
    expect_last_det(DIO_FLIPCHANNEL_ID, DIO_E_PARAM_INVALID_CHANNEL_ID);
    CHECK_EQ(Det_GetStoredCount(), 3U);
}

int main(void)
{
    RUN(test_uninit_is_reported);
    RUN(test_init_null_pointer);
    RUN(test_write_uses_bsrr);
    RUN(test_read_channel);
    RUN(test_flip_channel);
    RUN(test_invalid_channel_id);
    return UT_RESULT();
}
