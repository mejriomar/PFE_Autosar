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
#define ECUM_MAINFUNCTION_ID (0x18U)
#define ECUM_SETSTATE_ID     (0x2BU)
#define ECUM_ERRORHOOK_ID    (0x30U)

#define ECUM_E_INIT_FAILED   (0xA0U)   /* project: clock / MCAL init failed */
/* SWS_EcuM_04032 names; values are assigned by the implementation (SWS) -> project values */
#define ECUM_E_UNINIT                  (0x20U)
#define ECUM_E_INVALID_PAR             (0x21U)
#define ECUM_E_STATE_PAR_OUT_OF_RANGE  (0x22U)
#define ECUM_E_BAD_STATE     (0xA1U)   /* project: invalid state transition */

/* Values of the SWS EcuM_StateType (Flex): STARTUP 0x10, RUN 0x32, POST_RUN 0x33,
 * SHUTDOWN 0x40, SLEEP 0x50. OFF and ERROR are project states. */
typedef enum
{
    ECUM_STATE_OFF      = 0x00,   /* before EcuM_Init                    */
    ECUM_STATE_STARTUP  = 0x10,   /* pre-OS and post-OS initialisation   */
    ECUM_STATE_RUN      = 0x32,   /* BSW and MCAL consistent             */
    ECUM_STATE_POST_RUN = 0x33,
    ECUM_STATE_SHUTDOWN = 0x40,
    ECUM_STATE_SLEEP    = 0x50,
    ECUM_STATE_ERROR    = 0xF0    /* project: init failed, safe state, no OS */
} EcuM_StateType;

/* Deviation: the SWS declares void EcuM_Init(void) and never returns (it calls StartOS);
 * v0 returns the init status and main() starts the OS. */
Std_ReturnType EcuM_Init(void);
void           EcuM_StartupTwo(void);
EcuM_StateType EcuM_GetState(void);
void           EcuM_SetState(EcuM_StateType State);     /* SWS_EcuM_04122, called by BswM */
void           EcuM_MainFunction(void);                  /* SWS_EcuM_02837 */
void           EcuM_ErrorHook(uint16 reason);            /* SWS_EcuM_02904: fatal error */

#endif /* ECUM_H */
