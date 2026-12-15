/**
 * Os_Alarm.c - counters and alarms (schedule tables: Os_SchedTbl.c).
 *
 * Counters count 0..maxAllowed and wrap to 0. All arithmetic is done modulo
 * (maxAllowed + 1) without overflow, including for a full 32-bit counter.
 * An alarm expires when the counter value becomes equal to its expiry value
 * on an increment, so expiry is safe across wrap-around.
 * Alarm actions run outside the kernel critical section; callbacks run in the
 * context that increments the counter (the tick ISR for the system counter).
 */
#include "Os.h"
#include "Os_Internal.h"
#include "Det.h"
#include "SchM.h"

typedef struct
{
    boolean  active;
    TickType expiry;
    TickType cycle;
} Os_AlarmStateType;

static TickType          Os_CounterValue[OS_COUNTER_COUNT];
/* a variable (not the macro): with zero configured alarms the comparisons would trigger -Wtype-limits */
static const uint16 Os_AlarmCnt = (uint16)OS_ALARM_COUNT;
static Os_AlarmStateType Os_AlarmState[OS_ALARM_SLOTS];

/* (a + b) mod (max + 1) for a, b <= max */
static TickType Os_AddMod(TickType a, TickType b, TickType max)
{
    if (b > (max - a))
    {
        return b - (max - a) - 1U;
    }
    return a + b;
}

/* (a - b) mod (max + 1) for a, b <= max */
static TickType Os_SubMod(TickType a, TickType b, TickType max)
{
    if (a >= b)
    {
        return a - b;
    }
    return max - (b - a) + 1U;
}

static StatusType Os_ArmAlarm(AlarmType id, TickType expiry, TickType cycle)
{
    StatusType status = E_OK;

    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    if (Os_AlarmState[id].active == TRUE)
    {
        status = E_OS_STATE;
    }
    else
    {
        Os_AlarmState[id].expiry = expiry;
        Os_AlarmState[id].cycle  = cycle;
        Os_AlarmState[id].active = TRUE;
    }
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
    return status;
}

static boolean Os_CycleValid(AlarmType id, TickType cycle)
{
    const Os_CounterConfigType *c = &Os_CounterConfig[Os_AlarmConfig[id].counter];

    if (cycle == 0U)
    {
        return TRUE;
    }
    return ((cycle >= c->minCycle) && (cycle <= c->maxAllowed)) ? TRUE : FALSE;
}

void Os_Alarm_Init(void)
{
    uint8 i;

    for (i = 0U; i < OS_COUNTER_COUNT; i++)
    {
        Os_CounterValue[i] = 0U;
    }
    for (i = 0U; i < Os_AlarmCnt; i++)
    {
        Os_AlarmState[i].active = FALSE;
        Os_AlarmState[i].expiry = 0U;
        Os_AlarmState[i].cycle  = 0U;
    }
}

void Os_Alarm_Autostart(AppModeType mode)
{
    uint8 i;

    for (i = 0U; i < Os_AlarmCnt; i++)
    {
        const Os_AlarmConfigType *a = &Os_AlarmConfig[i];

        if ((a->autostart == OS_AUTOSTART_NONE) || ((a->appModeMask & (1UL << mode)) == 0U))
        {
            continue;
        }
        if (a->autostart == OS_AUTOSTART_RELATIVE)
        {
            (void)SetRelAlarm(i, a->offset, a->cycle);
        }
        else
        {
            (void)SetAbsAlarm(i, a->offset, a->cycle);
        }
    }
}

TickType Os_Counter_Value(CounterType counter)
{
    TickType value;

    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    value = Os_CounterValue[counter];
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
    return value;
}

void Os_IncrementCounter(CounterType counter)
{
    uint8    i;
    TickType value;
    boolean  fire;
    const Os_CounterConfigType *c;

    if (counter >= OS_COUNTER_COUNT)
    {
        return;
    }
    c = &Os_CounterConfig[counter];

    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    value = (Os_CounterValue[counter] == c->maxAllowed) ? 0U : (Os_CounterValue[counter] + 1U);
    Os_CounterValue[counter] = value;
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();

    for (i = 0U; i < Os_AlarmCnt; i++)
    {
        const Os_AlarmConfigType *a = &Os_AlarmConfig[i];

        if (a->counter != counter)
        {
            continue;
        }
        fire = FALSE;
        SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
        if ((Os_AlarmState[i].active == TRUE) && (Os_AlarmState[i].expiry == value))
        {
            fire = TRUE;
            if (Os_AlarmState[i].cycle > 0U)
            {
                Os_AlarmState[i].expiry = Os_AddMod(value, Os_AlarmState[i].cycle, c->maxAllowed);
            }
            else
            {
                Os_AlarmState[i].active = FALSE;
            }
        }
        SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();

        if (fire == TRUE)
        {
            StatusType st = E_OK;
            uint8 api = OSServiceId_ActivateTask;

            if (a->action == OS_ACTION_ACTIVATETASK)
            {
                st = Os_ActivateTaskInternal(a->task, api);
            }
            else if (a->action == OS_ACTION_SETEVENT)
            {
                api = OSServiceId_SetEvent;
                st  = Os_SetEventInternal(a->task, a->event, api);
            }
            else if (a->action == OS_ACTION_INCREMENT)
            {
                Os_IncrementCounter(a->target);   /* SWS_Os_00301: alarm action IncrementCounter */
            }
            else
            {
                a->callback();
            }
            if (st != E_OK)
            {
                (void)Os_Fail(api, st);        /* ErrorHook + DET, alarm keeps running */
            }
        }
    }
    Os_SchedTbl_Tick(counter, value);
    Os_RequestReschedule();
}

StatusType IncrementCounter(CounterType CounterID)
{
    if ((CounterID >= OS_COUNTER_COUNT) || (Os_CounterConfig[CounterID].hardware == TRUE))
    {
        return Os_Fail(OSServiceId_IncrementCounter, E_OS_ID);
    }
    Os_IncrementCounter(CounterID);
    return E_OK;
}

StatusType GetCounterValue(CounterType CounterID, TickRefType Value)
{
    if (CounterID >= OS_COUNTER_COUNT)
    {
        return Os_Fail(OSServiceId_GetCounterValue, E_OS_ID);
    }
    if (Value == NULL_PTR)
    {
        return Os_Error(OSServiceId_GetCounterValue, E_OS_ILLEGAL_ADDRESS, OS_E_POINTER);
    }
    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    *Value = Os_CounterValue[CounterID];
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
    return E_OK;
}

StatusType GetElapsedValue(CounterType CounterID, TickRefType Value, TickRefType ElapsedValue)
{
    TickType now;
    TickType max;

    if (CounterID >= OS_COUNTER_COUNT)
    {
        return Os_Fail(OSServiceId_GetElapsedValue, E_OS_ID);
    }
    if ((Value == NULL_PTR) || (ElapsedValue == NULL_PTR))
    {
        return Os_Error(OSServiceId_GetElapsedValue, E_OS_ILLEGAL_ADDRESS, OS_E_POINTER);
    }
    max = Os_CounterConfig[CounterID].maxAllowed;
    if (*Value > max)
    {
        return Os_Fail(OSServiceId_GetElapsedValue, E_OS_VALUE);
    }
    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    now = Os_CounterValue[CounterID];
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
    *ElapsedValue = Os_SubMod(now, *Value, max);
    *Value        = now;
    return E_OK;
}

StatusType GetAlarmBase(AlarmType AlarmID, AlarmBaseRefType Info)
{
    OS_ARGS(AlarmID, Info, 0);
    const Os_CounterConfigType *c;

    if (AlarmID >= Os_AlarmCnt)
    {
        return Os_Fail(OSServiceId_GetAlarmBase, E_OS_ID);
    }
    if (Info == NULL_PTR)
    {
        return Os_Error(OSServiceId_GetAlarmBase, E_OS_ILLEGAL_ADDRESS, OS_E_POINTER);
    }
    c = &Os_CounterConfig[Os_AlarmConfig[AlarmID].counter];
    Info->maxallowedvalue = c->maxAllowed;
    Info->ticksperbase    = c->ticksPerBase;
    Info->mincycle        = c->minCycle;
    return E_OK;
}

StatusType GetAlarm(AlarmType AlarmID, TickRefType Tick)
{
    OS_ARGS(AlarmID, Tick, 0);
    StatusType status = E_OK;
    const Os_CounterConfigType *c;

    if (AlarmID >= Os_AlarmCnt)
    {
        return Os_Fail(OSServiceId_GetAlarm, E_OS_ID);
    }
    if (Tick == NULL_PTR)
    {
        return Os_Error(OSServiceId_GetAlarm, E_OS_ILLEGAL_ADDRESS, OS_E_POINTER);
    }
    c = &Os_CounterConfig[Os_AlarmConfig[AlarmID].counter];

    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    if (Os_AlarmState[AlarmID].active == FALSE)
    {
        status = E_OS_NOFUNC;
    }
    else
    {
        *Tick = Os_SubMod(Os_AlarmState[AlarmID].expiry,
                          Os_CounterValue[Os_AlarmConfig[AlarmID].counter], c->maxAllowed);
    }
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();

    return (status == E_OK) ? E_OK : Os_Fail(OSServiceId_GetAlarm, status);
}

StatusType SetRelAlarm(AlarmType AlarmID, TickType Increment, TickType Cycle)
{
    OS_ARGS(AlarmID, Increment, Cycle);
    StatusType status;
    const Os_CounterConfigType *c;
    TickType now;

    if (AlarmID >= Os_AlarmCnt)
    {
        return Os_Fail(OSServiceId_SetRelAlarm, E_OS_ID);
    }
    c = &Os_CounterConfig[Os_AlarmConfig[AlarmID].counter];
    if ((Increment == 0U) || (Increment > c->maxAllowed) || (Os_CycleValid(AlarmID, Cycle) == FALSE))
    {
        return Os_Fail(OSServiceId_SetRelAlarm, E_OS_VALUE);
    }
    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    now = Os_CounterValue[Os_AlarmConfig[AlarmID].counter];
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();

    status = Os_ArmAlarm(AlarmID, Os_AddMod(now, Increment, c->maxAllowed), Cycle);
    return (status == E_OK) ? E_OK : Os_Fail(OSServiceId_SetRelAlarm, status);
}

StatusType SetAbsAlarm(AlarmType AlarmID, TickType Start, TickType Cycle)
{
    OS_ARGS(AlarmID, Start, Cycle);
    StatusType status;
    const Os_CounterConfigType *c;

    if (AlarmID >= Os_AlarmCnt)
    {
        return Os_Fail(OSServiceId_SetAbsAlarm, E_OS_ID);
    }
    c = &Os_CounterConfig[Os_AlarmConfig[AlarmID].counter];
    if ((Start > c->maxAllowed) || (Os_CycleValid(AlarmID, Cycle) == FALSE))
    {
        return Os_Fail(OSServiceId_SetAbsAlarm, E_OS_VALUE);
    }
    status = Os_ArmAlarm(AlarmID, Start, Cycle);
    return (status == E_OK) ? E_OK : Os_Fail(OSServiceId_SetAbsAlarm, status);
}

StatusType CancelAlarm(AlarmType AlarmID)
{
    OS_ARGS(AlarmID, 0, 0);
    StatusType status = E_OK;

    if (AlarmID >= Os_AlarmCnt)
    {
        return Os_Fail(OSServiceId_CancelAlarm, E_OS_ID);
    }
    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    if (Os_AlarmState[AlarmID].active == TRUE)
    {
        Os_AlarmState[AlarmID].active = FALSE;
    }
    else
    {
        status = E_OS_NOFUNC;
    }
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
    return (status == E_OK) ? E_OK : Os_Fail(OSServiceId_CancelAlarm, status);
}
