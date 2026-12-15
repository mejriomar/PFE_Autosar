/* GENERATED FILE - DO NOT EDIT.
 * Generator : cfggen 0.1.0
 * Source    : config_default.yaml (sha256 11ba58fcf057)
 * Module    : Os
 */
#include "Os.h"
#include "Os_Internal.h"

/* Task stacks: word 0 holds the stack-overflow canary */
static Os_StackWordType Os_Stack_OS_TASK_INIT[256U] __attribute__((aligned(8)));
static Os_StackWordType Os_Stack_OS_TASK_BSW_10MS[256U] __attribute__((aligned(8)));
static Os_StackWordType Os_Stack_OS_TASK_APP_100MS[256U] __attribute__((aligned(8)));

const Os_TaskConfigType Os_TaskConfig[OS_TASK_COUNT] =
{
    { OsTask_Init, 3U, 1U, (uint8)(0U), 0U, 0x00000001UL, Os_Stack_OS_TASK_INIT, 256U },   /* OS_TASK_INIT */
    { OsTask_Bsw10ms, 2U, 1U, (uint8)(0U), 0U, 0x00000001UL, Os_Stack_OS_TASK_BSW_10MS, 256U },   /* OS_TASK_BSW_10MS */
    { OsTask_App100ms, 1U, 1U, (uint8)(0U), 0U, 0x00000001UL, Os_Stack_OS_TASK_APP_100MS, 256U }   /* OS_TASK_APP_100MS */
};

const Os_ResourceConfigType Os_ResourceConfig[OS_RESOURCE_COUNT] =
{
    { 3U, 0U }   /* RES_SCHEDULER */
};

const Os_CounterConfigType Os_CounterConfig[OS_COUNTER_COUNT] =
{
    { 4294967295UL, 1UL, 1UL, TRUE }   /* OS_COUNTER_SYSTEM */
};

const Os_AlarmConfigType Os_AlarmConfig[OS_ALARM_SLOTS] =
{
    { (CounterType)0U, OS_ACTION_ACTIVATETASK, OS_TASK_BSW_10MS, 0x00000000UL, (CounterType)0U, NULL_PTR, 10UL, 10UL, OS_AUTOSTART_RELATIVE, 0x00000001UL },   /* OS_ALARM_BSW_10MS */
    { (CounterType)0U, OS_ACTION_ACTIVATETASK, OS_TASK_APP_100MS, 0x00000000UL, (CounterType)0U, NULL_PTR, 100UL, 100UL, OS_AUTOSTART_RELATIVE, 0x00000001UL }   /* OS_ALARM_APP_100MS */
};

/* Schedule tables: tables -> expiry points -> actions (flat arrays) */
const Os_SchedTblConfigType Os_SchedTblConfig[OS_SCHEDTBL_SLOTS] =
{
    { (CounterType)0U, 1UL, FALSE, 0U, 0U, OS_AUTOSTART_NONE, 0UL, 0UL }   /* placeholder: no schedule table */
};

const Os_ExpiryPointConfigType Os_ExpiryPointConfig[OS_EP_SLOTS] =
{
    { 0UL, 0U, 0U }   /* placeholder */
};

const Os_EpActionConfigType Os_EpActionConfig[OS_EPACT_SLOTS] =
{
    { INVALID_TASK, 0UL }   /* placeholder */
};

