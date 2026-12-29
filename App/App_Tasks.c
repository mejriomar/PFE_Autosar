/**
 * App_Tasks.c - OS tasks of the demo application (v0).
 *
 *  OsTask_Init     post-OS initialisation, then ECU state RUN
 *  OsTask_Bsw10ms  placeholder for BSW main functions (period from the config)
 *  OsTask_App100ms toggles the green LED
 */
#include "Os.h"
#include "EcuM.h"
#include "Dio.h"

static volatile uint32 App_Bsw10msCount;

TASK(OsTask_Init)
{
    EcuM_StartupTwo();
    (void)TerminateTask();
}

TASK(OsTask_Bsw10ms)
{
    App_Bsw10msCount++;
    EcuM_MainFunction();         /* other BSW MainFunctions will be called here */
    (void)TerminateTask();
}

TASK(OsTask_App100ms)
{
    (void)Dio_FlipChannel(DIO_LED_GREEN);
    (void)TerminateTask();
}
