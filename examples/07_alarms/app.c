#include "Os.h"
#include "EcuM.h"
#include "Ex_Log.h"

static uint8 CycCount;

TASK(Ex_Init)
{
    TickType now = 0U;

    EcuM_StartupTwo();
    (void)GetCounterValue(OS_COUNTER_SYSTEM, &now);
    (void)SetRelAlarm(AL_CYC, 10U, 10U);                  /* in 10 ms, then every 10 ms */
    (void)SetRelAlarm(AL_ONE, 25U, 0U);                   /* once, in 25 ms */
    (void)SetAbsAlarm(AL_ABS, (TickType)(now + 35U), 0U); /* at the absolute date now + 35 */
    (void)TerminateTask();
}

TASK(Ex_Cyc)
{
    Ex_Log('c');
    CycCount++;
    if (CycCount == 5U)
    {
        (void)CancelAlarm(AL_CYC);         /* stops the cyclic alarm */
        Ex_Verdict("ccOcAcc");
    }
    (void)TerminateTask();
}

TASK(Ex_One) { Ex_Log('O'); (void)TerminateTask(); }
TASK(Ex_Abs) { Ex_Log('A'); (void)TerminateTask(); }
