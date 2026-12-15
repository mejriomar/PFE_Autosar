/**
 * Os.c - preemptive fixed-priority kernel (OSEK OS 2.2.3, class ECC2 behaviour).
 *
 * Model
 *  - Every task has its own stack. A context switch is requested with
 *    Os_Port_RequestSwitch() (PendSV on Cortex-M) and performed by
 *    Os_Kernel_Switch(), which runs with interrupts masked.
 *  - The idle context (index OS_TASK_COUNT) is the context that called
 *    StartOS; it runs only when no task is READY.
 *  - Internal priority = configured priority + 1, idle = 0.
 *  - Among READY tasks the highest effective priority wins; equal priorities
 *    run in FIFO order of activation (Tcb.seq). A preempted task keeps its
 *    sequence number, so it resumes before later arrivals of the same priority.
 *  - Resources use the immediate priority ceiling protocol. A resource shared
 *    with a category 2 ISR also masks the category 2 interrupts while held.
 *  - Internal resources (OSEK 8.7): a task assigned to one runs at the ceiling
 *    of its group from the moment it is dispatched; Schedule, WaitEvent and
 *    termination release it.
 *  - Task activation count includes the running instance (OSEK semantics):
 *    a task with maxActivations = 1 cannot activate itself while it runs.
 *
 * A task is (re)initialised lazily at dispatch time, never while its own
 * stack is in use, so a terminating task can be restarted safely.
 */
#include "Os.h"
#include "Os_Internal.h"
#include "Det.h"
#include "SchM.h"

#define OS_IDLE            ((TaskType)OS_TASK_COUNT)
#define OS_NO_RES          ((uint8)0xFFU)
#define OS_ISR_OWNER       ((uint8)0xFEU)
#define OS_PRIO(cfg)       ((uint16)((uint16)(cfg) + 1U))

#if (OS_DEV_ERROR_DETECT == STD_ON)
#define OS_DET(api, err) \
    ((void)Det_ReportError(OS_MODULE_ID, OS_INSTANCE_ID, (api), (err)))
#else
#define OS_DET(api, err) ((void)0)
#endif

typedef struct
{
    TaskStateType  state;
    uint8          actCount;       /* activations pending, running one included */
    uint8          resTop;         /* last held resource + 1, 0 = none          */
    boolean        needsInit;      /* build a fresh context at next dispatch    */
    uint16         effPrio;        /* internal priority incl. held ceilings     */
    uint32         seq;            /* FIFO order among equal priorities         */
    Os_ContextType ctx;
    EventMaskType  events;
    EventMaskType  waiting;
} Os_TcbType;

typedef struct
{
    uint8  owner;                  /* task / OS_ISR_OWNER holding it, or OS_NO_RES */
    uint16 prevPrio;               /* effective priority before the Get         */
    uint8  next;                   /* previous resource of the owner + 1        */
    uint32 savedMask;              /* interrupt mask to restore (ISR-shared)    */
} Os_ResStateType;

static Os_TcbType      Os_Tcb[OS_TASK_COUNT + 1U];
static Os_ResStateType Os_Res[OS_RESOURCE_COUNT];
static TaskType        Os_Running = OS_IDLE;
static boolean         Os_Leave;       /* running task left the RUNNING state  */
static boolean         Os_Dead;        /* ... by termination: drop its context */
static boolean         Os_SchedPoint;  /* non-preemptive task allows a switch  */
static boolean         Os_Started;
static boolean         Os_InErrorHook;
static AppModeType     Os_Mode;
static uint32          Os_Seq;

static boolean Os_DisableAllFlag;
static uint8   Os_SuspendAllCnt;
static uint8   Os_SuspendOsCnt;
static uint32  Os_DisableAllSaved;
static uint32  Os_SuspendAllSaved;
static uint32  Os_SuspendOsSaved;

uint8 Os_ErrorServiceId;
unsigned long Os_ErrArg[3];
static ISRType Os_CurIsr = INVALID_ISR;   /* category 2 ISR being executed */
#if (OS_ISR_COUNT > 0U)
static boolean Os_IsrSourceEnabled[OS_ISR_COUNT];   /* Enable/DisableInterruptSource state */
#endif
static uint8  Os_IsrResTop;            /* last resource held by a category 2 ISR + 1 */

/* Remembers the parameters of the running service for the OSError_* macros.
 * A call made from inside ErrorHook must not overwrite the failing call. */
void Os_SetErrArgs(unsigned long a0, unsigned long a1, unsigned long a2)
{
    if (Os_InErrorHook == FALSE)
    {
        Os_ErrArg[0] = a0;
        Os_ErrArg[1] = a1;
        Os_ErrArg[2] = a2;
    }
}

/* ------------------------------------------------------------------ helpers */
StatusType Os_Error(uint8 api, StatusType status, uint8 detId)
{
    Os_ErrorServiceId = api;
    OS_DET(api, detId);
#if (OS_HOOK_ERROR == STD_ON)
    if (Os_InErrorHook == FALSE)
    {
        Os_InErrorHook = TRUE;
        ErrorHook(status);
        Os_InErrorHook = FALSE;
    }
#endif
    return status;
}

/* Services that return void must not raise the ErrorHook (SWS_Os_00367): development error to Det only. */
static void Os_DetOnly(uint8 api, uint8 detId)
{
    OS_DET(api, detId);
}

static uint8 Os_DetFor(StatusType status)
{
    switch (status)
    {
        case E_OS_ID:          return OS_E_ID;
        case E_OS_LIMIT:       return OS_E_LIMIT;
        case E_OS_STATE:       return OS_E_STATE;
        case E_OS_NOFUNC:      return OS_E_NOFUNC;
        case E_OS_ACCESS:      return OS_E_ACCESS;
        case E_OS_CALLEVEL:    return OS_E_CALLEVEL;
        case E_OS_RESOURCE:    return OS_E_RESOURCE;
        case E_OS_DISABLEDINT: return OS_E_DISABLEDINT;
        case E_OS_MISSINGEND:  return OS_E_MISSINGEND;
        case E_OS_STACKFAULT:  return OS_E_STACKFAULT;
        case E_OS_ILLEGAL_ADDRESS: return OS_E_POINTER;
        default:               return OS_E_VALUE;
    }
}

StatusType Os_Fail(uint8 api, StatusType status)
{
    return Os_Error(api, status, Os_DetFor(status));
}

/* Internal priority of the internal resource of a task (0 = none). */
static uint16 Os_IntResPrio(TaskType t)
{
    return ((Os_TaskConfig[t].flags & OS_TASKFLAG_INTRES) != 0U)
               ? OS_PRIO(Os_TaskConfig[t].intCeiling) : 0U;
}

static boolean Os_IsTask(TaskType t)
{
    return (t < OS_TASK_COUNT) ? TRUE : FALSE;
}

TaskType Os_Kernel_Running(void)
{
    return Os_Running;
}

boolean Os_AppIrqDisabled(void)
{
    return ((Os_DisableAllFlag == TRUE) || (Os_SuspendAllCnt > 0U) || (Os_SuspendOsCnt > 0U))
           ? TRUE : FALSE;
}

/* Highest priority READY task, FIFO among equals. Call with interrupts masked. */
static TaskType Os_BestReady(void)
{
    TaskType best = INVALID_TASK;
    uint8 i;

    for (i = 0U; i < OS_TASK_COUNT; i++)
    {
        if (Os_Tcb[i].state == OS_TASKSTATE_READY)
        {
            if ((best == INVALID_TASK) ||
                (Os_Tcb[i].effPrio > Os_Tcb[best].effPrio) ||
                ((Os_Tcb[i].effPrio == Os_Tcb[best].effPrio) && (Os_Tcb[i].seq < Os_Tcb[best].seq)))
            {
                best = i;
            }
        }
    }
    return best;
}

/* TRUE when the running context must be replaced. Call with interrupts masked. */
static boolean Os_NeedSwitch(void)
{
    TaskType best = Os_BestReady();

    if (Os_Leave == TRUE)
    {
        return TRUE;
    }
    if (best == INVALID_TASK)
    {
        return FALSE;
    }
    if (Os_Running == OS_IDLE)
    {
        return TRUE;
    }
    if (((Os_TaskConfig[Os_Running].flags & OS_TASKFLAG_NONPREEMPT) != 0U) &&
        (Os_SchedPoint == FALSE))
    {
        return FALSE;
    }
    return (Os_Tcb[best].effPrio > Os_Tcb[Os_Running].effPrio) ? TRUE : FALSE;
}

void Os_RequestReschedule(void)
{
    boolean need;

    if (Os_Started == FALSE)
    {
        return;
    }
    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    need = Os_NeedSwitch();
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
    if (need == TRUE)
    {
        Os_Port_RequestSwitch();
    }
}

static void Os_MakeReady(TaskType t)
{
    Os_Tcb[t].state = OS_TASKSTATE_READY;
    Os_Seq++;
    Os_Tcb[t].seq = Os_Seq;
}

/* Terminates the running task. Call with interrupts masked. */
static void Os_TerminateRunning(void)
{
    TaskType t = Os_Running;

    Os_Tcb[t].events  = 0U;
    Os_Tcb[t].waiting = 0U;
    Os_Tcb[t].effPrio = OS_PRIO(Os_TaskConfig[t].priority);
    if (Os_Tcb[t].actCount > 0U)
    {
        Os_Tcb[t].actCount--;
    }
    if (Os_Tcb[t].actCount > 0U)
    {
        Os_MakeReady(t);
        Os_Tcb[t].needsInit = TRUE;
    }
    else
    {
        Os_Tcb[t].state = OS_TASKSTATE_SUSPENDED;
    }
    Os_Leave = TRUE;
    Os_Dead  = TRUE;
}

/* Common checks for services that only a task may call. */
static StatusType Os_TaskLevelCheck(uint8 api, boolean checkResources)
{
    if ((Os_Port_InIsr() == TRUE) || (Os_Running == OS_IDLE))
    {
        return Os_Fail(api, E_OS_CALLEVEL);
    }
    if (Os_AppIrqDisabled() == TRUE)
    {
        return Os_Fail(api, E_OS_DISABLEDINT);
    }
    if ((checkResources == TRUE) && (Os_Tcb[Os_Running].resTop != 0U))
    {
        return Os_Fail(api, E_OS_RESOURCE);
    }
    return E_OK;
}

/* ------------------------------------------------------------ switch (PendSV) */
Os_ContextType Os_Kernel_Switch(Os_ContextType oldContext)
{
    TaskType cur;
    TaskType next;
    boolean  stackFault = FALSE;

    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    cur = Os_Running;

    if (Os_Dead == FALSE)
    {
        Os_Tcb[cur].ctx = oldContext;
    }
#if (OS_STACK_CHECK == STD_ON)
    /* also checked when the task terminates: its stack was in use until now */
    if ((cur != OS_IDLE) && (Os_TaskConfig[cur].stack[0] != OS_STACK_CANARY))
    {
        stackFault = TRUE;
    }
#endif

    if (Os_NeedSwitch() == FALSE)
    {
        next = cur;
    }
    else
    {
        next = Os_BestReady();
        if (next == INVALID_TASK)
        {
            next = OS_IDLE;
        }
        if ((Os_Leave == FALSE) && (cur != OS_IDLE) && (Os_Tcb[cur].state == OS_TASKSTATE_RUNNING))
        {
            Os_Tcb[cur].state = OS_TASKSTATE_READY;      /* preempted, keeps its seq */
        }
#if (OS_HOOK_POSTTASK == STD_ON)
        if (cur != OS_IDLE)
        {
            PostTaskHook();
        }
#endif
        Os_Running = next;
        if (next != OS_IDLE)
        {
            Os_Tcb[next].state = OS_TASKSTATE_RUNNING;
            if (Os_Tcb[next].needsInit == TRUE)
            {
                Os_TaskConfig[next].stack[0] = OS_STACK_CANARY;
                Os_Tcb[next].ctx = Os_Port_InitContext(next, Os_TaskConfig[next].stack,
                                                       Os_TaskConfig[next].stackWords,
                                                       Os_TaskConfig[next].entry);
                Os_Tcb[next].needsInit = FALSE;
            }
#if (OS_HOOK_PRETASK == STD_ON)
            PreTaskHook();
#endif
        }
    }
    if ((Os_Running != OS_IDLE) && (Os_IntResPrio(Os_Running) > Os_Tcb[Os_Running].effPrio))
    {
        Os_Tcb[Os_Running].effPrio = Os_IntResPrio(Os_Running);   /* occupy the internal resource */
    }
    Os_Leave      = FALSE;
    Os_Dead       = FALSE;
    Os_SchedPoint = FALSE;
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();

    if (stackFault == TRUE)
    {
        (void)Os_Error(OSServiceId_Kernel, E_OS_STACKFAULT, OS_E_STACKFAULT);
        ShutdownOS(E_OS_STACKFAULT);
    }
    return Os_Tcb[next].ctx;
}

/* -------------------------------------------------------------- start / stop */
void Os_InitObjects(void)
{
    uint8 i;

    for (i = 0U; i <= OS_TASK_COUNT; i++)
    {
        Os_Tcb[i].state     = OS_TASKSTATE_SUSPENDED;
        Os_Tcb[i].actCount  = 0U;
        Os_Tcb[i].resTop    = 0U;
        Os_Tcb[i].needsInit = FALSE;
        Os_Tcb[i].effPrio   = (i < OS_TASK_COUNT) ? OS_PRIO(Os_TaskConfig[i].priority) : 0U;
        Os_Tcb[i].seq       = 0U;
        Os_Tcb[i].ctx       = NULL_PTR;
        Os_Tcb[i].events    = 0U;
        Os_Tcb[i].waiting   = 0U;
    }
    for (i = 0U; i < OS_RESOURCE_COUNT; i++)
    {
        Os_Res[i].owner    = OS_NO_RES;
        Os_Res[i].prevPrio = 0U;
        Os_Res[i].next     = 0U;
        Os_Res[i].savedMask = 0U;
    }
    Os_IsrResTop       = 0U;
    Os_CurIsr          = INVALID_ISR;
    Os_Running         = OS_IDLE;
    Os_Leave           = FALSE;
    Os_Dead            = FALSE;
    Os_SchedPoint      = FALSE;
    Os_Started         = FALSE;
    Os_InErrorHook     = FALSE;
    Os_Seq             = 0U;
    Os_DisableAllFlag  = FALSE;
    Os_SuspendAllCnt   = 0U;
    Os_SuspendOsCnt    = 0U;
}

void StartOS(AppModeType Mode)
{
    uint8 i;

    if (Mode >= OS_APPMODE_COUNT)
    {
        Os_DetOnly(OSServiceId_StartOS, OS_E_VALUE);      /* StartOS returns void: no ErrorHook */
        ShutdownOS(E_OS_VALUE);
        return;
    }

    Os_InitObjects();
    Os_Mode = Mode;
    Os_Alarm_Init();
    Os_SchedTbl_Init();

#if (OS_HOOK_STARTUP == STD_ON)
    StartupHook();
#endif

    /* OSEK 11.3 step 5: after StartupHook, autostart tasks first, then alarms */
    for (i = 0U; i < OS_TASK_COUNT; i++)
    {
        if (((Os_TaskConfig[i].flags & OS_TASKFLAG_AUTOSTART) != 0U) &&
            ((Os_TaskConfig[i].appModeMask & (1UL << Mode)) != 0U))
        {
            (void)Os_ActivateTaskInternal(i, OSServiceId_StartOS);
        }
    }
    Os_Alarm_Autostart(Mode);
    Os_SchedTbl_Autostart(Mode);
#if (OS_ISR_COUNT > 0U)
    for (i = 0U; i < OS_ISR_COUNT; i++)
    {
        Os_Port_ConfigIsr(Os_IsrConfig[i].irq, Os_IsrConfig[i].priority);
        Os_IsrSourceEnabled[i] = TRUE;
    }
#endif

    Os_Started = TRUE;
    Os_Port_EnterIdle();     /* target: never returns; host: returns to the test */
}

void ShutdownOS(StatusType Error)
{
#if (OS_HOOK_SHUTDOWN == STD_ON)
    ShutdownHook(Error);
#endif
    Os_Port_Shutdown(Error);
}

AppModeType GetActiveApplicationMode(void)
{
    return Os_Mode;
}

/* -------------------------------------------------------------------- tasks */
StatusType Os_ActivateTaskInternal(TaskType task, uint8 api)
{
    StatusType status = E_OK;

    (void)api;
    OS_ARGS(task, 0, 0);
    if (Os_IsTask(task) == FALSE)
    {
        return E_OS_ID;
    }
    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    if (Os_Tcb[task].actCount >= Os_TaskConfig[task].maxActivations)
    {
        status = E_OS_LIMIT;
    }
    else
    {
        Os_Tcb[task].actCount++;
        if (Os_Tcb[task].state == OS_TASKSTATE_SUSPENDED)
        {
            Os_MakeReady(task);
            Os_Tcb[task].needsInit = TRUE;
        }
    }
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
    return status;
}

StatusType ActivateTask(TaskType TaskID)
{
    StatusType status;

    OS_ARGS(TaskID, 0, 0);
    status = Os_ActivateTaskInternal(TaskID, OSServiceId_ActivateTask);

    if (status != E_OK)
    {
        return Os_Fail(OSServiceId_ActivateTask, status);
    }
    Os_RequestReschedule();
    return E_OK;
}

StatusType TerminateTask(void)
{
    StatusType status = Os_TaskLevelCheck(OSServiceId_TerminateTask, TRUE);   /* no parameter */

    if (status != E_OK)
    {
        return status;
    }
    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    Os_TerminateRunning();
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
    Os_Port_RequestSwitch();
    return E_OK;                         /* not reached once the switch happens */
}

StatusType ChainTask(TaskType TaskID)
{
    StatusType status;

    OS_ARGS(TaskID, 0, 0);
    if (Os_IsTask(TaskID) == FALSE)
    {
        return Os_Fail(OSServiceId_ChainTask, E_OS_ID);
    }
    status = Os_TaskLevelCheck(OSServiceId_ChainTask, TRUE);
    if (status != E_OK)
    {
        return status;
    }

    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    if ((TaskID != Os_Running) &&
        (Os_Tcb[TaskID].actCount >= Os_TaskConfig[TaskID].maxActivations))
    {
        status = E_OS_LIMIT;             /* the calling task is not terminated */
    }
    else
    {
        Os_TerminateRunning();
        (void)Os_ActivateTaskInternal(TaskID, OSServiceId_ChainTask);
    }
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();

    if (status != E_OK)
    {
        return Os_Fail(OSServiceId_ChainTask, status);
    }
    Os_Port_RequestSwitch();
    return E_OK;
}

StatusType Schedule(void)
{
    boolean need;
    StatusType status = Os_TaskLevelCheck(OSServiceId_Schedule, TRUE);

    if (status != E_OK)
    {
        return status;
    }
    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    /* the internal resource is released for the scheduling point and occupied
     * again when the task runs (Os_Kernel_Switch) */
    Os_Tcb[Os_Running].effPrio = OS_PRIO(Os_TaskConfig[Os_Running].priority);
    Os_SchedPoint = TRUE;
    need = Os_NeedSwitch();
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
    if (need == TRUE)
    {
        Os_Port_RequestSwitch();         /* clears Os_SchedPoint in the switch */
    }
    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    Os_SchedPoint = FALSE;
    if (Os_IntResPrio(Os_Running) > Os_Tcb[Os_Running].effPrio)
    {
        Os_Tcb[Os_Running].effPrio = Os_IntResPrio(Os_Running);
    }
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
    return E_OK;
}

/* Called when a task function returns without TerminateTask/ChainTask. */
void Os_TaskReturn(void)
{
    uint8 r;

    (void)Os_Error(OSServiceId_TaskReturn, E_OS_MISSINGEND, OS_E_MISSINGEND);

    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    if (Os_Running != OS_IDLE)
    {
        /* release resources still held, newest first */
        while (Os_Tcb[Os_Running].resTop != 0U)
        {
            r = (uint8)(Os_Tcb[Os_Running].resTop - 1U);
            Os_Tcb[Os_Running].effPrio = Os_Res[r].prevPrio;
            Os_Tcb[Os_Running].resTop  = Os_Res[r].next;
            Os_Res[r].owner            = OS_NO_RES;
            if ((Os_ResourceConfig[r].flags & OS_RESFLAG_ISR) != 0U)
            {
                Os_Port_RestoreOsMask(Os_Res[r].savedMask);
            }
        }
        Os_TerminateRunning();
    }
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();

    if (Os_DisableAllFlag == TRUE)
    {
        Os_DisableAllFlag = FALSE;
        Os_Port_RestoreAll(Os_DisableAllSaved);
    }
    while (Os_SuspendAllCnt > 0U)
    {
        ResumeAllInterrupts();
    }
    while (Os_SuspendOsCnt > 0U)
    {
        ResumeOSInterrupts();
    }
    Os_Port_RequestSwitch();
    for (;;)
    {
        /* the terminated context is never resumed */
    }
}

StatusType GetTaskID(TaskRefType TaskID)
{
    OS_ARGS(TaskID, 0, 0);
    if (TaskID == NULL_PTR)
    {
        return Os_Error(OSServiceId_GetTaskID, E_OS_ILLEGAL_ADDRESS, OS_E_POINTER);
    }
    *TaskID = (Os_Running == OS_IDLE) ? INVALID_TASK : Os_Running;
    return E_OK;
}

StatusType GetTaskState(TaskType TaskID, TaskStateRefType State)
{
    OS_ARGS(TaskID, State, 0);
    if (Os_IsTask(TaskID) == FALSE)
    {
        return Os_Fail(OSServiceId_GetTaskState, E_OS_ID);
    }
    if (State == NULL_PTR)
    {
        return Os_Error(OSServiceId_GetTaskState, E_OS_ILLEGAL_ADDRESS, OS_E_POINTER);
    }
    *State = Os_Tcb[TaskID].state;
    return E_OK;
}

/* ---------------------------------------------------------------- resources */
StatusType GetResource(ResourceType ResID)
{
    uint16 ceiling;
    TaskType t;
    uint32 mask = 0U;

    OS_ARGS(ResID, 0, 0);
    if (ResID >= OS_RESOURCE_COUNT)
    {
        return Os_Fail(OSServiceId_GetResource, E_OS_ID);
    }
    if (Os_Port_InIsr() == TRUE)
    {
        /* category 2 ISR: only a resource configured for ISRs, never nested on itself */
        SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
        if (((Os_ResourceConfig[ResID].flags & OS_RESFLAG_ISR) == 0U) ||
            (Os_Res[ResID].owner != OS_NO_RES))
        {
            SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
            return Os_Fail(OSServiceId_GetResource, E_OS_ACCESS);
        }
        Os_Res[ResID].savedMask = Os_Port_RaiseOsMask();
        Os_Res[ResID].owner     = OS_ISR_OWNER;
        Os_Res[ResID].next      = Os_IsrResTop;
        Os_IsrResTop            = (uint8)(ResID + 1U);
        SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
        return E_OK;
    }
    if (Os_Running == OS_IDLE)
    {
        return Os_Fail(OSServiceId_GetResource, E_OS_CALLEVEL);
    }
    t = Os_Running;
    ceiling = OS_PRIO(Os_ResourceConfig[ResID].ceiling);

    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    if ((Os_Res[ResID].owner != OS_NO_RES) ||
        (OS_PRIO(Os_TaskConfig[t].priority) > ceiling))
    {
        SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
        return Os_Fail(OSServiceId_GetResource, E_OS_ACCESS);
    }
    if ((Os_ResourceConfig[ResID].flags & OS_RESFLAG_ISR) != 0U)
    {
        mask = Os_Port_RaiseOsMask();    /* shared with a category 2 ISR */
    }
    Os_Res[ResID].owner     = t;
    Os_Res[ResID].savedMask = mask;
    Os_Res[ResID].prevPrio  = Os_Tcb[t].effPrio;
    Os_Res[ResID].next      = Os_Tcb[t].resTop;
    Os_Tcb[t].resTop        = (uint8)(ResID + 1U);
    if (ceiling > Os_Tcb[t].effPrio)
    {
        Os_Tcb[t].effPrio = ceiling;
    }
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
    return E_OK;
}

StatusType ReleaseResource(ResourceType ResID)
{
    TaskType t;

    OS_ARGS(ResID, 0, 0);
    if (ResID >= OS_RESOURCE_COUNT)
    {
        return Os_Fail(OSServiceId_ReleaseResource, E_OS_ID);
    }
    if (Os_Port_InIsr() == TRUE)
    {
        SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
        if ((Os_Res[ResID].owner != OS_ISR_OWNER) || (Os_IsrResTop != (uint8)(ResID + 1U)))
        {
            SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
            return Os_Fail(OSServiceId_ReleaseResource, E_OS_NOFUNC);
        }
        Os_IsrResTop        = Os_Res[ResID].next;
        Os_Res[ResID].owner = OS_NO_RES;
        SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
        Os_Port_RestoreOsMask(Os_Res[ResID].savedMask);
        return E_OK;
    }
    if (Os_Running == OS_IDLE)
    {
        return Os_Fail(OSServiceId_ReleaseResource, E_OS_CALLEVEL);
    }
    t = Os_Running;

    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    if ((Os_Res[ResID].owner != t) || (Os_Tcb[t].resTop != (uint8)(ResID + 1U)))
    {
        SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
        return Os_Fail(OSServiceId_ReleaseResource, E_OS_NOFUNC);
    }
    Os_Tcb[t].effPrio = Os_Res[ResID].prevPrio;
    Os_Tcb[t].resTop  = Os_Res[ResID].next;
    Os_Res[ResID].owner = OS_NO_RES;
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();

    if ((Os_ResourceConfig[ResID].flags & OS_RESFLAG_ISR) != 0U)
    {
        Os_Port_RestoreOsMask(Os_Res[ResID].savedMask);
    }
    Os_RequestReschedule();              /* lowering the priority may allow a switch */
    return E_OK;
}

/* Start of a category 2 ISR (called by the generated wrapper). Returns the ISR that was
 * running (INVALID_ISR for none) because category 2 ISRs can nest. */
ISRType Os_Isr2_Enter(ISRType id)
{
    ISRType previous = Os_CurIsr;

    Os_CurIsr = id;
    return previous;
}

/* End of a category 2 ISR (called by the generated wrapper): OSEK 13.3 / 14.2.3.
 * An ISR must not end with a resource held or with interrupts still disabled. */
void Os_Isr2_Exit(ISRType previous)
{
    boolean leaked = FALSE;
    boolean masked = FALSE;
    uint8   r;

    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    while (Os_IsrResTop != 0U)
    {
        r = (uint8)(Os_IsrResTop - 1U);
        Os_IsrResTop       = Os_Res[r].next;
        Os_Res[r].owner    = OS_NO_RES;
        Os_Port_RestoreOsMask(Os_Res[r].savedMask);
        leaked = TRUE;
    }
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
    if (leaked == TRUE)
    {
        (void)Os_Fail(OSServiceId_Isr, E_OS_RESOURCE);
    }
    if (Os_DisableAllFlag == TRUE)
    {
        Os_DisableAllFlag = FALSE;
        Os_Port_RestoreAll(Os_DisableAllSaved);
        masked = TRUE;
    }
    while (Os_SuspendAllCnt > 0U)
    {
        ResumeAllInterrupts();
        masked = TRUE;
    }
    while (Os_SuspendOsCnt > 0U)
    {
        ResumeOSInterrupts();
        masked = TRUE;
    }
    if (masked == TRUE)
    {
        (void)Os_Fail(OSServiceId_Isr, E_OS_DISABLEDINT);
    }
    Os_CurIsr = previous;
}

/* ------------------------------------------------------------------- events */
StatusType Os_SetEventInternal(TaskType task, EventMaskType mask, uint8 api)
{
    StatusType status = E_OK;

    (void)api;
    OS_ARGS(task, mask, 0);
    if (Os_IsTask(task) == FALSE)
    {
        return E_OS_ID;
    }
    if ((Os_TaskConfig[task].flags & OS_TASKFLAG_EXTENDED) == 0U)
    {
        return E_OS_ACCESS;
    }
    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    if (Os_Tcb[task].state == OS_TASKSTATE_SUSPENDED)
    {
        status = E_OS_STATE;
    }
    else
    {
        Os_Tcb[task].events |= mask;
        if ((Os_Tcb[task].state == OS_TASKSTATE_WAITING) &&
            ((Os_Tcb[task].waiting & Os_Tcb[task].events) != 0U))
        {
            Os_Tcb[task].waiting = 0U;
            Os_MakeReady(task);
        }
    }
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
    return status;
}

StatusType SetEvent(TaskType TaskID, EventMaskType Mask)
{
    StatusType status;

    OS_ARGS(TaskID, Mask, 0);
    status = Os_SetEventInternal(TaskID, Mask, OSServiceId_SetEvent);

    if (status != E_OK)
    {
        return Os_Fail(OSServiceId_SetEvent, status);
    }
    Os_RequestReschedule();
    return E_OK;
}

StatusType ClearEvent(EventMaskType Mask)
{
    OS_ARGS(Mask, 0, 0);
    if ((Os_Port_InIsr() == TRUE) || (Os_Running == OS_IDLE))
    {
        return Os_Fail(OSServiceId_ClearEvent, E_OS_CALLEVEL);
    }
    if ((Os_TaskConfig[Os_Running].flags & OS_TASKFLAG_EXTENDED) == 0U)
    {
        return Os_Fail(OSServiceId_ClearEvent, E_OS_ACCESS);
    }
    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    Os_Tcb[Os_Running].events &= ~Mask;
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
    return E_OK;
}

StatusType GetEvent(TaskType TaskID, EventMaskRefType Event)
{
    OS_ARGS(TaskID, Event, 0);
    if (Os_IsTask(TaskID) == FALSE)
    {
        return Os_Fail(OSServiceId_GetEvent, E_OS_ID);
    }
    if (Event == NULL_PTR)
    {
        return Os_Error(OSServiceId_GetEvent, E_OS_ILLEGAL_ADDRESS, OS_E_POINTER);
    }
    if ((Os_TaskConfig[TaskID].flags & OS_TASKFLAG_EXTENDED) == 0U)
    {
        return Os_Fail(OSServiceId_GetEvent, E_OS_ACCESS);
    }
    if (Os_Tcb[TaskID].state == OS_TASKSTATE_SUSPENDED)
    {
        return Os_Fail(OSServiceId_GetEvent, E_OS_STATE);
    }
    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    *Event = Os_Tcb[TaskID].events;
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
    return E_OK;
}

StatusType WaitEvent(EventMaskType Mask)
{
    boolean blocked = FALSE;
    StatusType status;

    OS_ARGS(Mask, 0, 0);
    if ((Os_Port_InIsr() == FALSE) && (Os_Running != OS_IDLE) &&
        ((Os_TaskConfig[Os_Running].flags & OS_TASKFLAG_EXTENDED) == 0U))
    {
        return Os_Fail(OSServiceId_WaitEvent, E_OS_ACCESS);
    }
    status = Os_TaskLevelCheck(OSServiceId_WaitEvent, TRUE);
    if (status != E_OK)
    {
        return status;
    }

    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    if ((Os_Tcb[Os_Running].events & Mask) == 0U)
    {
        Os_Tcb[Os_Running].state   = OS_TASKSTATE_WAITING;
        Os_Tcb[Os_Running].waiting = Mask;
        Os_Tcb[Os_Running].effPrio = OS_PRIO(Os_TaskConfig[Os_Running].priority);  /* internal resource released */
        Os_Leave = TRUE;                 /* context kept: the task resumes here */
        blocked  = TRUE;
    }
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();

    if (blocked == TRUE)
    {
        Os_Port_RequestSwitch();
    }
    return E_OK;
}

/* -------------------------------------------------------- interrupt control */
void DisableAllInterrupts(void)
{
    if (Os_DisableAllFlag == FALSE)
    {
        Os_DisableAllSaved = Os_Port_DisableAll();
        Os_DisableAllFlag  = TRUE;
    }
}

void EnableAllInterrupts(void)
{
    if (Os_DisableAllFlag == TRUE)
    {
        Os_DisableAllFlag = FALSE;
        Os_Port_RestoreAll(Os_DisableAllSaved);
        Os_RequestReschedule();
    }
}

void SuspendAllInterrupts(void)
{
    uint32 state = Os_Port_DisableAll();

    if (Os_SuspendAllCnt == 0U)
    {
        Os_SuspendAllSaved = state;
    }
    if (Os_SuspendAllCnt < 255U)
    {
        Os_SuspendAllCnt++;
    }
}

void ResumeAllInterrupts(void)
{
    if (Os_SuspendAllCnt == 0U)
    {
        Os_DetOnly(OSServiceId_ResumeAllInterrupts, OS_E_STATE);   /* SWS_Os_00092: service not performed */
        return;
    }
    Os_SuspendAllCnt--;
    if (Os_SuspendAllCnt == 0U)
    {
        Os_Port_RestoreAll(Os_SuspendAllSaved);
        Os_RequestReschedule();
    }
}

void SuspendOSInterrupts(void)
{
    uint32 state = Os_Port_RaiseOsMask();

    if (Os_SuspendOsCnt == 0U)
    {
        Os_SuspendOsSaved = state;
    }
    if (Os_SuspendOsCnt < 255U)
    {
        Os_SuspendOsCnt++;
    }
}

void ResumeOSInterrupts(void)
{
    if (Os_SuspendOsCnt == 0U)
    {
        Os_DetOnly(OSServiceId_ResumeOSInterrupts, OS_E_STATE);
        return;
    }
    Os_SuspendOsCnt--;
    if (Os_SuspendOsCnt == 0U)
    {
        Os_Port_RestoreOsMask(Os_SuspendOsSaved);
        Os_RequestReschedule();
    }
}

/* ------------------------------------------------- ISR identification / sources */
ISRType GetISRID(void)
{
    return Os_CurIsr;                    /* INVALID_ISR outside a category 2 ISR (SWS_Os_00263/00264) */
}

boolean isOsStarted(void)
{
    return Os_Started;
}

#if (OS_ISR_COUNT > 0U)
/* ISRID must name a category 2 ISR (SWS_Os_00808); these services are called from tasks or category 2 ISRs */
static StatusType Os_IsrSourceCheck(ISRType id, uint8 api)
{
    OS_ARGS(id, 0, 0);
    if ((id >= OS_ISR_COUNT) || (Os_IsrConfig[id].category != 2U))
    {
        return Os_Fail(api, E_OS_ID);
    }
    return E_OK;
}

StatusType EnableInterruptSource(ISRType ISRID, boolean ClearPending)
{
    StatusType st = Os_IsrSourceCheck(ISRID, OSServiceId_EnableInterruptSource);

    if (st != E_OK)
    {
        return st;
    }
    if (Os_IsrSourceEnabled[ISRID] == TRUE)
    {
        OS_ARGS(ISRID, 0, 0);
        return Os_Fail(OSServiceId_EnableInterruptSource, E_OS_NOFUNC);   /* SWS_Os_00809 */
    }
    Os_IsrSourceEnabled[ISRID] = TRUE;
    if (ClearPending == TRUE)
    {
        Os_Port_IrqClearPending(Os_IsrConfig[ISRID].irq);
    }
    Os_Port_IrqEnable(Os_IsrConfig[ISRID].irq);
    return E_OK;
}

StatusType DisableInterruptSource(ISRType ISRID)
{
    StatusType st = Os_IsrSourceCheck(ISRID, OSServiceId_DisableInterruptSource);

    if (st != E_OK)
    {
        return st;
    }
    if (Os_IsrSourceEnabled[ISRID] == FALSE)
    {
        OS_ARGS(ISRID, 0, 0);
        return Os_Fail(OSServiceId_DisableInterruptSource, E_OS_NOFUNC);  /* SWS_Os_00809 */
    }
    Os_IsrSourceEnabled[ISRID] = FALSE;
    Os_Port_IrqDisable(Os_IsrConfig[ISRID].irq);
    return E_OK;
}

StatusType ClearPendingInterrupt(ISRType ISRID)
{
    StatusType st = Os_IsrSourceCheck(ISRID, OSServiceId_ClearPendingInterrupt);

    if (st != E_OK)
    {
        return st;
    }
    Os_Port_IrqClearPending(Os_IsrConfig[ISRID].irq);
    return E_OK;
}
#else
StatusType EnableInterruptSource(ISRType ISRID, boolean ClearPending)
{
    OS_ARGS(ISRID, 0, 0);
    (void)ISRID;
    (void)ClearPending;
    return Os_Fail(OSServiceId_EnableInterruptSource, E_OS_ID);
}

StatusType DisableInterruptSource(ISRType ISRID)
{
    OS_ARGS(ISRID, 0, 0);
    (void)ISRID;
    return Os_Fail(OSServiceId_DisableInterruptSource, E_OS_ID);
}

StatusType ClearPendingInterrupt(ISRType ISRID)
{
    OS_ARGS(ISRID, 0, 0);
    (void)ISRID;
    return Os_Fail(OSServiceId_ClearPendingInterrupt, E_OS_ID);
}
#endif
