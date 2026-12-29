#include "utest.h"
#include "Port.h"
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
    CHECK_EQ(e.ModuleId, PORT_MODULE_ID);
    CHECK_EQ(e.ApiId, api);
    CHECK_EQ(e.ErrorId, err);
}

/* Must run first: Port is still uninitialised. */
static void test_set_direction_before_init(void)
{
    setup();
    Port_SetPinMode(0U, 1U);                       /* still uninitialised */
    expect_last_det(PORT_SETPINMODE_ID, PORT_E_UNINIT);
    Port_RefreshPortDirection();
    expect_last_det(PORT_REFRESHPORTDIRECTION_ID, PORT_E_UNINIT);
    Port_SetPinDirection(PORT_PIN_LED_GREEN, PORT_PIN_IN);
    expect_last_det(PORT_SETPINDIRECTION_ID, PORT_E_UNINIT);
}

static void test_init_null_pointer(void)
{
    setup();
    Port_Init(NULL_PTR);
    expect_last_det(PORT_INIT_ID, PORT_E_PARAM_POINTER);
    CHECK_EQ(RCC->AHB2ENR, 0U);                     /* nothing touched */
}

static void test_init_configures_pins(void)
{
    setup();
    GPIOA->MODER = 0xFFFFFFFFUL;                    /* all bits 1: others must survive */
    GPIOC->MODER = 0xFFFFFFFFUL;

    Port_Init(&Port_Config);

    CHECK_EQ(RCC->AHB2ENR, 0x5U);                   /* GPIOA and GPIOC clocks */
    /* PA5: output push-pull, low speed, no pull, initial level low */
    CHECK_EQ(GPIOA->MODER, (0xFFFFFFFFUL & ~(3UL << 10)) | (1UL << 10));
    CHECK_EQ(GPIOA->BRR, 1UL << 5);                 /* initial level low (LL reset -> BRR) */
    CHECK_EQ((GPIOA->OTYPER >> 5) & 1UL, 0U);
    CHECK_EQ((GPIOA->OSPEEDR >> 10) & 3UL, 0U);
    CHECK_EQ((GPIOA->PUPDR >> 10) & 3UL, 0U);
    /* PC13: input */
    CHECK_EQ((GPIOC->MODER >> 26) & 3UL, 0U);
    CHECK_EQ(GPIOC->MODER, 0xFFFFFFFFUL & ~(3UL << 26));
    CHECK_EQ(Det_GetStoredCount(), 0U);
}

static void test_direction_unchangeable_by_default(void)
{
    uint32 before;

    setup();
    Port_Init(&Port_Config);
    before = GPIOA->MODER;

    Port_SetPinDirection(PORT_PIN_LED_GREEN, PORT_PIN_IN);
    expect_last_det(PORT_SETPINDIRECTION_ID, PORT_E_DIRECTION_UNCHANGEABLE);
    CHECK_EQ(GPIOA->MODER, before);                 /* register untouched */
}

static void test_invalid_pin_id(void)
{
    setup();
    Port_Init(&Port_Config);
    Port_SetPinDirection(PORT_PIN_COUNT, PORT_PIN_OUT);
    expect_last_det(PORT_SETPINDIRECTION_ID, PORT_E_PARAM_PIN);
}

static void test_new_apis_and_checks(void)
{
    setup();
    Port_Init(&Port_Config);
    Port_SetPinMode(PORT_PIN_COUNT, 1U);
    expect_last_det(PORT_SETPINMODE_ID, PORT_E_PARAM_PIN);
    Port_SetPinMode(PORT_PIN_LED_GREEN, 16U);
    expect_last_det(PORT_SETPINMODE_ID, PORT_E_PARAM_INVALID_MODE);
    Port_SetPinMode(PORT_PIN_LED_GREEN, 1U);
    expect_last_det(PORT_SETPINMODE_ID, PORT_E_MODE_UNCHANGEABLE);
    Port_SetPinDirection(PORT_PIN_LED_GREEN, (Port_PinDirectionType)7);
    expect_last_det(PORT_SETPINDIRECTION_ID, PORT_E_PARAM_INVALID_DIRECTION);

    GPIOA->MODER = 0U;                              /* corrupt the LED direction */
    Port_RefreshPortDirection();
    CHECK_EQ((GPIOA->MODER >> 10) & 3U, 1U);   /* output */
}

int main(void)
{
    RUN(test_set_direction_before_init);
    RUN(test_init_null_pointer);
    RUN(test_init_configures_pins);
    RUN(test_direction_unchangeable_by_default);
    RUN(test_invalid_pin_id);
    RUN(test_new_apis_and_checks);
    return UT_RESULT();
}
