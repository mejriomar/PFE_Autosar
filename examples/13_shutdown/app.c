#include "Os.h"
#include "EcuM.h"
#include "Ex_Log.h"

/* Called by the OS when it stops, with the reason. After it returns the OS stops for good. */
void ShutdownHook(StatusType Error)
{
    Ex_Log('H');
    if (Error == E_OK) { Ex_Log('0'); }    /* shutdown requested by the application */
    Ex_Verdict("sH0");
}

TASK(Ex_Init)
{
    EcuM_StartupTwo();
    (void)ActivateTask(EX_MAIN);
    (void)TerminateTask();
}

TASK(Ex_Main)
{
    Ex_Log('s');
    ShutdownOS(E_OK);                      /* does not return */
}
