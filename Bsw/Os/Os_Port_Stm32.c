/**
 * Os_Port_Stm32.c - Cortex-M33 port of the OS.
 *
 *  - Tasks run in thread mode, privileged, on the process stack (PSP);
 *    exceptions use the main stack (MSP).
 *  - Context switch: PendSV, lowest priority, same level as SysTick, so a
 *    switch never preempts an interrupt handler. PendSV_Handler saves
 *    r4-r11, EXC_RETURN and (if the task used the FPU) s16-s31 on the task
 *    stack and lets Os_Kernel_Switch() choose the next context.
 *  - The context that called StartOS becomes the idle context, on its own
 *    small process stack.
 *  - Interrupts of category 2 must have a numeric priority >= 1 (masked by
 *    SuspendOSInterrupts through BASEPRI); category 1 ISRs use priority 0.
 * The CPU frequency comes from the generated OS_CPU_HZ (same configuration
 * as the clock setup); this port does not call the Mcu driver.
 */
#include "Os.h"
#include "Os_Internal.h"
#include "stm32c5xx.h"

#define OS_IDLE_STACK_WORDS   (64U)
#define OS_LOWEST_PRIO        ((1UL << __NVIC_PRIO_BITS) - 1UL)
#define OS_OS_MASK_BASEPRI    (1UL << (8U - __NVIC_PRIO_BITS))
#define OS_EXC_RETURN_THREAD_PSP  (0xFFFFFFFDUL)
#define OS_XPSR_THUMB         (0x01000000UL)

static Os_StackWordType Os_IdleStack[OS_IDLE_STACK_WORDS] __attribute__((aligned(8)));

void Os_Port_InitSysTick(void)
{
    (void)SysTick_Config(OS_CPU_HZ / OS_TICK_HZ);
    NVIC_SetPriority(SysTick_IRQn, OS_LOWEST_PRIO);
    NVIC_SetPriority(PendSV_IRQn, OS_LOWEST_PRIO);
}

void SysTick_Handler(void)
{
    Os_IncrementCounter(OS_COUNTER_SYSTEM);
}

void Os_Port_RequestSwitch(void)
{
    SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;
    __DSB();
    __ISB();
}

boolean Os_Port_InIsr(void)
{
    return (__get_IPSR() != 0U) ? TRUE : FALSE;
}

/* Builds the first context of a task: exception frame + saved r4-r11/EXC_RETURN. */
Os_ContextType Os_Port_InitContext(TaskType task, Os_StackWordType *stack, uint32 words,
                                   Os_TaskEntryType entry)
{
    uint32 *sp = &stack[words];
    uint32  i;

    (void)task;
    sp = (uint32 *)((uint32)sp & ~7UL);           /* 8-byte alignment */

    sp -= 8;                                      /* hardware frame   */
    sp[0] = 0U;                                   /* r0               */
    sp[1] = 0U;                                   /* r1               */
    sp[2] = 0U;                                   /* r2               */
    sp[3] = 0U;                                   /* r3               */
    sp[4] = 0U;                                   /* r12              */
    sp[5] = (uint32)Os_TaskReturn;                /* lr: task returned without TerminateTask */
    sp[6] = (uint32)entry & ~1UL;                 /* pc               */
    sp[7] = OS_XPSR_THUMB;                        /* xPSR (Thumb)     */

    sp -= 9;                                      /* r4-r11, EXC_RETURN */
    for (i = 0U; i < 8U; i++)
    {
        sp[i] = 0U;
    }
    sp[8] = OS_EXC_RETURN_THREAD_PSP;
    return (Os_ContextType)sp;
}

void Os_Port_ConfigIsr(sint16 irq, uint8 priority)
{
    /* category 1 ISRs get priority 0 (never masked by the OS), category 2 ISRs
     * 1..14 (masked by BASEPRI, above SysTick/PendSV which use 15) */
    NVIC_SetPriority((IRQn_Type)irq, (uint32_t)priority);
    NVIC_EnableIRQ((IRQn_Type)irq);
}

void Os_Port_IrqEnable(sint16 irq)       { NVIC_EnableIRQ((IRQn_Type)irq); }
void Os_Port_IrqDisable(sint16 irq)      { NVIC_DisableIRQ((IRQn_Type)irq); }
void Os_Port_IrqClearPending(sint16 irq) { NVIC_ClearPendingIRQ((IRQn_Type)irq); }

void Os_Port_EnterIdle(void)
{
    /* ST's startup sets PSPLIM to the main-stack limit (top of RAM). Task and idle
     * stacks live in .bss, below that limit: the first push on PSP would raise a
     * stack-overflow UsageFault (escalated to HardFault). Overflow detection of
     * task stacks is done by the kernel canary instead. */
    __set_PSPLIM(0U);
    __set_PSP((uint32)&Os_IdleStack[OS_IDLE_STACK_WORDS]);
    __set_CONTROL(0x02UL);                        /* thread mode on PSP, privileged */
    __ISB();

    Os_Port_InitSysTick();
    Os_RequestReschedule();                       /* first task, if any is READY */
    for (;;)
    {
        Os_Port_Idle();
    }
}

void Os_Port_Idle(void)
{
    __WFI();                                      /* wakes on any pending interrupt */
}

void Os_Port_Shutdown(StatusType error)
{
    (void)error;
    __disable_irq();
    for (;;)
    {
        /* halted: debugger or reset */
    }
}

uint32 Os_Port_DisableAll(void)
{
    uint32 previous = __get_PRIMASK();

    __disable_irq();
    return previous;
}

void Os_Port_RestoreAll(uint32 state)
{
    __set_PRIMASK(state);
}

uint32 Os_Port_RaiseOsMask(void)
{
    uint32 previous = __get_BASEPRI();

    __set_BASEPRI(OS_OS_MASK_BASEPRI);
    return previous;
}

void Os_Port_RestoreOsMask(uint32 state)
{
    __set_BASEPRI(state);
}

/**
 * PendSV: context switch.
 * Entry: hardware has stacked r0-r3, r12, lr, pc, xPSR (and s0-s15, fpscr if
 * the task used the FPU) on PSP. Saved here: [s16-s31], r4-r11, EXC_RETURN.
 * Os_Kernel_Switch(oldPsp) returns the PSP of the context to resume.
 */
__attribute__((naked)) void PendSV_Handler(void)
{
    __asm volatile
    (
        "mrs     r0, psp                 \n"
        "tst     lr, #0x10               \n"   /* bit 4 = 0: FPU context stacked */
        "it      eq                      \n"
        "vstmdbeq r0!, {s16-s31}         \n"
        "stmdb   r0!, {r4-r11, lr}       \n"
        "bl      Os_Kernel_Switch        \n"
        "ldmia   r0!, {r4-r11, lr}       \n"
        "tst     lr, #0x10               \n"
        "it      eq                      \n"
        "vldmiaeq r0!, {s16-s31}         \n"
        "msr     psp, r0                 \n"
        "bx      lr                      \n"
    );
}
