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

/* API service IDs (SWS_Det_00009 ...) */
#define DET_INIT_ID                (0x00U)
#define DET_REPORTERROR_ID         (0x01U)
#define DET_START_ID               (0x02U)
#define DET_REPORTRUNTIMEERROR_ID  (0x04U)

/* Max. number of registered error / runtime-error hooks (SWS_Det_00181: a list). */
#define DET_MAX_HOOKS              (4U)

typedef struct
{
    uint16 ModuleId;
    uint8  InstanceId;
    uint8  ApiId;
    uint8  ErrorId;
} Det_EntryType;

/* v0: Det has no post-build parameter, the configuration structure is empty. */
typedef struct { uint8 reserved; } Det_ConfigType;

/* Project hook (diagnostics, receives the stored entry). */
typedef void (*Det_HookType)(const Det_EntryType *entry);

/* SWS hook signature (SWS_Det_00181 / Det_ErrorHook, Det_RuntimeErrorCallout). */
typedef Std_ReturnType (*Det_ErrorHookType)(uint16 ModuleId, uint8 InstanceId,
                                            uint8 ApiId, uint8 ErrorId);

void           Det_Init(const Det_ConfigType *ConfigPtr);   /* NULL_PTR allowed in v0 */
void           Det_Start(void);
Std_ReturnType Det_ReportError(uint16 ModuleId, uint8 InstanceId,
                               uint8 ApiId, uint8 ErrorId);

Std_ReturnType Det_ReportRuntimeError(uint16 ModuleId, uint8 InstanceId,
                                      uint8 ApiId, uint8 ErrorId);
/* Hook registration (SWS: configured by DetErrorHook / DetRuntimeErrorCallout). */
Std_ReturnType Det_AddErrorHook(Det_ErrorHookType hook);
Std_ReturnType Det_AddRuntimeErrorHook(Det_ErrorHookType hook);

/* Diagnostics access (project extension, used by tests and debugger). */
uint8          Det_GetStoredCount(void);      /* entries currently stored  */
uint32         Det_GetTotalCount(void);       /* reports since Det_Init    */
Std_ReturnType Det_GetEntry(uint8 index, Det_EntryType *entry); /* 0 = oldest */
Std_ReturnType Det_GetLastError(Det_EntryType *entry);
void           Det_SetHook(Det_HookType hook);

#endif /* DET_H */
