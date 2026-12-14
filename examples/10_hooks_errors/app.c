#include "Os.h"
#include "EcuM.h"
#include "Ex_Log.h"

static volatile uint16 PreCount, PostCount;

/* Called by the OS every time a service fails. */
void ErrorHook(StatusType Error)
{
    if ((Error == E_OS_ID) && (OSErrorGetServiceId() == OSServiceId_ActivateTask)) { Ex_Log('A'); }
    else if (Error == E_OS_NOFUNC)     { Ex_Log('N'); }
    else if (Error == E_OS_MISSINGEND) { Ex_Log('M'); }
    else                               { Ex_Log('?'); }
}
void PreTaskHook(void)  { PreCount++; }    /* before each task execution */
void PostTaskHook(void) { PostCount++; }   /* after each task execution */

TASK(Ex_Init)
{
    EcuM_StartupTwo();
    (void)ActivateTask(EX_MAIN);
    (void)TerminateTask();
}

TASK(Ex_Ret)                               /* forgets TerminateTask() on purpose */
{
    Ex_Log('r');
}

TASK(Ex_Main)
{
    (void)ActivateTask((TaskType)OS_TASK_COUNT);   /* invalid identifier     -> E_OS_ID */
    (void)ReleaseResource(RES_SCHEDULER);          /* resource not held      -> E_OS_NOFUNC */
    (void)ActivateTask(EX_RET);                    /* ends without Terminate -> E_OS_MISSINGEND */
    if ((PreCount > 0U) && (PostCount > 0U)) { Ex_Log('P'); }
    Ex_Verdict("ANrMP");
    (void)TerminateTask();
}
