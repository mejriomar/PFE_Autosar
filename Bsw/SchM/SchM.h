/**
 * SchM.h - Basic Software Scheduler, critical sections (v0).
 *
 * Each module declares named exclusive areas. In v0 every area maps to one
 * nestable global critical section (PRIMASK). The mapping is centralised in
 * this header so a module never knows how it is protected.
 *
 * Rules: keep sections very short, never call a blocking function inside.
 * SchM does not call DET (DET itself uses SchM).
 */
#ifndef SCHM_H
#define SCHM_H

#include "Std_Types.h"

void SchM_EnterCritical(void);
void SchM_ExitCritical(void);

/* Exclusive areas (module_AREA name), all mapped to the global section. */
#define SchM_Enter_Det_DET_EXCLUSIVE_AREA_0()    SchM_EnterCritical()
#define SchM_Exit_Det_DET_EXCLUSIVE_AREA_0()     SchM_ExitCritical()

#define SchM_Enter_Dio_DIO_EXCLUSIVE_AREA_0()    SchM_EnterCritical()
#define SchM_Exit_Dio_DIO_EXCLUSIVE_AREA_0()     SchM_ExitCritical()

#define SchM_Enter_Port_PORT_EXCLUSIVE_AREA_0()  SchM_EnterCritical()
#define SchM_Exit_Port_PORT_EXCLUSIVE_AREA_0()   SchM_ExitCritical()

#define SchM_Enter_Os_OS_EXCLUSIVE_AREA_0()      SchM_EnterCritical()
#define SchM_Exit_Os_OS_EXCLUSIVE_AREA_0()       SchM_ExitCritical()

#endif /* SCHM_H */
