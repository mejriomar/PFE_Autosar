#include "Os.h"
#include "EcuM.h"
#include "Ex_Log.h"

TASK(Ex_Init)
{
    EcuM_StartupTwo();
    (void)ActivateTask(EX_MAIN);
    (void)TerminateTask();
}

TASK(Ex_Main)
{
    TickType start = 0U, v = 0U, elapsed = 0U;
    uint8 i;

    (void)GetCounterValue(CNT_SW, &start);
    (void)SetRelAlarm(AL_HIT, 3U, 0U);     /* when CNT_SW has advanced by 3 */
    for (i = 0U; i < 12U; i++)             /* 12 steps: the counter wraps around (modulo 10) */
    {
        (void)IncrementCounter(CNT_SW);    /* WE advance this counter, not the hardware */
        (void)GetCounterValue(CNT_SW, &v);
        Ex_Log((char)('0' + v));
    }
    (void)GetElapsedValue(CNT_SW, &start, &elapsed);
    if (elapsed == 2U) { Ex_Log('E'); }    /* 12 steps modulo 10 = 2 */
    Ex_Verdict("12T3456789012E");
    (void)TerminateTask();
}

TASK(Ex_Hit) { Ex_Log('T'); (void)TerminateTask(); }
