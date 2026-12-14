/**
 * stm32c5xx.h - HOST wrapper of the real STM32C5 device header (unit tests only).
 * Includes ST's header unchanged (register layouts, bit definitions) and then points
 * the peripheral names to RAM instances. The real LL drivers (included afterwards,
 * which is why the redirection must happen here) therefore run unchanged on the PC.
 */
#ifndef STM32C5XX_HOST_WRAPPER_H
#define STM32C5XX_HOST_WRAPPER_H

#include_next "stm32c5xx.h"

extern GPIO_TypeDef  Stub_GPIOA, Stub_GPIOB, Stub_GPIOC, Stub_GPIOD, Stub_GPIOH;
extern RCC_TypeDef   Stub_RCC;
extern FLASH_TypeDef Stub_FLASH;
extern uint32_t      Stub_ResetCount;
extern uint32_t      Stub_HseStuck, Stub_PsiStuck, Stub_SwitchStuck;   /* fault injection */

#undef GPIOA
#undef GPIOB
#undef GPIOC
#undef GPIOD
#undef GPIOH
#undef RCC
#undef FLASH
#define GPIOA  (&Stub_GPIOA)
#define GPIOB  (&Stub_GPIOB)
#define GPIOC  (&Stub_GPIOC)
#define GPIOD  (&Stub_GPIOD)
#define GPIOH  (&Stub_GPIOH)
#define RCC    (&Stub_RCC)
#define FLASH  (&Stub_FLASH)

static inline void NVIC_SystemReset(void)
{
    Stub_ResetCount++;
}

/* Clears every simulated register, the fault flags and the SchM / reset counters. */
void Stub_ResetAll(void);

#endif /* STM32C5XX_HOST_WRAPPER_H */
