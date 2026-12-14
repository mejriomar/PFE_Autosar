/**
 * Os.h - public API of the AUTOSAR OS (SC1 subset, single core).
 *
 * Scalability class 1: preemptive fixed-priority scheduling (per-task schedule
 * FULL or NON), basic and extended tasks, events, resources with priority
 * ceiling, counters, alarms (task / event / callback), hooks, interrupt
 * control services. Out of scope (see docs/Os_SWS_Conformity.md): schedule
 * tables, OS-Applications, protection (SC2-SC4), multi-core, spinlocks, ISR
 * objects and resources taken by ISRs.
 */
#ifndef OS_H
#define OS_H

#include "Os_Types.h"
#include "Os_Cfg.h"

#define OS_MODULE_ID    (1U)
#define OS_INSTANCE_ID  (0U)

/* API service IDs (project numbering, used in DET reports) */
#define OSServiceId_ActivateTask        (0x01U)
#define OSServiceId_TerminateTask       (0x02U)
#define OSServiceId_GetTaskID           (0x03U)
#define OSServiceId_GetTaskState        (0x04U)
#define OSServiceId_SetRelAlarm         (0x05U)
#define OSServiceId_CancelAlarm         (0x06U)
#define OSServiceId_GetCounterValue     (0x07U)
#define OSServiceId_ChainTask           (0x08U)
#define OSServiceId_Schedule            (0x09U)
#define OSServiceId_GetResource         (0x0AU)
#define OSServiceId_ReleaseResource     (0x0BU)
#define OSServiceId_SetEvent            (0x0CU)
#define OSServiceId_ClearEvent          (0x0DU)
#define OSServiceId_GetEvent            (0x0EU)
#define OSServiceId_WaitEvent           (0x0FU)
#define OSServiceId_GetAlarmBase        (0x10U)
#define OSServiceId_GetAlarm            (0x11U)
#define OSServiceId_SetAbsAlarm         (0x12U)
#define OSServiceId_GetElapsedValue     (0x13U)
#define OSServiceId_IncrementCounter    (0x14U)
#define OSServiceId_StartOS             (0x15U)
#define OSServiceId_ShutdownOS          (0x16U)
#define OSServiceId_GetActiveApplicationMode (0x17U)
#define OSServiceId_EnableAllInterrupts (0x18U)
#define OSServiceId_ResumeAllInterrupts (0x19U)
#define OSServiceId_ResumeOSInterrupts  (0x1AU)
#define OSServiceId_TaskReturn          (0x1BU)
#define OSServiceId_Kernel              (0x1CU)
#define OSServiceId_Isr                 (0x1DU)
#define OSServiceId_StartScheduleTableRel (0x1EU)
#define OSServiceId_StartScheduleTableAbs (0x1FU)
#define OSServiceId_StopScheduleTable   (0x20U)
#define OSServiceId_NextScheduleTable   (0x21U)
#define OSServiceId_GetScheduleTableStatus (0x22U)

/* DET error IDs (project numbering) */
#define OS_E_ID          (0xA0U)   /* invalid object identifier   */
#define OS_E_LIMIT       (0xA1U)   /* activation limit reached    */
#define OS_E_STATE       (0xA2U)   /* object in the wrong state   */
#define OS_E_NOFUNC      (0xA3U)   /* alarm not running / resource not held */
#define OS_E_VALUE       (0xA4U)   /* invalid value               */
#define OS_E_POINTER     (0xA5U)   /* NULL pointer argument       */
#define OS_E_ACCESS      (0xA6U)
#define OS_E_CALLEVEL    (0xA7U)
#define OS_E_RESOURCE    (0xA8U)
#define OS_E_DISABLEDINT (0xA9U)
#define OS_E_MISSINGEND  (0xAAU)
#define OS_E_STACKFAULT  (0xABU)

/* Start and stop */
void          StartOS(AppModeType Mode);
void          ShutdownOS(StatusType Error);
AppModeType   GetActiveApplicationMode(void);

/* Hooks provided by the application when enabled in the configuration */
void StartupHook(void);
void ShutdownHook(StatusType Error);
void ErrorHook(StatusType Error);
void PreTaskHook(void);
void PostTaskHook(void);
#define OSErrorGetServiceId()  (Os_ErrorServiceId)
extern uint8 Os_ErrorServiceId;

/* Parameters of the service that raised the error (OSEK 11.2), valid inside
 * ErrorHook. Only filled when the error hook is enabled. */
extern unsigned long Os_ErrArg[3];
#define OSError_ActivateTask_TaskID()       ((TaskType)Os_ErrArg[0])
#define OSError_ChainTask_TaskID()          ((TaskType)Os_ErrArg[0])
#define OSError_GetTaskID_TaskID()          ((TaskRefType)Os_ErrArg[0])
#define OSError_GetTaskState_TaskID()       ((TaskType)Os_ErrArg[0])
#define OSError_GetTaskState_State()        ((TaskStateRefType)Os_ErrArg[1])
#define OSError_GetResource_ResID()         ((ResourceType)Os_ErrArg[0])
#define OSError_ReleaseResource_ResID()     ((ResourceType)Os_ErrArg[0])
#define OSError_SetEvent_TaskID()           ((TaskType)Os_ErrArg[0])
#define OSError_SetEvent_Mask()             ((EventMaskType)Os_ErrArg[1])
#define OSError_ClearEvent_Mask()           ((EventMaskType)Os_ErrArg[0])
#define OSError_GetEvent_TaskID()           ((TaskType)Os_ErrArg[0])
#define OSError_GetEvent_Event()            ((EventMaskRefType)Os_ErrArg[1])
#define OSError_WaitEvent_Mask()            ((EventMaskType)Os_ErrArg[0])
#define OSError_GetAlarmBase_AlarmID()      ((AlarmType)Os_ErrArg[0])
#define OSError_GetAlarmBase_Info()         ((AlarmBaseRefType)Os_ErrArg[1])
#define OSError_GetAlarm_AlarmID()          ((AlarmType)Os_ErrArg[0])
#define OSError_GetAlarm_Tick()             ((TickRefType)Os_ErrArg[1])
#define OSError_SetRelAlarm_AlarmID()       ((AlarmType)Os_ErrArg[0])
#define OSError_SetRelAlarm_increment()     ((TickType)Os_ErrArg[1])
#define OSError_SetRelAlarm_cycle()         ((TickType)Os_ErrArg[2])
#define OSError_SetAbsAlarm_AlarmID()       ((AlarmType)Os_ErrArg[0])
#define OSError_SetAbsAlarm_start()         ((TickType)Os_ErrArg[1])
#define OSError_SetAbsAlarm_cycle()         ((TickType)Os_ErrArg[2])
#define OSError_CancelAlarm_AlarmID()       ((AlarmType)Os_ErrArg[0])
#define OSError_StartScheduleTableRel_ScheduleTableID() ((ScheduleTableType)Os_ErrArg[0])
#define OSError_StartScheduleTableRel_Offset()          ((TickType)Os_ErrArg[1])
#define OSError_StartScheduleTableAbs_ScheduleTableID() ((ScheduleTableType)Os_ErrArg[0])
#define OSError_StartScheduleTableAbs_Start()           ((TickType)Os_ErrArg[1])
#define OSError_StopScheduleTable_ScheduleTableID()     ((ScheduleTableType)Os_ErrArg[0])
#define OSError_NextScheduleTable_ScheduleTableID_From() ((ScheduleTableType)Os_ErrArg[0])
#define OSError_NextScheduleTable_ScheduleTableID_To()   ((ScheduleTableType)Os_ErrArg[1])
#define OSError_GetScheduleTableStatus_ScheduleTableID() ((ScheduleTableType)Os_ErrArg[0])
#define OSError_GetScheduleTableStatus_ScheduleStatus()  ((ScheduleTableStatusRefType)Os_ErrArg[1])

/* Called by the generated wrapper of every category 2 ISR, after the user routine */
void Os_Isr2_Exit(void);

/* Tasks */
StatusType  ActivateTask(TaskType TaskID);
StatusType  TerminateTask(void);
StatusType  ChainTask(TaskType TaskID);
StatusType  Schedule(void);
StatusType  GetTaskID(TaskRefType TaskID);
StatusType  GetTaskState(TaskType TaskID, TaskStateRefType State);

/* Resources */
StatusType  GetResource(ResourceType ResID);
StatusType  ReleaseResource(ResourceType ResID);

/* Events (extended tasks) */
StatusType  SetEvent(TaskType TaskID, EventMaskType Mask);
StatusType  ClearEvent(EventMaskType Mask);
StatusType  GetEvent(TaskType TaskID, EventMaskRefType Event);
StatusType  WaitEvent(EventMaskType Mask);

/* Counters and alarms */
StatusType  GetCounterValue(CounterType CounterID, TickRefType Value);
StatusType  GetElapsedValue(CounterType CounterID, TickRefType Value, TickRefType ElapsedValue);
StatusType  IncrementCounter(CounterType CounterID);
StatusType  GetAlarmBase(AlarmType AlarmID, AlarmBaseRefType Info);
StatusType  GetAlarm(AlarmType AlarmID, TickRefType Tick);
StatusType  SetRelAlarm(AlarmType AlarmID, TickType Increment, TickType Cycle);
StatusType  SetAbsAlarm(AlarmType AlarmID, TickType Start, TickType Cycle);
StatusType  CancelAlarm(AlarmType AlarmID);

/* Schedule tables (AUTOSAR OS, statically configured, driven by a counter) */
StatusType  StartScheduleTableRel(ScheduleTableType ScheduleTableID, TickType Offset);
StatusType  StartScheduleTableAbs(ScheduleTableType ScheduleTableID, TickType Start);
StatusType  StopScheduleTable(ScheduleTableType ScheduleTableID);
StatusType  NextScheduleTable(ScheduleTableType ScheduleTableID_From, ScheduleTableType ScheduleTableID_To);
StatusType  GetScheduleTableStatus(ScheduleTableType ScheduleTableID, ScheduleTableStatusRefType ScheduleStatus);

/* Interrupt control */
void  DisableAllInterrupts(void);
void  EnableAllInterrupts(void);
void  SuspendAllInterrupts(void);
void  ResumeAllInterrupts(void);
void  SuspendOSInterrupts(void);
void  ResumeOSInterrupts(void);

#endif /* OS_H */
