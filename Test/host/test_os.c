/**
 * test_os.c - host tests of the preemptive OS (SC1 subset).
 *
 * Tasks run for real on their own ucontext stacks (Test/host/Os_Port_Host.c):
 * preemption, events, resources and chaining are exercised, not simulated.
 * The test itself is the idle context; ticks are injected with
 * Os_IncrementCounter(), "interrupts" with Host_InIsr.
 */
#include "utest.h"
#include "Os.h"
#include "Os_Internal.h"
#include "Det.h"
#include "stm32c5xx.h"

extern uint32   SchM_Test_Primask;
extern unsigned Host_SysTickInitCount, Host_IdleCount, Host_SwitchCount;
extern unsigned Host_ShutdownCount, Host_LastShutdownError, Host_InIsr;
extern unsigned Host_IsrConfigCount, Host_LastIrqPriority, Host_OsMasked;
extern unsigned Host_IrqEnableCount, Host_IrqDisableCount, Host_IrqClearCount;
extern int      Host_LastIrq;
DeclareTask(TASK_HIGH);                                   /* OSEK 13.2.2: must be a valid declaration */
DeclareResource(RES_ISR);
DeclareEvent(EV_A);
DeclareAlarm(AL_TICK_LOW);
void EXTI0_IRQHandler(void);                              /* generated wrapper of Isr_Cat2 */
void Host_ResetPort(void);
void Host_FlushSwitch(void);

/* ------------------------------------------------------------ test fixtures */
static char logbuf[128];
static int  loglen;
static void L(char c) { if (loglen < 120) { logbuf[loglen++] = c; logbuf[loglen] = '\0'; } }

static void (*Body[OS_TASK_COUNT])(void);
static void (*StartupBody)(void);
static int  autoRuns, startupCalls, shutdownCalls, errorCalls, preCalls, postCalls, cbCalls;
static StatusType lastErrorStatus, lastShutdownStatus;
static uint8 lastErrorService;
static StatusType r1, r2, r3, r4;
static EventMaskType ev1, ev2;

#define DEFTASK(fn, id) TASK(fn) { if (Body[id] != NULL_PTR) { Body[id](); } (void)TerminateTask(); }
DEFTASK(T_Init,   OS_TASK_INIT)
DEFTASK(T_High,   TASK_HIGH)
DEFTASK(T_Mid,    TASK_MID)
DEFTASK(T_Ext,    TASK_EXT)
DEFTASK(T_Low,    TASK_LOW)
DEFTASK(T_NonPre, TASK_NONPRE)
DEFTASK(T_G1,     TASK_G1)
DEFTASK(T_G2,     TASK_G2)
TASK(T_Auto) { autoRuns++; L('a'); (void)TerminateTask(); }
TASK(T_Ret)  { L('r'); }                                  /* returns without TerminateTask */

ALARMCALLBACK(Test_AlarmCb) { cbCalls++; }

void StartupHook(void)             { startupCalls++; if (StartupBody != NULL_PTR) { StartupBody(); } }
void ShutdownHook(StatusType e)    { shutdownCalls++; lastShutdownStatus = e; }
static TaskType errTask;
static TickType errInc, errCycle;
static AlarmType errAlarm;
static void (*IsrBody)(void);
ISR(Isr_Cat2)         { if (IsrBody != NULL_PTR) { IsrBody(); } }
ISR(EXTI1_IRQHandler) { }                                 /* category 1: the user routine is the vector */

void ErrorHook(StatusType e)
{
    errorCalls++;
    lastErrorStatus  = e;
    lastErrorService = OSErrorGetServiceId();
    if (lastErrorService == OSServiceId_ActivateTask)
    {
        errTask = OSError_ActivateTask_TaskID();
    }
    else if (lastErrorService == OSServiceId_SetRelAlarm)
    {
        errAlarm = OSError_SetRelAlarm_AlarmID();
        errInc   = OSError_SetRelAlarm_increment();
        errCycle = OSError_SetRelAlarm_cycle();
    }
}
void PreTaskHook(void)             { preCalls++; }
void PostTaskHook(void)            { postCalls++; }

static void setup_mode(AppModeType mode)
{
    uint8 i;

    Stub_ResetAll();
    Det_Init(NULL_PTR);
    Host_ResetPort();
    for (i = 0U; i < OS_TASK_COUNT; i++)
    {
        Body[i] = NULL_PTR;
    }
    loglen = 0; logbuf[0] = '\0';
    autoRuns = startupCalls = shutdownCalls = errorCalls = preCalls = postCalls = cbCalls = 0;
    lastErrorStatus = lastShutdownStatus = 0U;
    lastErrorService = 0U;
    r1 = r2 = r3 = r4 = 0U;
    ev1 = ev2 = 0U;
    errTask = 0U; errInc = errCycle = 0U; errAlarm = 0U;
    IsrBody = NULL_PTR;
    SchM_Test_Primask = 0U;
    StartOS(mode);
}

static void setup(void) { setup_mode(OSDEFAULTAPPMODE); }

static boolean log_is(const char *expected)
{
    int i = 0;

    while ((expected[i] != '\0') && (i < loglen) && (expected[i] == logbuf[i])) { i++; }
    return ((expected[i] == '\0') && (i == loglen)) ? TRUE : FALSE;
}

static void expect_last_det(uint8 api, uint8 err)
{
    Det_EntryType e;

    CHECK_EQ(Det_GetLastError(&e), E_OK);
    CHECK_EQ(e.ModuleId, OS_MODULE_ID);
    CHECK_EQ(e.ApiId, api);
    CHECK_EQ(e.ErrorId, err);
}

static TaskStateType state_of(TaskType t)
{
    TaskStateType st = 0xFFU;

    (void)GetTaskState(t, &st);
    return st;
}

/* ------------------------------------------------------------------- tests */
static void test_start(void)
{
    setup();
    CHECK_EQ(startupCalls, 1);
    CHECK_EQ(Host_SysTickInitCount, 1U);
    CHECK_EQ(GetActiveApplicationMode(), OSDEFAULTAPPMODE);
    CHECK_EQ(state_of(OS_TASK_INIT), SUSPENDED);
    CHECK_EQ(Os_Kernel_Running(), OS_TASK_COUNT);              /* idle context runs */
    CHECK_EQ(autoRuns, 0);                                     /* TASK_AUTO is MODE_TEST only */
}

static void high_checks_states(void)
{
    TaskType me = 0xAAU;

    L('h');
    CHECK_EQ(GetTaskID(&me), E_OK);
    CHECK_EQ(me, TASK_HIGH);
    CHECK_EQ(state_of(TASK_HIGH), RUNNING);
    CHECK_EQ(state_of(TASK_LOW), READY);                      /* preempted */
}

static void low_activates_high(void)
{
    volatile int x = 42;

    L('l');
    CHECK_EQ(ActivateTask(TASK_HIGH), E_OK);                  /* preempts at once */
    L('L');
    CHECK_EQ(x, 42);                                          /* context preserved */
}

static void test_preemption(void)
{
    setup();
    Body[TASK_LOW]  = low_activates_high;
    Body[TASK_HIGH] = high_checks_states;
    CHECK_EQ(ActivateTask(TASK_LOW), E_OK);
    CHECK(log_is("lhL"));
    CHECK_EQ(state_of(TASK_LOW), SUSPENDED);
    CHECK_EQ(state_of(TASK_HIGH), SUSPENDED);
    CHECK_EQ(preCalls, 3);                                    /* LOW, HIGH, LOW again */
    CHECK_EQ(postCalls, 3);
    CHECK_EQ(Det_GetStoredCount(), 0U);
}

static void high_activates_three(void)
{
    L('h');
    (void)ActivateTask(TASK_LOW);
    (void)ActivateTask(TASK_AUTO);
    (void)ActivateTask(TASK_MID);
}
static void mark_m(void) { L('m'); }
static void mark_l(void) { L('l'); }

static void test_priority_and_fifo(void)
{
    setup();
    Body[TASK_HIGH] = high_activates_three;
    Body[TASK_MID]  = mark_m;
    Body[TASK_LOW]  = mark_l;
    (void)ActivateTask(TASK_HIGH);
    CHECK(log_is("hmla"));          /* MID first, then LOW before AUTO (activation order) */

    setup();                        /* all three READY while "interrupts" are disabled */
    Body[TASK_HIGH] = mark_m;       /* logs 'm' */
    Body[TASK_MID]  = mark_l;       /* logs 'l' */
    Body[TASK_LOW]  = mark_l;
    DisableAllInterrupts();
    (void)ActivateTask(TASK_LOW);
    (void)ActivateTask(TASK_MID);
    (void)ActivateTask(TASK_HIGH);
    CHECK(log_is(""));
    CHECK_EQ(state_of(TASK_HIGH), READY);
    EnableAllInterrupts();
    CHECK_EQ(logbuf[0], 'm');       /* HIGH, then MID, then LOW */
    CHECK_EQ(logbuf[1], 'l');
}

static void high_overfills_low(void)
{
    r1 = ActivateTask(TASK_LOW);
    r2 = ActivateTask(TASK_LOW);
    r3 = ActivateTask(TASK_LOW);
}

static void mid_self_activation(void)
{
    r1 = ActivateTask(TASK_MID);    /* activation count includes the running instance */
}

static void test_activation_limits(void)
{
    setup();
    Body[TASK_HIGH] = high_overfills_low;
    Body[TASK_LOW]  = mark_l;
    (void)ActivateTask(TASK_HIGH);
    CHECK_EQ(r1, E_OK);
    CHECK_EQ(r2, E_OK);
    CHECK_EQ(r3, E_OS_LIMIT);
    CHECK(log_is("ll"));            /* two queued activations ran, the third was refused */
    CHECK_EQ(errorCalls, 1);
    CHECK_EQ(lastErrorStatus, E_OS_LIMIT);
    CHECK_EQ(lastErrorService, OSServiceId_ActivateTask);
    expect_last_det(OSServiceId_ActivateTask, OS_E_LIMIT);

    setup();
    Body[TASK_MID] = mid_self_activation;
    (void)ActivateTask(TASK_MID);
    CHECK_EQ(r1, E_OS_LIMIT);       /* maxActivations = 1: the running instance counts */
}

static void test_invalid_ids_and_levels(void)
{
    TaskStateType st;
    TaskType id = 0U;

    setup();
    CHECK_EQ(ActivateTask(OS_TASK_COUNT), E_OS_ID);
    expect_last_det(OSServiceId_ActivateTask, OS_E_ID);
    CHECK_EQ(GetTaskState(OS_TASK_COUNT, &st), E_OS_ID);
    CHECK_EQ(GetTaskState(OS_TASK_INIT, NULL_PTR), E_OS_ILLEGAL_ADDRESS);
    CHECK_EQ(GetTaskID(NULL_PTR), E_OS_ILLEGAL_ADDRESS);
    CHECK_EQ(GetTaskID(&id), E_OK);
    CHECK_EQ(id, INVALID_TASK);                               /* idle: no task running */
    CHECK_EQ(TerminateTask(), E_OS_CALLEVEL);
    CHECK_EQ(Schedule(), E_OS_CALLEVEL);
    CHECK_EQ(ChainTask(TASK_LOW), E_OS_CALLEVEL);
    CHECK_EQ(ChainTask(OS_TASK_COUNT), E_OS_ID);
    CHECK_EQ(ClearEvent(EV_A), E_OS_CALLEVEL);
    CHECK_EQ(WaitEvent(EV_A), E_OS_CALLEVEL);
    CHECK_EQ(GetResource(RES_LOW_HIGH), E_OS_CALLEVEL);
    CHECK_EQ(ReleaseResource(RES_LOW_HIGH), E_OS_CALLEVEL);
    CHECK_EQ(GetResource(OS_RESOURCE_COUNT), E_OS_ID);
    CHECK(errorCalls > 5);                                    /* every failure reached ErrorHook */
}

static void nonpre_body(void)
{
    L('n');
    (void)ActivateTask(TASK_HIGH);
    L('N');                                                   /* no preemption: HIGH waits */
    (void)Schedule();                                         /* explicit rescheduling point */
    L('S');
}
static void nonpre_noschedule(void)
{
    L('n');
    (void)ActivateTask(TASK_HIGH);
    L('N');
}
static void mark_h(void) { L('h'); }

static void test_non_preemptive(void)
{
    setup();
    Body[TASK_NONPRE] = nonpre_body;
    Body[TASK_HIGH]   = mark_h;
    (void)ActivateTask(TASK_NONPRE);
    CHECK(log_is("nNhS"));

    setup();
    Body[TASK_NONPRE] = nonpre_noschedule;
    Body[TASK_HIGH]   = mark_h;
    (void)ActivateTask(TASK_NONPRE);
    CHECK(log_is("nNh"));                                     /* HIGH ran after NONPRE ended */
}

static void ext_waits(void)
{
    L('e');
    CHECK_EQ(WaitEvent(EV_A | EV_B), E_OK);
    L('E');
    CHECK_EQ(GetEvent(TASK_EXT, &ev1), E_OK);
    CHECK_EQ(ClearEvent(EV_A), E_OK);
    CHECK_EQ(GetEvent(TASK_EXT, &ev2), E_OK);
}

static void test_events(void)
{
    EventMaskType ev = 0U;

    setup();
    Body[TASK_EXT] = ext_waits;
    CHECK_EQ(SetEvent(TASK_EXT, EV_A), E_OS_STATE);           /* suspended */
    CHECK_EQ(SetEvent(TASK_LOW, EV_A), E_OS_ACCESS);          /* basic task */
    CHECK_EQ(SetEvent(OS_TASK_COUNT, EV_A), E_OS_ID);
    CHECK_EQ(GetEvent(TASK_EXT, &ev), E_OS_STATE);
    CHECK_EQ(GetEvent(TASK_LOW, &ev), E_OS_ACCESS);
    CHECK_EQ(GetEvent(TASK_EXT, NULL_PTR), E_OS_ILLEGAL_ADDRESS);

    CHECK_EQ(ActivateTask(TASK_EXT), E_OK);
    CHECK(log_is("e"));
    CHECK_EQ(state_of(TASK_EXT), WAITING);                    /* blocked in WaitEvent */
    CHECK_EQ(Os_Kernel_Running(), OS_TASK_COUNT);
    CHECK_EQ(SetEvent(TASK_EXT, EV_B), E_OK);                 /* wakes it, it preempts idle */
    CHECK(log_is("eE"));
    CHECK_EQ(ev1, EV_B);
    CHECK_EQ(ev2, EV_B);                                      /* clearing EV_A did not touch EV_B */
    CHECK_EQ(state_of(TASK_EXT), SUSPENDED);
    CHECK_EQ(GetEvent(TASK_EXT, &ev), E_OS_STATE);            /* events cleared at termination */
}

static void ext_prior_event(void)
{
    (void)SetEvent(TASK_EXT, EV_A);
    L('x');
    r1 = WaitEvent(EV_A);                                     /* already set: returns at once */
    L('y');
}
static void mid_waits(void)    { r1 = WaitEvent(EV_A); }
static void ext_waits_with_resource(void)
{
    CHECK_EQ(GetResource(RES_LOW_MID), E_OK);
    r1 = WaitEvent(EV_A);
    CHECK_EQ(ReleaseResource(RES_LOW_MID), E_OK);
}

static void test_event_edge_cases(void)
{
    setup();
    Body[TASK_EXT] = ext_prior_event;
    (void)ActivateTask(TASK_EXT);
    CHECK(log_is("xy"));
    CHECK_EQ(r1, E_OK);

    setup();
    Body[TASK_MID] = mid_waits;
    (void)ActivateTask(TASK_MID);
    CHECK_EQ(r1, E_OS_ACCESS);                                /* WaitEvent from a basic task */

    setup();
    Body[TASK_EXT] = ext_waits_with_resource;
    (void)ActivateTask(TASK_EXT);
    CHECK_EQ(r1, E_OS_RESOURCE);                              /* WaitEvent while holding a resource */
}

static void test_event_from_alarm(void)
{
    setup();
    Body[TASK_EXT] = ext_waits;
    (void)ActivateTask(TASK_EXT);
    CHECK_EQ(state_of(TASK_EXT), WAITING);
    CHECK_EQ(SetRelAlarm(AL_EVENT, 1U, 0U), E_OK);
    Os_IncrementCounter(OS_COUNTER_SYSTEM);                   /* "tick ISR" */
    CHECK(log_is("eE"));
    CHECK_EQ(ev1, EV_A);
}

static void low_res_high(void)
{
    CHECK_EQ(GetResource(RES_LOW_HIGH), E_OK);
    (void)ActivateTask(TASK_MID);
    (void)ActivateTask(TASK_HIGH);                            /* priority = ceiling: no preemption */
    L('l');
    CHECK_EQ(ReleaseResource(RES_LOW_HIGH), E_OK);
    L('L');
}
static void low_res_mid(void)
{
    CHECK_EQ(GetResource(RES_LOW_MID), E_OK);
    (void)ActivateTask(TASK_MID);                             /* priority = ceiling: waits */
    (void)ActivateTask(TASK_HIGH);                            /* above the ceiling: preempts */
    L('l');
    CHECK_EQ(ReleaseResource(RES_LOW_MID), E_OK);
    L('L');
}
static void low_res_scheduler(void)
{
    CHECK_EQ(GetResource(RES_SCHEDULER), E_OK);
    (void)ActivateTask(TASK_HIGH);
    L('l');
    CHECK_EQ(ReleaseResource(RES_SCHEDULER), E_OK);
    L('L');
}

static void low_res_errors(void)
{
    CHECK_EQ(GetResource(RES_LOW_HIGH), E_OK);
    CHECK_EQ(GetResource(RES_LOW_HIGH), E_OS_ACCESS);         /* already occupied */
    CHECK_EQ(GetResource(RES_LOW_MID), E_OK);
    CHECK_EQ(ReleaseResource(RES_LOW_HIGH), E_OS_NOFUNC);     /* not the last one taken */
    r1 = TerminateTask();                                     /* resources still held */
    CHECK_EQ(ReleaseResource(RES_LOW_MID), E_OK);
    CHECK_EQ(ReleaseResource(RES_LOW_HIGH), E_OK);
    CHECK_EQ(ReleaseResource(RES_LOW_HIGH), E_OS_NOFUNC);     /* no longer held */
}
static void high_takes_low_ceiling(void) { r2 = GetResource(RES_LOW_MID); }  /* prio 3 > ceiling 2 */

static void test_resources(void)
{
    setup();
    Body[TASK_LOW] = low_res_high;  Body[TASK_MID] = mark_m;  Body[TASK_HIGH] = mark_h;
    (void)ActivateTask(TASK_LOW);
    CHECK(log_is("lhmL"));

    setup();
    Body[TASK_LOW] = low_res_mid;   Body[TASK_MID] = mark_m;  Body[TASK_HIGH] = mark_h;
    (void)ActivateTask(TASK_LOW);
    CHECK(log_is("hlmL"));

    setup();
    Body[TASK_LOW] = low_res_scheduler;  Body[TASK_HIGH] = mark_h;
    (void)ActivateTask(TASK_LOW);
    CHECK(log_is("lhL"));                                     /* HIGH deferred to the release */

    setup();
    Body[TASK_LOW] = low_res_errors;
    (void)ActivateTask(TASK_LOW);
    CHECK_EQ(r1, E_OS_RESOURCE);

    setup();
    Body[TASK_HIGH] = high_takes_low_ceiling;
    (void)ActivateTask(TASK_HIGH);
    CHECK_EQ(r2, E_OS_ACCESS);                                /* base priority above the ceiling */
}

static void high_chains_mid(void) { L('h'); r1 = ChainTask(TASK_MID); L('X'); }
static void high_chain_fails(void)
{
    (void)ActivateTask(TASK_LOW);
    (void)ActivateTask(TASK_LOW);
    r1 = ChainTask(TASK_LOW);                                 /* limit reached: not terminated */
    L('c');
}

static void test_chain_task(void)
{
    setup();
    Body[TASK_HIGH] = high_chains_mid;  Body[TASK_MID] = mark_m;
    (void)ActivateTask(TASK_HIGH);
    CHECK(log_is("hm"));                                      /* 'X' never reached */

    setup();
    Body[TASK_HIGH] = high_chain_fails;  Body[TASK_LOW] = mark_l;
    (void)ActivateTask(TASK_HIGH);
    CHECK_EQ(r1, E_OS_LIMIT);
    CHECK(log_is("cll"));
}

static void test_task_return_without_terminate(void)
{
    setup();
    (void)ActivateTask(TASK_RET);
    CHECK(log_is("r"));
    CHECK_EQ(errorCalls, 1);
    CHECK_EQ(lastErrorStatus, E_OS_MISSINGEND);
    expect_last_det(OSServiceId_TaskReturn, OS_E_MISSINGEND);
    CHECK_EQ(state_of(TASK_RET), SUSPENDED);                  /* still cleaned up */
    (void)ActivateTask(TASK_RET);                             /* and can run again */
    CHECK(log_is("rr"));
}

static void test_counters_and_alarms(void)
{
    TickType v = 0U, e = 0U, t = 0U;
    AlarmBaseType base;
    int i;

    setup();
    CHECK_EQ(GetCounterValue(CNT_SW, &v), E_OK);
    CHECK_EQ(v, 0U);
    CHECK_EQ(GetCounterValue(CNT_SW, NULL_PTR), E_OS_ILLEGAL_ADDRESS);
    CHECK_EQ(GetCounterValue(OS_COUNTER_COUNT, &v), E_OS_ID);
    CHECK_EQ(IncrementCounter(OS_COUNTER_SYSTEM), E_OS_ID);   /* hardware counter */
    CHECK_EQ(IncrementCounter(OS_COUNTER_COUNT), E_OS_ID);
    CHECK_EQ(GetAlarmBase(AL_SW_CB, &base), E_OK);
    CHECK_EQ(base.maxallowedvalue, 9U);
    CHECK_EQ(base.ticksperbase, 1U);
    CHECK_EQ(base.mincycle, 2U);
    CHECK_EQ(GetAlarmBase(AL_TICK_LOW, &base), E_OK);
    CHECK_EQ(base.maxallowedvalue, 0xFFFFFFFFU);
    CHECK_EQ(GetAlarmBase(OS_ALARM_COUNT, &base), E_OS_ID);

    /* validation */
    CHECK_EQ(SetRelAlarm(AL_SW_CB, 0U, 0U), E_OS_VALUE);
    CHECK_EQ(SetRelAlarm(AL_SW_CB, 10U, 0U), E_OS_VALUE);     /* > max allowed */
    CHECK_EQ(SetRelAlarm(AL_SW_CB, 3U, 1U), E_OS_VALUE);      /* cycle < min cycle */
    CHECK_EQ(SetRelAlarm(AL_SW_CB, 3U, 10U), E_OS_VALUE);     /* cycle > max allowed */
    CHECK_EQ(SetAbsAlarm(AL_SW_CB, 10U, 0U), E_OS_VALUE);
    CHECK_EQ(SetRelAlarm(OS_ALARM_COUNT, 3U, 0U), E_OS_ID);
    CHECK_EQ(GetAlarm(AL_SW_CB, &t), E_OS_NOFUNC);
    CHECK_EQ(CancelAlarm(AL_SW_CB), E_OS_NOFUNC);

    /* one shot relative alarm + callback */
    CHECK_EQ(SetRelAlarm(AL_SW_CB, 3U, 0U), E_OK);
    CHECK_EQ(SetRelAlarm(AL_SW_CB, 3U, 0U), E_OS_STATE);
    CHECK_EQ(GetAlarm(AL_SW_CB, &t), E_OK);
    CHECK_EQ(t, 3U);
    CHECK_EQ(IncrementCounter(CNT_SW), E_OK);
    CHECK_EQ(GetAlarm(AL_SW_CB, &t), E_OK);
    CHECK_EQ(t, 2U);
    CHECK_EQ(IncrementCounter(CNT_SW), E_OK);
    CHECK_EQ(IncrementCounter(CNT_SW), E_OK);
    CHECK_EQ(cbCalls, 1);
    CHECK_EQ(GetAlarm(AL_SW_CB, &t), E_OS_NOFUNC);            /* one shot is over */

    /* cancel */
    CHECK_EQ(SetRelAlarm(AL_SW_CB, 2U, 0U), E_OK);
    CHECK_EQ(CancelAlarm(AL_SW_CB), E_OK);
    (void)IncrementCounter(CNT_SW);
    (void)IncrementCounter(CNT_SW);
    CHECK_EQ(cbCalls, 1);

    /* elapsed value across wrap-around (modulus 10) */
    setup();
    v = 0U;
    for (i = 0; i < 3; i++) { (void)IncrementCounter(CNT_SW); }
    CHECK_EQ(GetElapsedValue(CNT_SW, &v, &e), E_OK);
    CHECK_EQ(e, 3U);
    CHECK_EQ(v, 3U);
    for (i = 0; i < 8; i++) { (void)IncrementCounter(CNT_SW); }   /* 3 + 8 = 11 -> 1 */
    CHECK_EQ(GetElapsedValue(CNT_SW, &v, &e), E_OK);
    CHECK_EQ(e, 8U);
    CHECK_EQ(v, 1U);
    v = 10U;
    CHECK_EQ(GetElapsedValue(CNT_SW, &v, &e), E_OS_VALUE);
    CHECK_EQ(GetElapsedValue(CNT_SW, NULL_PTR, &e), E_OS_ILLEGAL_ADDRESS);

    /* absolute cyclic alarm: expiry 8, then (8 + 5) mod 10 = 3, 8, 3, 8 */
    setup();
    CHECK_EQ(SetAbsAlarm(AL_SW_CB, 8U, 5U), E_OK);
    for (i = 0; i < 30; i++) { (void)IncrementCounter(CNT_SW); }
    CHECK_EQ(cbCalls, 5);
    CHECK_EQ(GetCounterValue(CNT_SW, &v), E_OK);
    CHECK_EQ(v, 0U);                                          /* 30 increments = 3 full wraps */
}

static void high_runs_ticks(void)
{
    int i;

    L('h');
    for (i = 0; i < 15; i++)
    {
        Os_IncrementCounter(OS_COUNTER_SYSTEM);               /* alarm every 5 ticks, LOW cannot run */
    }
}

static void test_alarm_activation_overrun(void)
{
    setup();
    Body[TASK_HIGH] = high_runs_ticks;
    Body[TASK_LOW]  = mark_l;
    CHECK_EQ(SetRelAlarm(AL_TICK_LOW, 5U, 5U), E_OK);
    (void)ActivateTask(TASK_HIGH);
    CHECK(log_is("hll"));                                     /* 3 expiries, 2 activations kept */
    CHECK_EQ(errorCalls, 1);
    CHECK_EQ(lastErrorStatus, E_OS_LIMIT);
    CHECK_EQ(lastErrorService, OSServiceId_ActivateTask);
    expect_last_det(OSServiceId_ActivateTask, OS_E_LIMIT);
}

static void test_autostart_modes(void)
{
    int i;

    setup();                                                  /* default mode */
    CHECK_EQ(autoRuns, 0);
    CHECK_EQ(SetRelAlarm(AL_AUTO_REL, 3U, 3U), E_OK);         /* not started automatically */
    CHECK_EQ(CancelAlarm(AL_AUTO_REL), E_OK);

    setup_mode(MODE_TEST);
    CHECK_EQ(GetActiveApplicationMode(), MODE_TEST);
    CHECK_EQ(autoRuns, 1);                                    /* autostart task ran in StartOS */
    Body[TASK_MID] = mark_m;
    for (i = 0; i < 60; i++)
    {
        Os_IncrementCounter(OS_COUNTER_SYSTEM);
    }
    CHECK_EQ(loglen, 1 + 20 + 1);                             /* 'a', 20 cyclic MID, 1 absolute MID */

    setup_mode(7U);                                           /* invalid mode */
    CHECK_EQ(shutdownCalls, 1);
    CHECK_EQ(lastShutdownStatus, E_OS_VALUE);
    CHECK_EQ(Host_ShutdownCount, 1U);
}

static void test_hooks_and_shutdown(void)
{
    setup();
    CHECK_EQ(startupCalls, 1);
    ShutdownOS(0x55U);
    CHECK_EQ(shutdownCalls, 1);
    CHECK_EQ(lastShutdownStatus, 0x55U);
    CHECK_EQ(Host_LastShutdownError, 0x55U);
}

static void mid_disabled_terminate(void)
{
    DisableAllInterrupts();
    r1 = TerminateTask();
    EnableAllInterrupts();
}

static void test_interrupt_control(void)
{
    setup();
    Body[TASK_HIGH] = mark_h;
    DisableAllInterrupts();
    CHECK_EQ(SchM_Test_Primask, 1U);
    (void)ActivateTask(TASK_HIGH);
    CHECK(log_is(""));                                        /* switch deferred while masked */
    CHECK_EQ(state_of(TASK_HIGH), READY);
    EnableAllInterrupts();
    CHECK(log_is("h"));
    CHECK_EQ(SchM_Test_Primask, 0U);

    setup();
    Body[TASK_MID] = mid_disabled_terminate;
    (void)ActivateTask(TASK_MID);
    CHECK_EQ(r1, E_OS_DISABLEDINT);                           /* service refused, task continues */

    setup();
    SuspendAllInterrupts();
    SuspendAllInterrupts();
    ResumeAllInterrupts();
    CHECK_EQ(SchM_Test_Primask, 1U);                          /* still nested */
    ResumeAllInterrupts();
    CHECK_EQ(SchM_Test_Primask, 0U);
    SuspendOSInterrupts();
    SuspendOSInterrupts();
    ResumeOSInterrupts();
    ResumeOSInterrupts();
    CHECK_EQ(errorCalls, 0);
    ResumeAllInterrupts();                                    /* unbalanced */
    CHECK_EQ(errorCalls, 0);                                  /* void service: no ErrorHook (SWS_Os_00367) */
    expect_last_det(OSServiceId_ResumeAllInterrupts, OS_E_STATE);
    ResumeOSInterrupts();
    CHECK_EQ(errorCalls, 0);
}

static void test_isr_context(void)
{
    setup();
    Body[TASK_HIGH] = mark_h;
    Host_InIsr = 1U;
    CHECK_EQ(ActivateTask(TASK_HIGH), E_OK);                  /* allowed from an ISR */
    CHECK(log_is(""));                                        /* ...but dispatch waits for the ISR exit */
    CHECK_EQ(state_of(TASK_HIGH), READY);
    CHECK_EQ(TerminateTask(), E_OS_CALLEVEL);
    CHECK_EQ(GetResource(RES_LOW_HIGH), E_OS_ACCESS);         /* not configured for an ISR */
    CHECK_EQ(WaitEvent(EV_A), E_OS_CALLEVEL);
    Host_InIsr = 0U;
    Host_FlushSwitch();                                       /* PendSV after the ISR returns */
    CHECK(log_is("h"));
}


/* ---------------------------------------------------- OSEK conformity tests */
static void low_activates_mid(void)
{
    L('l');
    (void)ActivateTask(TASK_MID);
    L('L');
}

static void g1_body(void)
{
    L('1');
    (void)ActivateTask(TASK_G2);        /* same group: cannot preempt */
    L('a');
    (void)ActivateTask(TASK_MID);       /* prio 2 <= group ceiling 2: cannot preempt either */
    L('b');
    r1 = Schedule();                    /* releases the internal resource: G2 and MID run */
    L('z');
}
static void g2_mark(void) { L('g'); }
static void g1_activates_high(void)
{
    L('1');
    (void)ActivateTask(TASK_HIGH);      /* prio 3 > ceiling 2: preempts */
    L('2');
}

static void test_internal_resources(void)
{
    setup();
    Body[TASK_G1] = g1_body;  Body[TASK_G2] = g2_mark;  Body[TASK_MID] = mark_m;
    (void)ActivateTask(TASK_G1);
    CHECK(log_is("1abgmz"));            /* G2 first (FIFO), then MID, then G1 resumes */
    CHECK_EQ(r1, E_OK);

    setup();
    Body[TASK_G1] = g1_activates_high;  Body[TASK_HIGH] = mark_h;
    (void)ActivateTask(TASK_G1);
    CHECK(log_is("1h2"));               /* higher than the ceiling: preempts */

    /* without the group a priority 2 task would preempt a priority 1 task */
    setup();
    Body[TASK_LOW] = low_activates_mid;  Body[TASK_MID] = mark_m;
    (void)ActivateTask(TASK_LOW);
    CHECK(log_is("lmL"));
}

static void isr_uses_resource(void)
{
    r1 = GetResource(RES_ISR);
    r2 = GetResource(RES_ISR);          /* already held */
    ev1 = Host_OsMasked;                /* category 2 interrupts are masked while it is held */
    r3 = ReleaseResource(RES_ISR);
    ev2 = Host_OsMasked;
    (void)ActivateTask(TASK_HIGH);
}
static void isr_leaks_resource(void) { r1 = GetResource(RES_ISR); }
static void isr_bad_release(void)    { r1 = ReleaseResource(RES_ISR); }
static void low_holds_isr_resource(void)
{
    r1 = GetResource(RES_ISR);
    ev1 = Host_OsMasked;
    r2 = ReleaseResource(RES_ISR);
    ev2 = Host_OsMasked;
}

static void test_isr_objects(void)
{
    setup();
    CHECK_EQ(Host_IsrConfigCount, 2U);                        /* both ISRs configured by StartOS */
    CHECK_EQ(Host_LastIrq, EXTI1_IRQn);
    CHECK_EQ(Host_LastIrqPriority, 0U);                       /* category 1: never masked by the OS */

    /* category 2 ISR using a resource shared with a task */
    setup();
    Body[TASK_HIGH] = mark_h;
    IsrBody = isr_uses_resource;
    Host_InIsr = 1U;
    EXTI0_IRQHandler();
    Host_InIsr = 0U;
    CHECK_EQ(r1, E_OK);
    CHECK_EQ(r2, E_OS_ACCESS);
    CHECK_EQ(ev1, 1U);
    CHECK_EQ(r3, E_OK);
    CHECK_EQ(ev2, 0U);
    CHECK_EQ(errorCalls, 1);                                  /* the failed second Get */
    Host_FlushSwitch();
    CHECK(log_is("h"));

    /* ISR ends with a resource held: error reported, resource and mask released */
    setup();
    IsrBody = isr_leaks_resource;
    Host_InIsr = 1U;
    EXTI0_IRQHandler();
    CHECK_EQ(errorCalls, 1);
    CHECK_EQ(lastErrorStatus, E_OS_RESOURCE);
    CHECK_EQ(Host_OsMasked, 0U);
    IsrBody = isr_uses_resource;
    EXTI0_IRQHandler();
    Host_InIsr = 0U;
    CHECK_EQ(r1, E_OK);                                       /* free again */

    /* ISR ends with interrupts disabled */
    setup();
    IsrBody = NULL_PTR;
    Host_InIsr = 1U;
    SuspendOSInterrupts();
    EXTI0_IRQHandler();
    Host_InIsr = 0U;
    CHECK_EQ(lastErrorStatus, E_OS_DISABLEDINT);

    /* releasing something never taken */
    setup();
    IsrBody = isr_bad_release;
    Host_InIsr = 1U;
    EXTI0_IRQHandler();
    Host_InIsr = 0U;
    CHECK_EQ(r1, E_OS_NOFUNC);

    /* a task using the same resource also masks the category 2 interrupts */
    setup();
    Body[TASK_LOW] = low_holds_isr_resource;
    (void)ActivateTask(TASK_LOW);
    CHECK_EQ(r1, E_OK);
    CHECK_EQ(ev1, 1U);
    CHECK_EQ(r2, E_OK);
    CHECK_EQ(ev2, 0U);
}

static void hook_activates_low(void)
{
    Body[TASK_LOW] = mark_l;
    (void)ActivateTask(TASK_LOW);
}

static void test_startup_order_and_macros(void)
{
    /* OSEK 11.3: tasks activated inside StartupHook come before the autostart tasks */
    StartupBody = hook_activates_low;
    setup_mode(MODE_TEST);
    StartupBody = NULL_PTR;
    CHECK(log_is("la"));
    CHECK_EQ(autoRuns, 1);

    /* OSError_<service>_<parameter> macros inside ErrorHook */
    setup();
    CHECK_EQ(ActivateTask(0x77U), E_OS_ID);
    CHECK_EQ(errTask, 0x77U);
    CHECK_EQ(SetRelAlarm(AL_TICK_LOW, 0U, 7U), E_OS_VALUE);
    CHECK_EQ(errAlarm, AL_TICK_LOW);
    CHECK_EQ(errInc, 0U);
    CHECK_EQ(errCycle, 7U);

    /* counter constants (OSEK 13.6.4) agree with GetAlarmBase */
    {
        AlarmBaseType base;

        CHECK_EQ(GetAlarmBase(AL_SW_CB, &base), E_OK);
        CHECK_EQ(base.maxallowedvalue, OSMAXALLOWEDVALUE_CNT_SW);
        CHECK_EQ(base.ticksperbase, OSTICKSPERBASE_CNT_SW);
        CHECK_EQ(base.mincycle, OSMINCYCLE_CNT_SW);
        CHECK_EQ(OSTICKDURATION, 1000000UL);                  /* 1 kHz tick = 1 ms in ns */
        CHECK_EQ(OSMAXALLOWEDVALUE, OSMAXALLOWEDVALUE_OS_COUNTER_SYSTEM);
    }
}

static void low_corrupts_stack(void)
{
    Os_TaskConfig[TASK_LOW].stack[0] = 0U;                    /* simulated overflow */
    (void)ActivateTask(TASK_HIGH);                            /* switch: canary is checked */
    L('l');
}

static void low_corrupts_then_ends(void)
{
    Os_TaskConfig[TASK_LOW].stack[0] = 0U;                    /* no switch before TerminateTask */
}

static void test_schedule_tables(void)
{
    ScheduleTableStatusType s = 0xFFU;
    int i;

    setup();
    Body[TASK_LOW] = mark_l; Body[TASK_MID] = mark_m; Body[TASK_HIGH] = mark_h;

    /* errors */
    CHECK_EQ(StartScheduleTableRel(0x77U, 1U), E_OS_ID);
    CHECK_EQ(StartScheduleTableRel(ST_A, 0U), E_OS_VALUE);
    CHECK_EQ(StopScheduleTable(ST_A), E_OS_NOFUNC);
    CHECK_EQ(GetScheduleTableStatus(ST_A, NULL_PTR), E_OS_ILLEGAL_ADDRESS);
    CHECK_EQ(GetScheduleTableStatus(0x77U, &s), E_OS_ID);
    CHECK_EQ(GetScheduleTableStatus(ST_A, &s), E_OK);
    CHECK_EQ(s, SCHEDULETABLE_STOPPED);
    CHECK_EQ(NextScheduleTable(ST_A, ST_B), E_OS_NOFUNC);     /* From is not running */

    /* repeating table, relative start: EP offsets 0/4/7, duration 10 */
    CHECK_EQ(StartScheduleTableRel(ST_A, 2U), E_OK);
    CHECK_EQ(StartScheduleTableRel(ST_A, 2U), E_OS_STATE);
    (void)GetScheduleTableStatus(ST_A, &s);
    CHECK_EQ(s, SCHEDULETABLE_RUNNING);
    for (i = 0; i < 25; i++) { Os_IncrementCounter(OS_COUNTER_SYSTEM); }
    CHECK(log_is("lmhlmhl"));
    CHECK_EQ(StopScheduleTable(ST_A), E_OK);
    for (i = 0; i < 25; i++) { Os_IncrementCounter(OS_COUNTER_SYSTEM); }
    CHECK(log_is("lmhlmhl"));                                 /* stopped: nothing more */
    (void)GetScheduleTableStatus(ST_A, &s);
    CHECK_EQ(s, SCHEDULETABLE_STOPPED);

    /* single-shot + NextScheduleTable chaining */
    setup();
    Body[TASK_LOW] = mark_l; Body[TASK_MID] = mark_m; Body[TASK_HIGH] = mark_h;
    CHECK_EQ(StartScheduleTableRel(ST_B, 1U), E_OK);
    CHECK_EQ(NextScheduleTable(ST_B, ST_A), E_OK);
    (void)GetScheduleTableStatus(ST_A, &s);
    CHECK_EQ(s, SCHEDULETABLE_NEXT);
    CHECK_EQ(NextScheduleTable(ST_B, ST_A), E_OS_STATE);      /* already chained */
    CHECK_EQ(StartScheduleTableRel(ST_A, 1U), E_OS_STATE);
    for (i = 0; i < 11; i++) { Os_IncrementCounter(OS_COUNTER_SYSTEM); }
    CHECK(log_is("hlmh"));
    (void)GetScheduleTableStatus(ST_B, &s);
    CHECK_EQ(s, SCHEDULETABLE_STOPPED);
    (void)GetScheduleTableStatus(ST_A, &s);
    CHECK_EQ(s, SCHEDULETABLE_RUNNING);

    /* stopping a chained table removes the chain */
    setup();
    CHECK_EQ(StartScheduleTableRel(ST_B, 1U), E_OK);
    CHECK_EQ(NextScheduleTable(ST_B, ST_A), E_OK);
    CHECK_EQ(StopScheduleTable(ST_A), E_OK);
    (void)GetScheduleTableStatus(ST_B, &s);
    CHECK_EQ(s, SCHEDULETABLE_RUNNING);
    for (i = 0; i < 12; i++) { Os_IncrementCounter(OS_COUNTER_SYSTEM); }
    (void)GetScheduleTableStatus(ST_A, &s);
    CHECK_EQ(s, SCHEDULETABLE_STOPPED);

    /* absolute start */
    setup();
    Body[TASK_HIGH] = mark_h;
    CHECK_EQ(StartScheduleTableAbs(ST_B, 5U), E_OK);          /* start at 5, EP at 6 */
    for (i = 0; i < 5; i++) { Os_IncrementCounter(OS_COUNTER_SYSTEM); }
    CHECK(log_is(""));
    Os_IncrementCounter(OS_COUNTER_SYSTEM);
    CHECK(log_is("h"));

    /* event action */
    setup();
    Body[TASK_EXT] = ext_waits;
    (void)ActivateTask(TASK_EXT);
    CHECK_EQ(StartScheduleTableRel(ST_EV, 1U), E_OK);
    Os_IncrementCounter(OS_COUNTER_SYSTEM);
    CHECK(log_is("e"));                                       /* ext_waits logged 'e', now waiting */
    Os_IncrementCounter(OS_COUNTER_SYSTEM);
    CHECK(log_is("eE"));

    /* autostart in MODE_ST (relative 2, EP offset 0): tick 2 */
    setup_mode(MODE_ST);
    Body[TASK_MID] = mark_m;
    Os_IncrementCounter(OS_COUNTER_SYSTEM);
    CHECK(log_is(""));
    Os_IncrementCounter(OS_COUNTER_SYSTEM);
    CHECK(log_is("m"));
    (void)GetScheduleTableStatus(ST_AUTO, &s);
    CHECK_EQ(s, SCHEDULETABLE_RUNNING);
    for (i = 0; i < 4; i++) { Os_IncrementCounter(OS_COUNTER_SYSTEM); }
    (void)GetScheduleTableStatus(ST_AUTO, &s);
    CHECK_EQ(s, SCHEDULETABLE_STOPPED);

    /* OSError macros */
    setup();
    CHECK_EQ(StartScheduleTableRel(ST_A, 0U), E_OS_VALUE);
    CHECK_EQ(lastErrorService, OSServiceId_StartScheduleTableRel);
}

static ISRType isrIdSeen = 0x55U;
static void isr_reads_id(void) { isrIdSeen = GetISRID(); }
static boolean startedInHook = TRUE;
static void hook_reads_started(void) { startedInHook = isOsStarted(); }

/* Identifiers and services that AUTOSAR OS SWS R26-11 requires in every scalability class */
static void test_sc1_services(void)
{
    TickType cnt = 0U;

    /* SWS chapter 8.4: service identifiers (the SWS gives none to the OSEK services) */
    CHECK_EQ(OSServiceId_GetISRID, 0x01U);
    CHECK_EQ(OSServiceId_StartScheduleTableRel, 0x07U);
    CHECK_EQ(OSServiceId_StartScheduleTableAbs, 0x08U);
    CHECK_EQ(OSServiceId_StopScheduleTable, 0x09U);
    CHECK_EQ(OSServiceId_NextScheduleTable, 0x0AU);
    CHECK_EQ(OSServiceId_GetScheduleTableStatus, 0x0EU);
    CHECK_EQ(OSServiceId_IncrementCounter, 0x0FU);
    CHECK_EQ(OSServiceId_GetCounterValue, 0x10U);
    CHECK_EQ(OSServiceId_GetElapsedValue, 0x11U);
    CHECK_EQ(OSServiceId_DisableInterruptSource, 0x30U);
    CHECK_EQ(OSServiceId_EnableInterruptSource, 0x31U);
    CHECK_EQ(OSServiceId_ClearPendingInterrupt, 0x32U);
    CHECK_EQ(OSServiceId_isOsStarted, 0x36U);
    CHECK(OSServiceId_ActivateTask >= 0x40U);

    /* isOsStarted: FALSE inside StartupHook, TRUE afterwards */
    StartupBody = hook_reads_started;
    startedInHook = TRUE;
    setup();
    StartupBody = NULL_PTR;
    CHECK_EQ(startedInHook, FALSE);
    CHECK_EQ(isOsStarted(), TRUE);

    /* GetISRID: INVALID_ISR outside a category 2 ISR, the ISR identifier inside */
    CHECK_EQ(GetISRID(), INVALID_ISR);
    IsrBody = isr_reads_id;
    Host_InIsr = 1U;
    EXTI0_IRQHandler();
    Host_InIsr = 0U;
    CHECK_EQ(isrIdSeen, ISRID_Isr_Cat2);
    CHECK_EQ(GetISRID(), INVALID_ISR);                        /* restored at the ISR exit */

    /* Enable/DisableInterruptSource, ClearPendingInterrupt (SWS 7.14) */
    setup();
    CHECK_EQ(EnableInterruptSource(ISRID_Isr_Cat2, FALSE), E_OS_NOFUNC);   /* enabled by StartOS */
    CHECK_EQ(lastErrorService, OSServiceId_EnableInterruptSource);
    CHECK_EQ(DisableInterruptSource(ISRID_Isr_Cat2), E_OK);
    CHECK_EQ(Host_IrqDisableCount, 1U);
    CHECK_EQ(DisableInterruptSource(ISRID_Isr_Cat2), E_OS_NOFUNC);         /* no nesting */
    CHECK_EQ(ClearPendingInterrupt(ISRID_Isr_Cat2), E_OK);
    CHECK_EQ(Host_IrqClearCount, 1U);
    CHECK_EQ(EnableInterruptSource(ISRID_Isr_Cat2, TRUE), E_OK);
    CHECK_EQ(Host_IrqEnableCount, 1U);
    CHECK_EQ(Host_IrqClearCount, 2U);                         /* ClearPending = TRUE also clears the flag */
    CHECK_EQ(DisableInterruptSource(ISRID_Isr_Cat2), E_OK);
    CHECK_EQ(EnableInterruptSource(ISRID_Isr_Cat2, FALSE), E_OK);
    CHECK_EQ(Host_IrqClearCount, 2U);
    CHECK_EQ(DisableInterruptSource(0x77U), E_OS_ID);
    CHECK_EQ(EnableInterruptSource(ISRID_EXTI1_IRQHandler, FALSE), E_OS_ID);   /* category 1: not valid */
    CHECK_EQ(ClearPendingInterrupt(ISRID_EXTI1_IRQHandler), E_OS_ID);

    /* SWS_Os_00301: alarm action IncrementCounter on a software counter */
    setup();
    CHECK_EQ(SetRelAlarm(AL_INC, 2U, 0U), E_OK);
    Os_IncrementCounter(OS_COUNTER_SYSTEM);
    CHECK_EQ(GetCounterValue(CNT_SW, &cnt), E_OK);
    CHECK_EQ(cnt, 0U);
    Os_IncrementCounter(OS_COUNTER_SYSTEM);
    CHECK_EQ(GetCounterValue(CNT_SW, &cnt), E_OK);
    CHECK_EQ(cnt, 1U);
    CHECK_EQ(IncrementCounter(OS_COUNTER_SYSTEM), E_OS_ID);   /* hardware counter */
    CHECK_EQ(IncrementCounter(0x77U), E_OS_ID);

    /* SWS_Os_00427: a single-shot table may have a final delay of 0 (last offset == duration) */
    setup();
    Body[TASK_HIGH] = mark_h; Body[TASK_LOW] = mark_l;
    CHECK_EQ(StartScheduleTableRel(ST_Z, 1U), E_OK);          /* start 1, EP at 2 and 5 */
    {
        ScheduleTableStatusType s = 0xFFU;
        int i;

        for (i = 0; i < 4; i++) { Os_IncrementCounter(OS_COUNTER_SYSTEM); }
        (void)GetScheduleTableStatus(ST_Z, &s);
        CHECK_EQ(s, SCHEDULETABLE_RUNNING);
        Os_IncrementCounter(OS_COUNTER_SYSTEM);               /* tick 5: last EP and end together */
        (void)GetScheduleTableStatus(ST_Z, &s);
        CHECK_EQ(s, SCHEDULETABLE_STOPPED);
        CHECK(log_is("hl"));
    }

    /* SWS_Os_00412: activation before the events of the same expiry point (the generator orders them) */
    setup();
    Body[TASK_EXT] = ext_waits;
    CHECK_EQ(StartScheduleTableRel(ST_ORD, 1U), E_OK);
    Os_IncrementCounter(OS_COUNTER_SYSTEM);
    Os_IncrementCounter(OS_COUNTER_SYSTEM);
    CHECK(log_is("eE"));
    CHECK_EQ(errorCalls, 0);
}

/* SWS_Os_00299: the interrupt services work before StartOS and after ShutdownOS */
static void test_interrupt_services_outside_os(void)
{
    SchM_Test_Primask = 0U;
    DisableAllInterrupts();
    EnableAllInterrupts();
    SuspendAllInterrupts();
    SuspendAllInterrupts();
    ResumeAllInterrupts();
    ResumeAllInterrupts();
    SuspendOSInterrupts();
    ResumeOSInterrupts();
    CHECK_EQ(SchM_Test_Primask, 0U);
}

static void test_stack_monitoring(void)
{
    setup();
    Body[TASK_LOW]  = low_corrupts_stack;
    Body[TASK_HIGH] = mark_h;
    (void)ActivateTask(TASK_LOW);
    /* the host port returns from shutdown, so LOW also gets checked again when it terminates */
    CHECK(Host_ShutdownCount >= 1U);
    CHECK_EQ(Host_LastShutdownError, E_OS_STACKFAULT);
    CHECK(shutdownCalls >= 1);
    CHECK_EQ(lastErrorStatus, E_OS_STACKFAULT);

    setup();                                                  /* overflow detected at termination */
    Body[TASK_LOW] = low_corrupts_then_ends;
    (void)ActivateTask(TASK_LOW);
    CHECK_EQ(Host_ShutdownCount, 1U);
    CHECK_EQ(Host_LastShutdownError, E_OS_STACKFAULT);
}

int main(void)
{
    RUN(test_interrupt_services_outside_os);            /* before the first StartOS */
    RUN(test_start);
    RUN(test_preemption);
    RUN(test_priority_and_fifo);
    RUN(test_activation_limits);
    RUN(test_invalid_ids_and_levels);
    RUN(test_non_preemptive);
    RUN(test_events);
    RUN(test_event_edge_cases);
    RUN(test_event_from_alarm);
    RUN(test_resources);
    RUN(test_chain_task);
    RUN(test_task_return_without_terminate);
    RUN(test_counters_and_alarms);
    RUN(test_alarm_activation_overrun);
    RUN(test_autostart_modes);
    RUN(test_hooks_and_shutdown);
    RUN(test_interrupt_control);
    RUN(test_isr_context);
    RUN(test_internal_resources);
    RUN(test_isr_objects);
    RUN(test_startup_order_and_macros);
    RUN(test_schedule_tables);
    RUN(test_sc1_services);
    RUN(test_interrupt_services_outside_os);            /* after ShutdownOS */
    RUN(test_stack_monitoring);
    return UT_RESULT();
}
