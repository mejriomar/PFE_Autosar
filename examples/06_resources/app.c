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
    (void)GetResource(RES_SHARED);         /* EX_LOW is raised to the ceiling priority (3) */
    Ex_Log('a');
    (void)ActivateTask(EX_HIGH);           /* higher priority, but blocked: EX_LOW holds the ceiling */
    Ex_Log('b');                           /* protected critical section */
    (void)ReleaseResource(RES_SHARED);     /* back to the normal priority: EX_HIGH runs here */
    Ex_Log('c');
    Ex_Verdict("abHc");
    (void)TerminateTask();
}

TASK(Ex_High)
{
    (void)GetResource(RES_SHARED);         /* free: no waiting, no deadlock */
    Ex_Log('H');
    (void)ReleaseResource(RES_SHARED);
    (void)TerminateTask();
}
