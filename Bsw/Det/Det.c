/**
 * Det.c - Development Error Tracer (v0).
 *
 * Every report (development error or runtime error) is stored in the ring buffer, then the
 * registered hooks are called. A hook that reports an error itself does not trigger the
 * hooks again (recursion guard); the report is still stored.
 */
#include "Det.h"
#include "SchM.h"

static Det_EntryType Det_Buffer[DET_BUFFER_SIZE];
static uint8         Det_Head;     /* next write position */
static uint8         Det_Stored;   /* valid entries       */
static uint32        Det_Total;
static Det_HookType  Det_Hook;
static Det_ErrorHookType Det_ErrHooks[DET_MAX_HOOKS];
static Det_ErrorHookType Det_RtHooks[DET_MAX_HOOKS];
static uint8         Det_InHook;   /* recursion guard */
static boolean       Det_Started;

void Det_Init(const Det_ConfigType *ConfigPtr)
{
    (void)ConfigPtr;               /* no post-build parameter in v0 */
    SchM_Enter_Det_DET_EXCLUSIVE_AREA_0();
    Det_Head    = 0U;
    Det_Stored  = 0U;
    Det_Total   = 0U;
    Det_InHook  = 0U;
    Det_Started = FALSE;
    SchM_Exit_Det_DET_EXCLUSIVE_AREA_0();
}

/* SWS_Det_00208: reports are accepted before Det_Start (they are stored) ; v0 keeps the flag
 * for the runtime-error / hook distinction of later subjects. */
void Det_Start(void)
{
    Det_Started = TRUE;
}

static Std_ReturnType Det_Store(uint16 ModuleId, uint8 InstanceId, uint8 ApiId, uint8 ErrorId,
                                const Det_ErrorHookType *list, Std_ReturnType *ret)
{
    Det_EntryType e;
    Det_HookType  hook;
    uint8         i;
    uint8         nested;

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
    hook   = Det_Hook;
    nested = Det_InHook;
    Det_InHook = 1U;
    SchM_Exit_Det_DET_EXCLUSIVE_AREA_0();

    *ret = E_OK;
    if (nested == 0U)
    {
        if (hook != 0)
        {
            hook(&e);
        }
        for (i = 0U; i < DET_MAX_HOOKS; i++)
        {
            if (list[i] != 0)
            {
                *ret = list[i](ModuleId, InstanceId, ApiId, ErrorId);
            }
        }
        Det_InHook = 0U;
    }
    return E_OK;
}

Std_ReturnType Det_ReportError(uint16 ModuleId, uint8 InstanceId,
                               uint8 ApiId, uint8 ErrorId)
{
    Std_ReturnType ret;

    (void)Det_Store(ModuleId, InstanceId, ApiId, ErrorId, Det_ErrHooks, &ret);
    return E_OK;                   /* SWS_Det_00013: always E_OK */
}

/* SWS_Det_00500: the return value is the one of the last runtime-error callout. */
Std_ReturnType Det_ReportRuntimeError(uint16 ModuleId, uint8 InstanceId,
                                      uint8 ApiId, uint8 ErrorId)
{
    Std_ReturnType ret;

    (void)Det_Store(ModuleId, InstanceId, ApiId, ErrorId, Det_RtHooks, &ret);
    return ret;
}

static Std_ReturnType Det_AddToList(Det_ErrorHookType *list, Det_ErrorHookType hook)
{
    uint8 i;
    Std_ReturnType r = E_NOT_OK;

    if (hook == 0)
    {
        return E_NOT_OK;
    }
    SchM_Enter_Det_DET_EXCLUSIVE_AREA_0();
    for (i = 0U; i < DET_MAX_HOOKS; i++)
    {
        if (list[i] == 0)
        {
            list[i] = hook;
            r = E_OK;
            break;
        }
    }
    SchM_Exit_Det_DET_EXCLUSIVE_AREA_0();
    return r;
}

Std_ReturnType Det_AddErrorHook(Det_ErrorHookType hook)
{
    return Det_AddToList(Det_ErrHooks, hook);
}

Std_ReturnType Det_AddRuntimeErrorHook(Det_ErrorHookType hook)
{
    return Det_AddToList(Det_RtHooks, hook);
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
