#include "Os.h"
#include "EcuM.h"
#include "Ex_Log.h"

TASK(Ex_Init)
{
    EcuM_StartupTwo();
    (void)ActivateTask(EX_NP);
    (void)TerminateTask();
}

TASK(Ex_Np)                                /* "schedule: non" in config.yaml */
{
    Ex_Log('a');
    (void)ActivateTask(EX_HIGH);           /* higher priority, but EX_NP is NOT preemptible */
    Ex_Log('b');                           /* EX_NP keeps running */
    (void)Schedule();                      /* explicit rescheduling point: EX_HIGH runs now */
    Ex_Log('c');
    Ex_Verdict("abHc");
    (void)TerminateTask();
}

TASK(Ex_High) { Ex_Log('H'); (void)TerminateTask(); }
