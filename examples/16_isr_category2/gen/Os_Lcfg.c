/* GENERATED FILE - DO NOT EDIT.
 * Generator : cfggen 0.1.0
 * Source    : config.yaml (sha256 067138c0e9c9)
 * Module    : Os
 */
#include "Os.h"
#include "Os_Internal.h"
#include "stm32c5xx.h"      /* IRQn names of the device */

/* Task stacks: word 0 holds the stack-overflow canary */
static Os_StackWordType Os_Stack_OS_TASK_INIT[256U] __attribute__((aligned(8)));
static Os_StackWordType Os_Stack_EX_LOW[256U] __attribute__((aligned(8)));
static Os_StackWordType Os_Stack_EX_HIGH[256U] __attribute__((aligned(8)));

const Os_TaskConfigType Os_TaskConfig[OS_TASK_COUNT] =
{
    { Ex_Init, 5U, 1U, (uint8)(0U), 0U, 0x00000001UL, Os_Stack_OS_TASK_INIT, 256U },   /* OS_TASK_INIT */
    { Ex_Low, 1U, 1U, (uint8)(0U), 0U, 0x00000001UL, Os_Stack_EX_LOW, 256U },   /* EX_LOW */
    { Ex_High, 3U, 1U, (uint8)(0U), 0U, 0x00000001UL, Os_Stack_EX_HIGH, 256U }   /* EX_HIGH */
};

const Os_ResourceConfigType Os_ResourceConfig[OS_RESOURCE_COUNT] =
{
    { 5U, 0U },   /* RES_SCHEDULER */
    { 1U, OS_RESFLAG_ISR }   /* RES_ISR */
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

/* ISR objects: NVIC configuration applied by StartOS after StartupHook */
const Os_IsrConfigType Os_IsrConfig[OS_ISR_COUNT] =
{
    { (sint16)(EXTI0_IRQn), 2U, 3U }   /* Ex_Isr */
};

/* category 2: the OS brackets the user routine (checks at ISR exit, rescheduling after it) */
extern ISR(Ex_Isr);
void EXTI0_IRQHandler(void)
{
    ISRType previous = Os_Isr2_Enter(ISRID_Ex_Isr);

    Ex_Isr();
    Os_Isr2_Exit(previous);
}

