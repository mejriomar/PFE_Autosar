/**
 * Det.c - Development Error Tracer (v0).
 */
#include "Det.h"
#include "SchM.h"

static Det_EntryType Det_Buffer[DET_BUFFER_SIZE];
static uint8         Det_Head;     /* next write position */
static uint8         Det_Stored;   /* valid entries       */
static uint32        Det_Total;
static Det_HookType  Det_Hook;

void Det_Init(void)
{
    SchM_Enter_Det_DET_EXCLUSIVE_AREA_0();
    Det_Head   = 0U;
    Det_Stored = 0U;
    Det_Total  = 0U;
    SchM_Exit_Det_DET_EXCLUSIVE_AREA_0();
}

Std_ReturnType Det_ReportError(uint16 ModuleId, uint8 InstanceId,
                               uint8 ApiId, uint8 ErrorId)
{
    Det_EntryType e;
    Det_HookType  hook;

    e.ModuleId   = ModuleId;
    e.InstanceId = InstanceId;
    e.ApiId      = ApiId;
    e.ErrorId    = ErrorId;

    SchM_Enter_Det_DET_EXCLUSIVE_AREA_0();
    Det_Buffer[Det_Head] = e;
    Det_Head = (uint8)((uint32)(Det_Head + 1U) % (uint32)DET_BUFFER_SIZE);
    if (Det_Stored < (uint8)DET_BUFFER_SIZE)
    {
        Det_Stored++;
    }
    Det_Total++;
    hook = Det_Hook;
    SchM_Exit_Det_DET_EXCLUSIVE_AREA_0();

    if (hook != 0)
    {
        hook(&e);
    }
    return E_OK;
}

uint8 Det_GetStoredCount(void)
{
    return Det_Stored;
}

uint32 Det_GetTotalCount(void)
{
    return Det_Total;
}

Std_ReturnType Det_GetEntry(uint8 index, Det_EntryType *entry)
{
    uint32 pos;

    if ((entry == NULL_PTR) || (index >= Det_Stored))
    {
        return E_NOT_OK;
    }

    SchM_Enter_Det_DET_EXCLUSIVE_AREA_0();
    pos = ((uint32)Det_Head + (uint32)DET_BUFFER_SIZE - (uint32)Det_Stored + (uint32)index)
          % (uint32)DET_BUFFER_SIZE;
    *entry = Det_Buffer[pos];
    SchM_Exit_Det_DET_EXCLUSIVE_AREA_0();
    return E_OK;
}

Std_ReturnType Det_GetLastError(Det_EntryType *entry)
{
    if (Det_Stored == 0U)
    {
        return E_NOT_OK;
    }
    return Det_GetEntry((uint8)(Det_Stored - 1U), entry);
}

void Det_SetHook(Det_HookType hook)
{
    Det_Hook = hook;
}
