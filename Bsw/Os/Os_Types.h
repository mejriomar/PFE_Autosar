/**
 * Os_Types.h - OSEK OS 2.2.3 types and status codes.
 *
 * E_OS_ACCESS .. E_OS_VALUE (1..8) are the values of OSEK OS 2.2.3 chapter
 * 13.1. The codes above 8 are project / AUTOSAR additions.
 */
#ifndef OS_TYPES_H
#define OS_TYPES_H

#include "Std_Types.h"

typedef uint8   TaskType;
typedef TaskType *TaskRefType;
typedef uint8   AlarmType;
typedef uint8   CounterType;
typedef uint8   ResourceType;
typedef uint8   StatusType;
typedef uint8   AppModeType;
typedef uint8   TaskStateType;
typedef TaskStateType *TaskStateRefType;
typedef uint32  TickType;
typedef TickType *TickRefType;
typedef uint32  EventMaskType;
typedef EventMaskType *EventMaskRefType;
typedef uint8   ISRType;
typedef uint8   ScheduleTableType;
typedef uint8   ScheduleTableStatusType;
typedef ScheduleTableStatusType *ScheduleTableStatusRefType;

typedef struct
{
    TickType maxallowedvalue;     /* highest counter value before wrap  */
    TickType ticksperbase;        /* hardware ticks per counter unit    */
    TickType mincycle;            /* smallest cycle for a cyclic alarm  */
} AlarmBaseType;
typedef AlarmBaseType *AlarmBaseRefType;

typedef void (*Os_TaskEntryType)(void);
typedef void (*Os_AlarmCallbackType)(void);
typedef uint32 Os_StackWordType;

/* Declarations of application-provided objects */
#define TASK(name)           void name(void)
#define ISR(name)            void name(void)
#define ALARMCALLBACK(name)  void name(void)

#define OSDEFAULTAPPMODE   ((AppModeType)0U)
#define INVALID_TASK       ((TaskType)0xFFU)
#define OS_INVALID_TASK    INVALID_TASK
#define INVALID_ISR        ((ISRType)0xFFU)

/* Status codes */
#define E_OS_ACCESS        ((StatusType)1U)
#define E_OS_CALLEVEL      ((StatusType)2U)
#define E_OS_ID            ((StatusType)3U)
#define E_OS_LIMIT         ((StatusType)4U)
#define E_OS_NOFUNC        ((StatusType)5U)
#define E_OS_RESOURCE      ((StatusType)6U)
#define E_OS_STATE         ((StatusType)7U)
#define E_OS_VALUE         ((StatusType)8U)
#define E_OS_SERVICEID     ((StatusType)9U)
#define E_OS_ILLEGAL_ADDRESS ((StatusType)10U)
#define E_OS_MISSINGEND    ((StatusType)11U)
#define E_OS_DISABLEDINT   ((StatusType)12U)
#define E_OS_STACKFAULT    ((StatusType)13U)

/* Task states (OSEK/AUTOSAR names) */
#define OS_TASKSTATE_SUSPENDED  ((TaskStateType)0U)
#define OS_TASKSTATE_READY      ((TaskStateType)1U)
#define OS_TASKSTATE_RUNNING    ((TaskStateType)2U)
#define OS_TASKSTATE_WAITING    ((TaskStateType)3U)
#define SUSPENDED  OS_TASKSTATE_SUSPENDED
#define READY      OS_TASKSTATE_READY
#define RUNNING    OS_TASKSTATE_RUNNING
#define WAITING    OS_TASKSTATE_WAITING

/* Schedule table states (AUTOSAR OS) */
#define SCHEDULETABLE_STOPPED                 ((ScheduleTableStatusType)0U)
#define SCHEDULETABLE_NEXT                    ((ScheduleTableStatusType)1U)
#define SCHEDULETABLE_WAITING                 ((ScheduleTableStatusType)2U)
#define SCHEDULETABLE_RUNNING                 ((ScheduleTableStatusType)3U)
#define SCHEDULETABLE_RUNNING_AND_SYNCHRONOUS ((ScheduleTableStatusType)4U)

/* Alarm actions */
#define OS_ACTION_ACTIVATETASK  (0U)
#define OS_ACTION_SETEVENT      (1U)
#define OS_ACTION_CALLBACK      (2U)
#define OS_ACTION_INCREMENT     (3U)    /* IncrementCounter(target) (SWS_Os_00301) */

/* Alarm autostart kinds */
#define OS_AUTOSTART_NONE       (0U)
#define OS_AUTOSTART_RELATIVE   (1U)
#define OS_AUTOSTART_ABSOLUTE   (2U)

/* Task flags (generated configuration) */
#define OS_TASKFLAG_EXTENDED    (0x01U)   /* owns events, may call WaitEvent */
#define OS_TASKFLAG_NONPREEMPT  (0x02U)   /* schedule = NON                  */
#define OS_TASKFLAG_AUTOSTART   (0x04U)
#define OS_TASKFLAG_INTRES      (0x08U)   /* assigned to an internal resource */

/* Resource flags (generated configuration) */
#define OS_RESFLAG_ISR          (0x01U)   /* also used by a category 2 ISR   */

/* External declarations of OS objects (OSEK 13.2.2, 13.4.2, 13.5.2, 13.6.2).
 * The identifiers are generated constants, so a declaration needs no code;
 * it only has to be a valid, repeatable C declaration. */
extern const uint8 Os_DeclareDummy;
#define DeclareTask(TaskIdentifier)         extern const uint8 Os_DeclareDummy
#define DeclareResource(ResourceIdentifier) extern const uint8 Os_DeclareDummy
#define DeclareEvent(EventIdentifier)       extern const uint8 Os_DeclareDummy
#define DeclareAlarm(AlarmIdentifier)       extern const uint8 Os_DeclareDummy

#endif /* OS_TYPES_H */
