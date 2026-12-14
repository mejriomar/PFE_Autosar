#include "Os.h"
#include "EcuM.h"
#include "Ex_Log.h"

TASK(Ex_Init)
{
    EcuM_StartupTwo();
    (void)ActivateTask(EX_LOW);
    (void)TerminateTask();
}

TASK(Ex_Low)
{
    Ex_Log('a');
    (void)ActivateTask(EX_MID);            /* higher priority: preempts EX_LOW immediately */
    Ex_Log('b');                           /* ... EX_LOW only resumes afterwards */
    (void)ActivateTask(EX_HIGH);
    Ex_Log('c');
    Ex_Verdict("aMbHc");
    (void)TerminateTask();
}

TASK(Ex_Mid)  { Ex_Log('M'); (void)TerminateTask(); }
TASK(Ex_High) { Ex_Log('H'); (void)TerminateTask(); }
