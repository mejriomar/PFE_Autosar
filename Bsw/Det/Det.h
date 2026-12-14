/**
 * Det.h - Development Error Tracer (v0).
 *
 * Stores the last DET_BUFFER_SIZE reports in a ring buffer and calls an
 * optional hook. No silent failure: every development error is recorded.
 */
#ifndef DET_H
#define DET_H

#include "Std_Types.h"
#include "Det_Cfg.h"

#define DET_MODULE_ID    (15U)
#define DET_INSTANCE_ID  (0U)

typedef struct
{
    uint16 ModuleId;
    uint8  InstanceId;
    uint8  ApiId;
    uint8  ErrorId;
} Det_EntryType;

typedef void (*Det_HookType)(const Det_EntryType *entry);

void           Det_Init(void);
Std_ReturnType Det_ReportError(uint16 ModuleId, uint8 InstanceId,
                               uint8 ApiId, uint8 ErrorId);

/* Diagnostics access (project extension, used by tests and debugger). */
uint8          Det_GetStoredCount(void);      /* entries currently stored  */
uint32         Det_GetTotalCount(void);       /* reports since Det_Init    */
Std_ReturnType Det_GetEntry(uint8 index, Det_EntryType *entry); /* 0 = oldest */
Std_ReturnType Det_GetLastError(Det_EntryType *entry);
void           Det_SetHook(Det_HookType hook);

#endif /* DET_H */
