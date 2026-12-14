#include "Os.h"
#include "EcuM.h"
#include "Ex_Log.h"

static TickType Now(void)
{
    TickType t = 0U;

    (void)GetCounterValue(OS_COUNTER_SYSTEM, &t);
    return t;
}

static void Spin(void)                     /* busy wait of several milliseconds */
{
    volatile uint32 i;

    for (i = 0U; i < 400000UL; i++) { }
}

TASK(Ex_Init)
{
    EcuM_StartupTwo();
    (void)ActivateTask(EX_MAIN);
    (void)TerminateTask();
}

TASK(Ex_Main)
{
    TickType t;

    t = Now();                             /* 1. DisableAllInterrupts: no more tick */
    DisableAllInterrupts();
    Spin();
    if (Now() == t) { Ex_Log('D'); }       /* the time did not advance */
    EnableAllInterrupts();

    t = Now();                             /* 2. SuspendAllInterrupts: can be nested */
    SuspendAllInterrupts();
    SuspendAllInterrupts();
    ResumeAllInterrupts();                 /* only one Resume: still masked */
    Spin();
    if (Now() == t) { Ex_Log('S'); }
    ResumeAllInterrupts();

    t = Now();                             /* 3. SuspendOSInterrupts: masks only the OS interrupts */
    SuspendOSInterrupts();
    Spin();
    if (Now() == t) { Ex_Log('O'); }
    ResumeOSInterrupts();

    DisableAllInterrupts();                /* 4. no task switch while interrupts are masked */
    (void)ActivateTask(EX_HIGH);
    Ex_Log('x');                           /* EX_HIGH is ready but does not run yet */
    EnableAllInterrupts();                 /* only here */
    Ex_Verdict("DSOxH");
    (void)TerminateTask();
}

TASK(Ex_High) { Ex_Log('H'); (void)TerminateTask(); }
