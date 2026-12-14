#include "Os.h"
#include "EcuM.h"
#include "Ex_Log.h"
#include "Os_Internal.h"        /* only to SIMULATE the overflow (see README) */

void ShutdownHook(StatusType Error)
{
    Ex_Log('H');
    if (Error == E_OS_STACKFAULT) { Ex_Log('F'); }
    Ex_Verdict("bHF");
}

TASK(Ex_Init)
{
    EcuM_StartupTwo();
    (void)ActivateTask(EX_BAD);
    (void)TerminateTask();
}

TASK(Ex_Bad)
{
    Ex_Log('b');
    /* Simulates a stack overflow: the last word of the stack (the canary) is overwritten.
     * A real overflow (large local array, deep recursion) does the same thing. */
    Os_TaskConfig[EX_BAD].stack[0] = 0U;
    (void)TerminateTask();                 /* at the next task switch the OS sees the broken canary */
}
