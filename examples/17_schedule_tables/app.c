#include "Os.h"
#include "EcuM.h"
#include "Ex_Log.h"

TASK(Ex_Init)
{
    ScheduleTableStatusType st = SCHEDULETABLE_STOPPED;

    EcuM_StartupTwo();
    (void)StartScheduleTableRel(ST_FIRST, 1U);       /* table starts in 1 tick; its first expiry point is at +0 */
    (void)NextScheduleTable(ST_FIRST, ST_SECOND);    /* ST_SECOND starts when ST_FIRST ends */
    (void)GetScheduleTableStatus(ST_SECOND, &st);
    if (st != SCHEDULETABLE_NEXT)
    {
        Ex_Log('!');                                 /* wrong state: the verdict will fail */
    }
    (void)TerminateTask();
}

/* The expiry points activate these tasks: ticks 1, 3, 5 (ST_FIRST), then 8 (ST_SECOND). */
TASK(Ex_A) { Ex_Log('A'); (void)TerminateTask(); }
TASK(Ex_B) { Ex_Log('B'); (void)TerminateTask(); }
TASK(Ex_C) { Ex_Log('C'); (void)TerminateTask(); }

TASK(Ex_D)
{
    Ex_Log('D');
    Ex_Verdict("ABCD");
    (void)TerminateTask();
}
