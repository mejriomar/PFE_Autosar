/**
 * EcuM.h - ECU State Manager (v0): start-up orchestration.
 *
 * EcuM decides WHEN to initialise Mcu, Port, the OS and Dio; it never touches
 * registers. v0 states: STARTUP -> RUN (SLEEP/SHUTDOWN are extensions).
 *
 *   main():  EcuM_Init()  -> Det, Mcu (clock), Port           (pre-OS)
 *            StartOS()    -> StartupHook activates OS_TASK_INIT
 *   OsTask_Init: EcuM_StartupTwo() -> Dio, then state RUN      (post-OS)
 */
#ifndef ECUM_H
#define ECUM_H

#include "Std_Types.h"

#define ECUM_MODULE_ID    (10U)
#define ECUM_INSTANCE_ID  (0U)

#define ECUM_INIT_ID         (0x01U)
#define ECUM_STARTUPTWO_ID   (0x1AU)
#define ECUM_SETSTATE_ID     (0x2BU)

#define ECUM_E_INIT_FAILED   (0xA0U)   /* project: clock / MCAL init failed */
#define ECUM_E_BAD_STATE     (0xA1U)   /* project: invalid state transition */

typedef enum
{
    ECUM_STATE_OFF = 0,        /* before EcuM_Init                    */
    ECUM_STATE_STARTUP,        /* pre-OS and post-OS initialisation   */
    ECUM_STATE_RUN,            /* BSW and MCAL consistent             */
    ECUM_STATE_ERROR           /* init failed: safe state, no OS      */
} EcuM_StateType;

Std_ReturnType EcuM_Init(void);
void           EcuM_StartupTwo(void);
EcuM_StateType EcuM_GetState(void);

#endif /* ECUM_H */
