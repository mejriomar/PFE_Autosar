/**
 * SchM_Port.h - interrupt masking primitives used by SchM.
 *
 * Target : PRIMASK through CMSIS intrinsics.
 * Host   : simulated state (UNIT_TEST), see Test/host/stub.
 */
#ifndef SCHM_PORT_H
#define SCHM_PORT_H

#include "Std_Types.h"

#ifdef UNIT_TEST

extern uint32 SchM_Test_Primask;      /* 1 = interrupts masked */
extern uint32 SchM_Test_MaskCount;    /* number of SchM_Port_DisableIrq calls */

static inline uint32 SchM_Port_DisableIrq(void)
{
    uint32 previous = SchM_Test_Primask;
    SchM_Test_Primask = 1U;
    SchM_Test_MaskCount++;
    return previous;
}

static inline void SchM_Port_RestoreIrq(uint32 state)
{
    SchM_Test_Primask = state;
}

#else /* target */

#include "stm32c5xx.h"

static inline uint32 SchM_Port_DisableIrq(void)
{
    uint32 previous = __get_PRIMASK();
    __disable_irq();
    return previous;
}

static inline void SchM_Port_RestoreIrq(uint32 state)
{
    __set_PRIMASK(state);
}

#endif /* UNIT_TEST */

#endif /* SCHM_PORT_H */
