/**
 * stm32c5xx_stub.c - simulated peripherals, clock hardware model and SchM port state.
 */
#include <string.h>
#include <stm32c5xx.h>   /* angle: must resolve via -I, not this directory */
#include "Std_Types.h"

GPIO_TypeDef  Stub_GPIOA, Stub_GPIOB, Stub_GPIOC, Stub_GPIOD, Stub_GPIOH;
RCC_TypeDef   Stub_RCC;
FLASH_TypeDef Stub_FLASH;
uint32_t      Stub_ResetCount;
uint32_t      Stub_HseStuck, Stub_PsiStuck, Stub_SwitchStuck;

uint32 SchM_Test_Primask;
uint32 SchM_Test_MaskCount;

void Stub_ResetAll(void)
{
    (void)memset(&Stub_GPIOA, 0, sizeof(Stub_GPIOA));
    (void)memset(&Stub_GPIOB, 0, sizeof(Stub_GPIOB));
    (void)memset(&Stub_GPIOC, 0, sizeof(Stub_GPIOC));
    (void)memset(&Stub_GPIOD, 0, sizeof(Stub_GPIOD));
    (void)memset(&Stub_GPIOH, 0, sizeof(Stub_GPIOH));
    (void)memset(&Stub_RCC, 0, sizeof(Stub_RCC));
    (void)memset(&Stub_FLASH, 0, sizeof(Stub_FLASH));
    Stub_ResetCount     = 0U;
    Stub_HseStuck       = 0U;
    Stub_PsiStuck       = 0U;
    Stub_SwitchStuck    = 0U;
    SchM_Test_Primask   = 0U;
    SchM_Test_MaskCount = 0U;
}

/* Minimal model of the clock hardware: ready flags follow the enable bits and
   SWS follows SW, unless a fault is injected by the test. Called by the Mcu
   driver (UNIT_TEST seam) while it polls. */
void Stub_RccModelStep(void)
{
    if (((Stub_RCC.CR1 & RCC_CR1_HSEON) != 0U) && (Stub_HseStuck == 0U))
    {
        Stub_RCC.CR1 |= RCC_CR1_HSERDY;
    }
    if (((Stub_RCC.CR1 & RCC_CR1_PSISON) != 0U) && ((Stub_RCC.CR1 & RCC_CR1_HSERDY) != 0U)
        && (Stub_PsiStuck == 0U))
    {
        Stub_RCC.CR1 |= RCC_CR1_PSISRDY;
    }
    if (Stub_SwitchStuck == 0U)
    {
        Stub_RCC.CFGR1 = (Stub_RCC.CFGR1 & ~RCC_CFGR1_SWS) | ((Stub_RCC.CFGR1 & RCC_CFGR1_SW) << 3U);
    }
}

SCB_Type     Stub_SCB;
SysTick_Type Stub_SysTick;
