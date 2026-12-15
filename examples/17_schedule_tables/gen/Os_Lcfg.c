/* GENERATED FILE - DO NOT EDIT.
 * Generator : cfggen 0.1.0
 * Source    : config.yaml (sha256 f9afbf677e05)
 * Module    : Os
 */
#include "Os.h"
#include "Os_Internal.h"

/* Task stacks: word 0 holds the stack-overflow canary */
static Os_StackWordType Os_Stack_OS_TASK_INIT[256U] __attribute__((aligned(8)));
static Os_StackWordType Os_Stack_EX_A[256U] __attribute__((aligned(8)));
static Os_StackWordType Os_Stack_EX_B[256U] __attribute__((aligned(8)));
static Os_StackWordType Os_Stack_EX_C[256U] __attribute__((aligned(8)));
static Os_StackWordType Os_Stack_EX_D[256U] __attribute__((aligned(8)));

const Os_TaskConfigType Os_TaskConfig[OS_TASK_COUNT] =
{
    { Ex_Init, 5U, 1U, (uint8)(0U), 0U, 0x00000001UL, Os_Stack_OS_TASK_INIT, 256U },   /* OS_TASK_INIT */
    { Ex_A, 2U, 1U, (uint8)(0U), 0U, 0x00000001UL, Os_Stack_EX_A, 256U },   /* EX_A */
    { Ex_B, 2U, 1U, (uint8)(0U), 0U, 0x00000001UL, Os_Stack_EX_B, 256U },   /* EX_B */
    { Ex_C, 2U, 1U, (uint8)(0U), 0U, 0x00000001UL, Os_Stack_EX_C, 256U },   /* EX_C */
    { Ex_D, 2U, 1U, (uint8)(0U), 0U, 0x00000001UL, Os_Stack_EX_D, 256U }   /* EX_D */
};

const Os_ResourceConfigType Os_ResourceConfig[OS_RESOURCE_COUNT] =
{
    { 5U, 0U }   /* RES_SCHEDULER */
};

const Os_CounterConfigType Os_CounterConfig[OS_COUNTER_COUNT] =
{
    { 4294967295UL, 1UL, 1UL, TRUE }   /* OS_COUNTER_SYSTEM */
};

const Os_AlarmConfigType Os_AlarmConfig[OS_ALARM_SLOTS] =
{
    { (CounterType)0U, OS_ACTION_ACTIVATETASK, INVALID_TASK, 0UL, (CounterType)0U, 0, 0UL, 0UL, OS_AUTOSTART_NONE, 0UL }   /* placeholder: no alarm configured */
};

/* Schedule tables: tables -> expiry points -> actions (flat arrays) */
const Os_SchedTblConfigType Os_SchedTblConfig[OS_SCHEDTBL_SLOTS] =
{
    { (CounterType)0U, 6UL, FALSE, 0U, 3U, OS_AUTOSTART_NONE, 0UL, 0x00000000UL },   /* ST_FIRST */
    { (CounterType)0U, 3UL, FALSE, 3U, 1U, OS_AUTOSTART_NONE, 0UL, 0x00000000UL }   /* ST_SECOND */
};

const Os_ExpiryPointConfigType Os_ExpiryPointConfig[OS_EP_SLOTS] =
{
    { 0UL, 0U, 1U },
    { 2UL, 1U, 1U },
    { 4UL, 2U, 1U },
    { 1UL, 3U, 1U }
};

const Os_EpActionConfigType Os_EpActionConfig[OS_EPACT_SLOTS] =
{
    { EX_A, 0x00000000UL },   /* ActivateTask */
    { EX_B, 0x00000000UL },   /* ActivateTask */
    { EX_C, 0x00000000UL },   /* ActivateTask */
    { EX_D, 0x00000000UL }   /* ActivateTask */
};

