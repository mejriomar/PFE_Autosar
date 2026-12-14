#include "Os.h"
#include "EcuM.h"
#include "Ex_Log.h"

TASK(Ex_Init)
{
    EcuM_StartupTwo();
    (void)ActivateTask(EX_A);
    (void)TerminateTask();
}

TASK(Ex_A)
{
    Ex_Log('a');
    (void)ActivateTask(EX_B);      /* priority 2 > 1, but same group: EX_A keeps the CPU */
    Ex_Log('b');
    (void)ActivateTask(EX_HIGH);   /* priority 3 > group ceiling 2: preempts at once */
    Ex_Log('x');
    (void)Schedule();              /* leaves the group for a moment: EX_B runs here */
    Ex_Log('c');
    Ex_Verdict("abHxBc");
    (void)TerminateTask();
}

TASK(Ex_B)
{
    Ex_Log('B');
    (void)TerminateTask();
}

TASK(Ex_High)
{
    Ex_Log('H');
    (void)TerminateTask();
}
