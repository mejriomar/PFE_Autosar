#include "Os.h"
#include "EcuM.h"
#include "Ex_Log.h"
#include "stm32c5xx.h"

TASK(Ex_Init)
{
    EcuM_StartupTwo();
    (void)ActivateTask(EX_LOW);
    (void)TerminateTask();
}

/* Category 2 ISR: the OS wraps it (generated EXTI0_IRQHandler) and checks at its end
 * that no resource is held and interrupts are enabled. */
ISR(Ex_Isr)
{
    Ex_Log('I');
    (void)GetResource(RES_ISR);        /* an ISR may use a resource it is configured for */
    (void)ReleaseResource(RES_ISR);
    (void)ActivateTask(EX_HIGH);       /* dispatched when the ISR returns (PendSV) */
}

TASK(Ex_Low)
{
    Ex_Log('a');
    NVIC_SetPendingIRQ(EXTI0_IRQn);    /* software trigger of the interrupt */
    __DSB();
    __ISB();
    Ex_Log('b');                       /* after the ISR and after EX_HIGH */
    Ex_Verdict("aIHb");
    (void)TerminateTask();
}

TASK(Ex_High)
{
    Ex_Log('H');
    (void)TerminateTask();
}
