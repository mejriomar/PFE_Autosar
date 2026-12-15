/* GENERATED FILE - DO NOT EDIT.
 * Generator : cfggen 0.1.0
 * Source    : config.yaml (sha256 eb518f998e12)
 * Module    : Os
 */
#include "Os.h"
#include "Os_Internal.h"

/* Task stacks: word 0 holds the stack-overflow canary */
static Os_StackWordType Os_Stack_OS_TASK_INIT[256U] __attribute__((aligned(8)));
static Os_StackWordType Os_Stack_EX_CYC[256U] __attribute__((aligned(8)));
static Os_StackWordType Os_Stack_EX_ONE[256U] __attribute__((aligned(8)));
static Os_StackWordType Os_Stack_EX_ABS[256U] __attribute__((aligned(8)));

const Os_TaskConfigType Os_TaskConfig[OS_TASK_COUNT] =
{
    { Ex_Init, 5U, 1U, (uint8)(0U), 0U, 0x00000001UL, Os_Stack_OS_TASK_INIT, 256U },   /* OS_TASK_INIT */
    { Ex_Cyc, 2U, 1U, (uint8)(0U), 0U, 0x00000001UL, Os_Stack_EX_CYC, 256U },   /* EX_CYC */
    { Ex_One, 2U, 1U, (uint8)(0U), 0U, 0x00000001UL, Os_Stack_EX_ONE, 256U },   /* EX_ONE */
    { Ex_Abs, 2U, 1U, (uint8)(0U), 0U, 0x00000001UL, Os_Stack_EX_ABS, 256U }   /* EX_ABS */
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
    { (CounterType)0U, OS_ACTION_ACTIVATETASK, EX_CYC, 0x00000000UL, (CounterType)0U, NULL_PTR, 0UL, 0UL, OS_AUTOSTART_NONE, 0x00000001UL },   /* AL_CYC */
    { (CounterType)0U, OS_ACTION_ACTIVATETASK, EX_ONE, 0x00000000UL, (CounterType)0U, NULL_PTR, 0UL, 0UL, OS_AUTOSTART_NONE, 0x00000001UL },   /* AL_ONE */
    { (CounterType)0U, OS_ACTION_ACTIVATETASK, EX_ABS, 0x00000000UL, (CounterType)0U, NULL_PTR, 0UL, 0UL, OS_AUTOSTART_NONE, 0x00000001UL }   /* AL_ABS */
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

