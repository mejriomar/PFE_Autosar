/**
 * main.c - entry point of the example.
 *
 * 1. EcuM_Init()  : Det, MCU clock (144 MHz), Port           (before the OS)
 * 2. StartOS()    : starts the OS; it never returns
 * 3. StartupHook(): called by StartOS before the first task is dispatched.
 *                   It activates OS_TASK_INIT, which then calls EcuM_StartupTwo() (Dio_Init)
 *                   and starts the scenario of the example (see app.c).
 */
#include "EcuM.h"
#include "Os.h"

int main(void)
{
    if (EcuM_Init() != E_OK)
    {
        for (;;)
        {
            /* safe state: clock/MCAL initialisation failed, the OS is not started */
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
