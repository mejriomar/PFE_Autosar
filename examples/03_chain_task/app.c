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
    Ex_Log('A');
    (void)ChainTask(EX_B);                 /* terminates EX_A AND activates EX_B in one operation */
    Ex_Log('x');                           /* never reached */
}

TASK(Ex_B)
{
    Ex_Log('B');
    (void)ChainTask(EX_C);
}

TASK(Ex_C)
{
    Ex_Log('C');
    Ex_Verdict("ABC");
    (void)TerminateTask();
}
