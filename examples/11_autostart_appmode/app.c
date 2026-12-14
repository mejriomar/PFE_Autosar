#include "Os.h"
#include "EcuM.h"
#include "Ex_Log.h"

TASK(Ex_Init)
{
    EcuM_StartupTwo();
    Ex_Log('I');
    (void)TerminateTask();
}

TASK(Ex_Auto)                              /* activated automatically by StartOS, no ActivateTask */
{
    Ex_Log('a');
    if (GetActiveApplicationMode() == OSDEFAULTAPPMODE) { Ex_Log('m'); }
    (void)TerminateTask();
}

TASK(Ex_Late)                              /* activated by the autostart alarm at 20 ms */
{
    Ex_Log('T');
    Ex_Verdict("IamT");
    (void)TerminateTask();
}
