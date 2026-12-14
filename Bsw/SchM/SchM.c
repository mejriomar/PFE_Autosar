/**
 * SchM.c - nestable critical section based on interrupt masking.
 */
#include "SchM.h"
#include "SchM_Port.h"

static uint8  SchM_Nesting;
static uint32 SchM_SavedState;

void SchM_EnterCritical(void)
{
    uint32 previous = SchM_Port_DisableIrq();

    if (SchM_Nesting == 0U)
    {
        SchM_SavedState = previous;
    }
    if (SchM_Nesting < 0xFFU)
    {
        SchM_Nesting++;
    }
}

void SchM_ExitCritical(void)
{
    if (SchM_Nesting == 0U)
    {
        return; /* unbalanced exit: ignored (SchM must not call DET) */
    }

    SchM_Nesting--;
    if (SchM_Nesting == 0U)
    {
        SchM_Port_RestoreIrq(SchM_SavedState);
    }
}
