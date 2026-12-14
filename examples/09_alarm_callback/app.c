#include "Os.h"
#include "EcuM.h"
#include "Ex_Log.h"

static volatile uint8 CbCount;

/* Callback: runs INSIDE the tick interrupt, when the alarm expires. Keep it short and
 * do not call any blocking service from it. */
ALARMCALLBACK(Ex_Cb)
{
    Ex_Log('c');
    CbCount++;
}

TASK(Ex_Init)
{
    EcuM_StartupTwo();
    (void)ActivateTask(EX_MAIN);
    (void)TerminateTask();
}

TASK(Ex_Main)
{
    (void)SetRelAlarm(AL_CB, 10U, 10U);    /* callback every 10 ms */
    while (CbCount < 3U)
    {
        /* busy wait: the callback arrives by interrupt */
    }
    (void)CancelAlarm(AL_CB);
    Ex_Log('m');
    Ex_Verdict("cccm");
    (void)TerminateTask();
}
