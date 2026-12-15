/**
 * Os_SchedTbl.c - schedule tables (AUTOSAR OS).
 *
 * A schedule table is a static list of expiry points. Each expiry point has an
 * offset from the start of the table and activates tasks or sets events.
 *
 *   start            EP0          EP1                 end (= duration)
 *     |---------------|------------|---------------------|
 *   offsets:          0 ..         ..        last EP  <  duration  (final delay >= 1)
 *
 * A repeating table restarts at the end of its duration; a single-shot table
 * stops. NextScheduleTable chains a stopped table to a running one: it starts
 * at the end of the duration of the first table.
 *
 * States: STOPPED, NEXT (waiting to be chained), RUNNING. WAITING and
 * RUNNING_AND_SYNCHRONOUS belong to explicit synchronisation, which is not
 * implemented (StartScheduleTableSynchron / SyncScheduleTable are missing).
 *
 * The tables are driven by Os_SchedTbl_Tick(), called after every increment of
 * their counter. An expiry point whose offset is 0 is processed in the same
 * tick as the start of the table it belongs to.
 */
#include "Os.h"
#include "Os_Internal.h"
#include "SchM.h"

#define OS_ST_NONE  ((uint8)0xFFU)

typedef struct
{
    uint8    state;                    /* SCHEDULETABLE_x                           */
    uint8    idx;                      /* next expiry point to process              */
    uint8    next;                     /* table chained by NextScheduleTable        */
    TickType base;                     /* counter value at the start of the cycle   */
    TickType expiry;                   /* counter value of the next event           */
} Os_StStateType;

/* variable, not the macro: with no configured table the comparisons would trigger -Wtype-limits */
static const uint16  Os_StCnt = (uint16)OS_SCHEDTBL_COUNT;
static Os_StStateType Os_St[OS_SCHEDTBL_SLOTS];

/* (a + b) mod (max + 1) for a, b <= max */
static TickType Os_StAddMod(TickType a, TickType b, TickType max)
{
    if (b > (max - a))
    {
        return b - (max - a) - 1U;
    }
    return a + b;
}

static TickType Os_StMax(uint8 t)
{
    return Os_CounterConfig[Os_SchedTblConfig[t].counter].maxAllowed;
}

static TickType Os_StFirstOffset(uint8 t)
{
    return Os_ExpiryPointConfig[Os_SchedTblConfig[t].epFirst].offset;
}

/* Starts a cycle of table t whose start is at counter value base. Call in the critical section. */
static void Os_StBegin(uint8 t, TickType base)
{
    Os_St[t].state  = SCHEDULETABLE_RUNNING;
    Os_St[t].idx    = 0U;
    Os_St[t].next   = OS_ST_NONE;
    Os_St[t].base   = base;
    Os_St[t].expiry = Os_StAddMod(base, Os_StFirstOffset(t), Os_StMax(t));
}

static void Os_StRunActions(const Os_ExpiryPointConfigType *ep)
{
    uint8 i;

    for (i = 0U; i < ep->actCount; i++)
    {
        const Os_EpActionConfigType *a = &Os_EpActionConfig[ep->actFirst + i];
        StatusType st;
        uint8 api;

        if (a->event == 0U)
        {
            api = OSServiceId_ActivateTask;
            st  = Os_ActivateTaskInternal(a->task, api);
        }
        else
        {
            api = OSServiceId_SetEvent;
            st  = Os_SetEventInternal(a->task, a->event, api);
        }
        if (st != E_OK)
        {
            (void)Os_Fail(api, st);            /* ErrorHook + DET, the table keeps running */
        }
    }
}

/* Processes every event of table t that is due at counter value "value". */
static void Os_StProcess(uint8 t, TickType value)
{
    for (;;)
    {
        const Os_ExpiryPointConfigType *ep = NULL_PTR;

        SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
        if ((Os_St[t].state != SCHEDULETABLE_RUNNING) || (Os_St[t].expiry != value))
        {
            SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
            return;
        }
        if (Os_St[t].idx < Os_SchedTblConfig[t].epCount)
        {
            const Os_SchedTblConfigType *c = &Os_SchedTblConfig[t];

            ep = &Os_ExpiryPointConfig[c->epFirst + Os_St[t].idx];
            Os_St[t].idx++;
            if (Os_St[t].idx < c->epCount)
            {
                Os_St[t].expiry = Os_StAddMod(Os_St[t].base,
                                              Os_ExpiryPointConfig[c->epFirst + Os_St[t].idx].offset,
                                              Os_StMax(t));
            }
            else
            {
                Os_St[t].expiry = Os_StAddMod(Os_St[t].base, c->duration, Os_StMax(t));
            }
        }
        else
        {
            /* end of the duration: chain the next table, repeat, or stop */
            uint8 chained = Os_St[t].next;

            if (chained != OS_ST_NONE)
            {
                Os_St[t].state = SCHEDULETABLE_STOPPED;
                Os_St[t].next  = OS_ST_NONE;
                Os_StBegin(chained, value);
                t = chained;
            }
            else if (Os_SchedTblConfig[t].repeating == TRUE)
            {
                Os_StBegin(t, value);
            }
            else
            {
                Os_St[t].state = SCHEDULETABLE_STOPPED;
            }
        }
        SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();

        if (ep != NULL_PTR)
        {
            Os_StRunActions(ep);
        }
    }
}

void Os_SchedTbl_Init(void)
{
    uint8 i;

    for (i = 0U; i < Os_StCnt; i++)
    {
        Os_St[i].state  = SCHEDULETABLE_STOPPED;
        Os_St[i].idx    = 0U;
        Os_St[i].next   = OS_ST_NONE;
        Os_St[i].base   = 0U;
        Os_St[i].expiry = 0U;
    }
}

void Os_SchedTbl_Autostart(AppModeType mode)
{
    uint8 i;

    for (i = 0U; i < Os_StCnt; i++)
    {
        const Os_SchedTblConfigType *c = &Os_SchedTblConfig[i];

        if ((c->autostart == OS_AUTOSTART_NONE) || ((c->appModeMask & (1UL << mode)) == 0U))
        {
            continue;
        }
        if (c->autostart == OS_AUTOSTART_RELATIVE)
        {
            (void)StartScheduleTableRel(i, c->autostartStart);
        }
        else
        {
            (void)StartScheduleTableAbs(i, c->autostartStart);
        }
    }
}

void Os_SchedTbl_Tick(CounterType counter, TickType value)
{
    uint8 i;

    for (i = 0U; i < Os_StCnt; i++)
    {
        if (Os_SchedTblConfig[i].counter == counter)
        {
            Os_StProcess(i, value);
        }
    }
}

/* -------------------------------------------------------------------- API */
StatusType StartScheduleTableRel(ScheduleTableType ScheduleTableID, TickType Offset)
{
    StatusType status = E_OK;

    OS_ARGS(ScheduleTableID, Offset, 0);
    if (ScheduleTableID >= Os_StCnt)
    {
        return Os_Fail(OSServiceId_StartScheduleTableRel, E_OS_ID);
    }
    if ((Offset == 0U) ||
        (Offset > (Os_StMax(ScheduleTableID) - Os_StFirstOffset(ScheduleTableID))))
    {
        return Os_Fail(OSServiceId_StartScheduleTableRel, E_OS_VALUE);
    }
    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    if (Os_St[ScheduleTableID].state != SCHEDULETABLE_STOPPED)
    {
        status = E_OS_STATE;
    }
    else
    {
        TickType now = Os_Counter_Value(Os_SchedTblConfig[ScheduleTableID].counter);

        Os_StBegin(ScheduleTableID, Os_StAddMod(now, Offset, Os_StMax(ScheduleTableID)));
    }
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
    return (status == E_OK) ? E_OK : Os_Fail(OSServiceId_StartScheduleTableRel, status);
}

StatusType StartScheduleTableAbs(ScheduleTableType ScheduleTableID, TickType Start)
{
    StatusType status = E_OK;

    OS_ARGS(ScheduleTableID, Start, 0);
    if (ScheduleTableID >= Os_StCnt)
    {
        return Os_Fail(OSServiceId_StartScheduleTableAbs, E_OS_ID);
    }
    if (Start > Os_StMax(ScheduleTableID))
    {
        return Os_Fail(OSServiceId_StartScheduleTableAbs, E_OS_VALUE);
    }
    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    if (Os_St[ScheduleTableID].state != SCHEDULETABLE_STOPPED)
    {
        status = E_OS_STATE;
    }
    else
    {
        Os_StBegin(ScheduleTableID, Start);
    }
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
    return (status == E_OK) ? E_OK : Os_Fail(OSServiceId_StartScheduleTableAbs, status);
}

StatusType StopScheduleTable(ScheduleTableType ScheduleTableID)
{
    StatusType status = E_OK;
    uint8 i;

    OS_ARGS(ScheduleTableID, 0, 0);
    if (ScheduleTableID >= Os_StCnt)
    {
        return Os_Fail(OSServiceId_StopScheduleTable, E_OS_ID);
    }
    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    if (Os_St[ScheduleTableID].state == SCHEDULETABLE_STOPPED)
    {
        status = E_OS_NOFUNC;
    }
    else
    {
        if (Os_St[ScheduleTableID].state == SCHEDULETABLE_NEXT)
        {
            for (i = 0U; i < Os_StCnt; i++)      /* the table that chained it forgets it */
            {
                if (Os_St[i].next == ScheduleTableID)
                {
                    Os_St[i].next = OS_ST_NONE;
                }
            }
        }
        else if (Os_St[ScheduleTableID].next != OS_ST_NONE)
        {
            Os_St[Os_St[ScheduleTableID].next].state = SCHEDULETABLE_STOPPED;
            Os_St[ScheduleTableID].next = OS_ST_NONE;
        }
        else
        {
            /* running table without successor */
        }
        Os_St[ScheduleTableID].state = SCHEDULETABLE_STOPPED;
    }
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
    return (status == E_OK) ? E_OK : Os_Fail(OSServiceId_StopScheduleTable, status);
}

StatusType NextScheduleTable(ScheduleTableType ScheduleTableID_From, ScheduleTableType ScheduleTableID_To)
{
    StatusType status = E_OK;

    OS_ARGS(ScheduleTableID_From, ScheduleTableID_To, 0);
    if ((ScheduleTableID_From >= Os_StCnt) || (ScheduleTableID_To >= Os_StCnt) ||
        (Os_SchedTblConfig[ScheduleTableID_From].counter != Os_SchedTblConfig[ScheduleTableID_To].counter))
    {
        return Os_Fail(OSServiceId_NextScheduleTable, E_OS_ID);
    }
    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    if (Os_St[ScheduleTableID_From].state != SCHEDULETABLE_RUNNING)
    {
        status = E_OS_NOFUNC;                    /* the first table is not running */
    }
    else if (Os_St[ScheduleTableID_To].state != SCHEDULETABLE_STOPPED)
    {
        status = E_OS_STATE;                     /* the second table is already started or chained */
    }
    else
    {
        if (Os_St[ScheduleTableID_From].next != OS_ST_NONE)
        {
            Os_St[Os_St[ScheduleTableID_From].next].state = SCHEDULETABLE_STOPPED;   /* replaced */
        }
        Os_St[ScheduleTableID_From].next = ScheduleTableID_To;
        Os_St[ScheduleTableID_To].state  = SCHEDULETABLE_NEXT;
    }
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
    return (status == E_OK) ? E_OK : Os_Fail(OSServiceId_NextScheduleTable, status);
}

StatusType GetScheduleTableStatus(ScheduleTableType ScheduleTableID, ScheduleTableStatusRefType ScheduleStatus)
{
    OS_ARGS(ScheduleTableID, ScheduleStatus, 0);
    if (ScheduleTableID >= Os_StCnt)
    {
        return Os_Fail(OSServiceId_GetScheduleTableStatus, E_OS_ID);
    }
    if (ScheduleStatus == NULL_PTR)
    {
        return Os_Error(OSServiceId_GetScheduleTableStatus, E_OS_ILLEGAL_ADDRESS, OS_E_POINTER);
    }
    SchM_Enter_Os_OS_EXCLUSIVE_AREA_0();
    *ScheduleStatus = Os_St[ScheduleTableID].state;
    SchM_Exit_Os_OS_EXCLUSIVE_AREA_0();
    return E_OK;
}
