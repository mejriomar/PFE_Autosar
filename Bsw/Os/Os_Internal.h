/**
 * Os_Internal.h - kernel internals shared by Os.c, Os_Alarm.c, the port layer
 * and the host tests. Not for application use.
 */
#ifndef OS_INTERNAL_H
#define OS_INTERNAL_H

#include "Os.h"

#define OS_STACK_CANARY  (0xDEADBEEFUL)

/* ---- Generated static configuration (Os_Lcfg.c) ------------------------ */
typedef struct
{
    Os_TaskEntryType  entry;
    uint8             priority;        /* configured priority, higher = more urgent */
    uint8             maxActivations;
    uint8             flags;           /* OS_TASKFLAG_x                              */
    uint8             intCeiling;      /* configured priority of its internal resource */
    uint32            appModeMask;     /* modes in which the task autostarts         */
    Os_StackWordType *stack;
    uint32            stackWords;
} Os_TaskConfigType;

typedef struct
{
    uint8 ceiling;                     /* highest configured priority of its users   */
    uint8 flags;                       /* OS_RESFLAG_x                               */
} Os_ResourceConfigType;

typedef struct
{
    sint16 irq;                         /* IRQn of the device                         */
    uint8 category;                    /* 1 or 2                                     */
    uint8 priority;                    /* NVIC priority (0 for category 1)           */
} Os_IsrConfigType;

typedef struct
{
    TickType maxAllowed;
    TickType ticksPerBase;
    TickType minCycle;
    boolean  hardware;                 /* driven by the tick ISR                     */
} Os_CounterConfigType;

typedef struct
{
    CounterType          counter;
    uint8                action;       /* OS_ACTION_x                                */
    TaskType             task;         /* ActivateTask / SetEvent target             */
    EventMaskType        event;        /* SetEvent mask                              */
    CounterType          target;       /* IncrementCounter: software counter to increment */
    Os_AlarmCallbackType callback;
    TickType             offset;       /* autostart first expiry                     */
    TickType             cycle;        /* 0 = one shot                               */
    uint8                autostart;    /* OS_AUTOSTART_x                             */
    uint32               appModeMask;
} Os_AlarmConfigType;

extern const Os_TaskConfigType     Os_TaskConfig[OS_TASK_COUNT];
extern const Os_ResourceConfigType Os_ResourceConfig[OS_RESOURCE_COUNT];
extern const Os_CounterConfigType  Os_CounterConfig[OS_COUNTER_COUNT];
extern const Os_AlarmConfigType    Os_AlarmConfig[OS_ALARM_SLOTS];

/* Schedule tables: table -> expiry points -> actions */
typedef struct
{
    TaskType      task;
    EventMaskType event;               /* 0 = ActivateTask, else SetEvent mask       */
} Os_EpActionConfigType;

typedef struct
{
    TickType offset;                   /* from the start of the table                */
    uint16   actFirst;                 /* index in Os_EpActionConfig                 */
    uint8    actCount;
} Os_ExpiryPointConfigType;

typedef struct
{
    CounterType counter;
    TickType    duration;              /* start to end of the final delay            */
    boolean     repeating;
    uint16      epFirst;               /* index in Os_ExpiryPointConfig              */
    uint8       epCount;
    uint8       autostart;             /* OS_AUTOSTART_x                             */
    TickType    autostartStart;
    uint32      appModeMask;
} Os_SchedTblConfigType;

extern const Os_SchedTblConfigType     Os_SchedTblConfig[OS_SCHEDTBL_SLOTS];
extern const Os_ExpiryPointConfigType  Os_ExpiryPointConfig[OS_EP_SLOTS];
extern const Os_EpActionConfigType     Os_EpActionConfig[OS_EPACT_SLOTS];
#if (OS_ISR_COUNT > 0U)
extern const Os_IsrConfigType      Os_IsrConfig[OS_ISR_COUNT];
#endif

/* ---- Kernel (Os.c) ------------------------------------------------------ */
typedef void *Os_ContextType;      /* PSP on target, ucontext_t * on the host */

void           Os_InitObjects(void);
Os_ContextType Os_Kernel_Switch(Os_ContextType oldContext);   /* PendSV body  */
TaskType       Os_Kernel_Running(void);                       /* OS_TASK_COUNT = idle */
StatusType     Os_Error(uint8 api, StatusType status, uint8 detId);
StatusType     Os_Fail(uint8 api, StatusType status);        /* Os_Error with the DET id of the status */
StatusType     Os_ActivateTaskInternal(TaskType task, uint8 api);
StatusType     Os_SetEventInternal(TaskType task, EventMaskType mask, uint8 api);
void           Os_RequestReschedule(void);    /* pend a switch if one is needed */
boolean        Os_AppIrqDisabled(void);
void           Os_SetErrArgs(unsigned long a0, unsigned long a1, unsigned long a2);
#if (OS_HOOK_ERROR == STD_ON)
#define OS_ARGS(a, b, c) \
    Os_SetErrArgs((unsigned long)(a), (unsigned long)(b), (unsigned long)(c))
#else
#define OS_ARGS(a, b, c) ((void)0)
#endif

/* ---- Counters and alarms (Os_Alarm.c) ----------------------------------- */
void    Os_Alarm_Init(void);                   /* counters to 0, alarms stopped   */
void    Os_Alarm_Autostart(AppModeType mode);  /* after StartupHook (OSEK 11.3)   */
void    Os_IncrementCounter(CounterType counter);   /* called from the tick ISR */
TickType Os_Counter_Value(CounterType counter);

/* ---- Schedule tables (Os_SchedTbl.c) ------------------------------------- */
void    Os_SchedTbl_Init(void);
void    Os_SchedTbl_Autostart(AppModeType mode);
void    Os_SchedTbl_Tick(CounterType counter, TickType value);  /* after a counter increment */

/* ---- Port layer (Os_Port_Stm32.c on target, Test/host on the host) ------- */
void           Os_Port_InitSysTick(void);
void           Os_Port_ConfigIsr(sint16 irq, uint8 priority);  /* set priority, enable */
void           Os_Port_IrqEnable(sint16 irq);
void           Os_Port_IrqDisable(sint16 irq);
void           Os_Port_IrqClearPending(sint16 irq);
void           Os_Port_Idle(void);                  /* sleep until an interrupt  */
void           Os_Port_RequestSwitch(void);         /* pend the context switch   */
boolean        Os_Port_InIsr(void);
Os_ContextType Os_Port_InitContext(TaskType task, Os_StackWordType *stack, uint32 words,
                                   Os_TaskEntryType entry);
void           Os_Port_EnterIdle(void);             /* target: never returns     */
void           Os_Port_Shutdown(StatusType error);  /* target: never returns     */
uint32         Os_Port_DisableAll(void);            /* returns previous state    */
void           Os_Port_RestoreAll(uint32 state);
uint32         Os_Port_RaiseOsMask(void);           /* mask OS interrupts only   */
void           Os_Port_RestoreOsMask(uint32 state);
void           Os_TaskReturn(void);                 /* reached if a task returns */

#endif /* OS_INTERNAL_H */
