/* GENERATED FILE - DO NOT EDIT.
 * Generator : cfggen 0.1.0
 * Source    : config.yaml (sha256 f9afbf677e05)
 * Module    : Os
 */
#ifndef OS_CFG_H
#define OS_CFG_H

#include "Os_Types.h"

#define OS_DEV_ERROR_DETECT  (STD_ON)
#define OS_STACK_CHECK       (STD_ON)

#define OS_CPU_HZ            (144000000UL)
#define OS_TICK_HZ           (1000UL)

/* Hooks (the application provides the enabled ones) */
#define OS_HOOK_STARTUP      (STD_ON)
#define OS_HOOK_SHUTDOWN     (STD_OFF)
#define OS_HOOK_ERROR        (STD_OFF)
#define OS_HOOK_PRETASK      (STD_OFF)
#define OS_HOOK_POSTTASK     (STD_OFF)

/* Application modes (OSDEFAULTAPPMODE is defined in Os_Types.h) */
#define OS_APPMODE_COUNT     (1U)

/* Counters */
#define OS_COUNTER_SYSTEM  ((CounterType)0U)
#define OS_COUNTER_COUNT     (1U)

/* Events (one bit each) */

/* Tasks (id; priority: higher = more urgent) */
#define OS_TASK_INIT  ((TaskType)0U)   /* priority 5, entry Ex_Init */
#define EX_A  ((TaskType)1U)   /* priority 2, entry Ex_A */
#define EX_B  ((TaskType)2U)   /* priority 2, entry Ex_B */
#define EX_C  ((TaskType)3U)   /* priority 2, entry Ex_C */
#define EX_D  ((TaskType)4U)   /* priority 2, entry Ex_D */
#define OS_TASK_COUNT        (5U)

/* Resources (RES_SCHEDULER is predefined) */
#define RES_SCHEDULER  ((ResourceType)0U)   /* ceiling priority 5 */
#define OS_RESOURCE_COUNT    (1U)

/* Alarms */
#define OS_ALARM_COUNT       (0U)
/* storage size: never zero, so that a configuration without alarm is valid C */
#define OS_ALARM_SLOTS       (1U)

/* Schedule tables */
#define ST_FIRST  ((ScheduleTableType)0U)
#define ST_SECOND  ((ScheduleTableType)1U)
#define OS_SCHEDTBL_COUNT    (2U)
/* storage sizes: never zero, so that a configuration without schedule table is valid C */
#define OS_SCHEDTBL_SLOTS    (2U)
#define OS_EP_SLOTS          (4U)
#define OS_EPACT_SLOTS       (4U)

/* Counter constants (OSEK 13.6.4); the unsuffixed ones belong to the system counter */
#define OSMAXALLOWEDVALUE_OS_COUNTER_SYSTEM  (4294967295UL)
#define OSTICKSPERBASE_OS_COUNTER_SYSTEM     (1UL)
#define OSMINCYCLE_OS_COUNTER_SYSTEM         (1UL)
#define OSMAXALLOWEDVALUE    OSMAXALLOWEDVALUE_OS_COUNTER_SYSTEM
#define OSTICKSPERBASE       OSTICKSPERBASE_OS_COUNTER_SYSTEM
#define OSMINCYCLE           OSMINCYCLE_OS_COUNTER_SYSTEM
#define OSTICKDURATION       (1000000UL)   /* ns */

/* Internal resources (assigned to tasks, never used by the application) */

/* ISR objects */
#define OS_ISR_COUNT         (0U)

/* Task entry points and alarm callbacks, provided by the application / BSW */
extern TASK(Ex_Init);
extern TASK(Ex_A);
extern TASK(Ex_B);
extern TASK(Ex_C);
extern TASK(Ex_D);

#endif /* OS_CFG_H */
