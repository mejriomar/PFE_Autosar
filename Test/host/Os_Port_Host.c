/**
 * Os_Port_Host.c - OS port for host tests (POSIX ucontext).
 *
 * Every task gets a real stack and a real context, so preemption, events and
 * resources run for real on the PC. Ticks are injected by calling
 * Os_IncrementCounter() from the test. The test itself is the idle context.
 *
 * A switch is performed immediately unless "interrupts" are masked or the
 * test marks the caller as an ISR (Host_InIsr); then it stays pending until
 * Host_FlushSwitch(), exactly like a pended PendSV.
 * As on the target, the switch runs on a separate scheduler stack, so a
 * terminating task is never re-initialised on its own stack.
 */
#include <stddef.h>
#include <stdint.h>
#include <ucontext.h>
#include "Os.h"
#include "Os_Internal.h"

extern uint32 SchM_Test_Primask;

unsigned Host_SysTickInitCount;
unsigned Host_IdleCount;
unsigned Host_SwitchCount;
unsigned Host_ShutdownCount;
unsigned Host_LastShutdownError;
unsigned Host_InIsr;
unsigned Host_IsrConfigCount;
unsigned Host_IrqEnableCount, Host_IrqDisableCount, Host_IrqClearCount;
int      Host_LastIrq;
unsigned Host_LastIrqPriority;
unsigned Host_OsMasked;
static unsigned Host_Pending;

static ucontext_t     hctx[OS_TASK_COUNT + 1U];
static Os_TaskEntryType hentry[OS_TASK_COUNT];
static ucontext_t     schedCtx;
static char           schedStack[64U * 1024U] __attribute__((aligned(16)));
static boolean        schedReady;
static Os_ContextType pendingOld;

static void Host_SchedLoop(void)
{
    for (;;)
    {
        ucontext_t *next = (ucontext_t *)Os_Kernel_Switch(pendingOld);

        Host_SwitchCount++;
        (void)swapcontext(&schedCtx, next);
    }
}

static void Host_TaskStart(int task)
{
    hentry[task]();
    Os_TaskReturn();
}

void Host_ResetPort(void)
{
    Host_SysTickInitCount = 0U;
    Host_IdleCount        = 0U;
    Host_SwitchCount      = 0U;
    Host_ShutdownCount    = 0U;
    Host_LastShutdownError = 0U;
    Host_InIsr            = 0U;
    Host_IsrConfigCount   = 0U;
    Host_IrqEnableCount = Host_IrqDisableCount = Host_IrqClearCount = 0U;
    Host_LastIrq          = 0;
    Host_LastIrqPriority  = 0U;
    Host_OsMasked         = 0U;
    Host_Pending          = 0U;
    schedReady            = FALSE;
}

static void Host_Dispatch(void)
{
    TaskType cur = Os_Kernel_Running();

    Host_Pending = 0U;
    if (schedReady == FALSE)
    {
        (void)getcontext(&schedCtx);
        schedCtx.uc_stack.ss_sp   = schedStack;
        schedCtx.uc_stack.ss_size = sizeof(schedStack);
        schedCtx.uc_link          = NULL;
        makecontext(&schedCtx, Host_SchedLoop, 0);
        schedReady = TRUE;
    }
    pendingOld = &hctx[cur];
    (void)swapcontext(&hctx[cur], &schedCtx);
}

static boolean Host_CanSwitch(void)
{
    return ((Host_InIsr == 0U) && (SchM_Test_Primask == 0U) && (Host_OsMasked == 0U)) ? TRUE : FALSE;
}

void Host_FlushSwitch(void)
{
    if ((Host_Pending != 0U) && (Host_CanSwitch() == TRUE))
    {
        Host_Dispatch();
    }
}

void Os_Port_InitSysTick(void)
{
    Host_SysTickInitCount++;
}

void Os_Port_RequestSwitch(void)
{
    Host_Pending = 1U;
    Host_FlushSwitch();
}

boolean Os_Port_InIsr(void)
{
    return (Host_InIsr != 0U) ? TRUE : FALSE;
}

Os_ContextType Os_Port_InitContext(TaskType task, Os_StackWordType *stack, uint32 words,
                                   Os_TaskEntryType entry)
{
    hentry[task] = entry;
    (void)getcontext(&hctx[task]);
    hctx[task].uc_stack.ss_sp   = stack;
    hctx[task].uc_stack.ss_size = (size_t)words * sizeof(Os_StackWordType);
    hctx[task].uc_link          = NULL;
    makecontext(&hctx[task], (void (*)(void))(uintptr_t)Host_TaskStart, 1, (int)task);
    return &hctx[task];
}

void Os_Port_ConfigIsr(sint16 irq, uint8 priority)
{
    Host_IsrConfigCount++;
    Host_LastIrq         = irq;
    Host_LastIrqPriority = priority;
}

void Os_Port_IrqEnable(sint16 irq)       { Host_IrqEnableCount++;  Host_LastIrq = irq; }
void Os_Port_IrqDisable(sint16 irq)      { Host_IrqDisableCount++; Host_LastIrq = irq; }
void Os_Port_IrqClearPending(sint16 irq) { Host_IrqClearCount++;   Host_LastIrq = irq; }

void Os_Port_EnterIdle(void)
{
    Os_Port_InitSysTick();
    Os_RequestReschedule();
}

void Os_Port_Idle(void)
{
    Host_IdleCount++;
}

void Os_Port_Shutdown(StatusType error)
{
    Host_ShutdownCount++;
    Host_LastShutdownError = error;
}

uint32 Os_Port_DisableAll(void)
{
    uint32 previous = SchM_Test_Primask;

    SchM_Test_Primask = 1U;
    return previous;
}

void Os_Port_RestoreAll(uint32 state)
{
    SchM_Test_Primask = state;
    Host_FlushSwitch();
}

uint32 Os_Port_RaiseOsMask(void)
{
    uint32 previous = Host_OsMasked;

    Host_OsMasked = 1U;
    return previous;
}

void Os_Port_RestoreOsMask(uint32 state)
{
    Host_OsMasked = state;
    Host_FlushSwitch();
}
