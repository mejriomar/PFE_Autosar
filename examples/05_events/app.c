#include "Os.h"
#include "EcuM.h"
#include "Ex_Log.h"

TASK(Ex_Init)
{
    EcuM_StartupTwo();
    (void)ActivateTask(EX_WAITER);
    (void)ActivateTask(EX_SENDER);
    (void)TerminateTask();
}

TASK(Ex_Waiter)                            /* extended task: the only kind that can wait for an event */
{
    EventMaskType ev = 0U;
    boolean stop = FALSE;

    Ex_Log('w');
    while (stop == FALSE)
    {
        (void)WaitEvent(EV_GO | EV_STOP);  /* WAITING: uses no CPU time */
        (void)GetEvent(EX_WAITER, &ev);
        (void)ClearEvent(ev);
        if ((ev & EV_GO) != 0U)   { Ex_Log('g'); }
        if ((ev & EV_STOP) != 0U) { Ex_Log('p'); stop = TRUE; }
    }
    (void)TerminateTask();
}

TASK(Ex_Sender)
{
    Ex_Log('s');
    (void)SetEvent(EX_WAITER, EV_GO);      /* wakes EX_WAITER, which has a higher priority: it runs now */
    Ex_Log('e');
    (void)SetEvent(EX_WAITER, EV_STOP);
    Ex_Log('z');
    Ex_Verdict("wsgepz");
    (void)TerminateTask();
}
