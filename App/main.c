/**
 * main.c - application entry point (v0).
 *
 * The application never touches STM32 registers: it uses Dio/Os identifiers.
 */
#include "EcuM.h"
#include "Os.h"

int main(void)
{
    if (EcuM_Init() != E_OK)
    {
        for (;;)
        {
            /* Safe state: clock/MCAL init failed, OS not started.
               The error is stored in DET (see Det_GetLastError). */
        }
    }

    StartOS(OSDEFAULTAPPMODE);

    for (;;)
    {
        /* never reached */
    }
}

void StartupHook(void)
{
    (void)ActivateTask(OS_TASK_INIT);
}
