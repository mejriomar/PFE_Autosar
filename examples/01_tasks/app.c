#include "Os.h"
#include "EcuM.h"
#include "Ex_Log.h"

/* OS_TASK_INIT is the first task: StartupHook (main.c) activates it when the OS starts. */
TASK(Ex_Init)
{
    TaskStateType st = SUSPENDED;

    EcuM_StartupTwo();
    Ex_Log('I');
    (void)ActivateTask(EX_A);              /* EX_A becomes READY (priority 2 < 3: it has to wait) */
    (void)GetTaskState(EX_A, &st);
    if (st == READY) { Ex_Log('r'); }
    (void)TerminateTask();                 /* a task must always end with TerminateTask */
}

TASK(Ex_A)
{
    TaskType me = INVALID_TASK;

    Ex_Log('A');
    (void)GetTaskID(&me);
    if (me == EX_A) { Ex_Log('='); }
    (void)ActivateTask(EX_B);
    (void)TerminateTask();
}

TASK(Ex_B)
{
    Ex_Log('B');
    Ex_Verdict("IrA=B");
    (void)TerminateTask();
}
