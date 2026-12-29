/**
 * Port.h - Port driver (v0): pin mode, type, pull, alternate function.
 *
 * Public API, free of any STM32 register type. Pin identifiers
 * (PORT_PIN_<name>) are generated in Port_Cfg.h; Port_PinType is the index
 * into the configured pin table.
 *
 * Identifiers follow AUTOSAR numbering as far as known; to be confirmed
 * against the AUTOSAR SWS Port Driver.
 */
#ifndef PORT_H
#define PORT_H

#include "Std_Types.h"

#define PORT_MODULE_ID    (124U)
#define PORT_INSTANCE_ID  (0U)

#define PORT_INIT_ID                (0x00U)
#define PORT_SETPINDIRECTION_ID     (0x01U)
#define PORT_REFRESHPORTDIRECTION_ID (0x02U)
#define PORT_SETPINMODE_ID          (0x04U)

#define PORT_E_PARAM_PIN              (0x0AU)
#define PORT_E_DIRECTION_UNCHANGEABLE (0x0BU)
#define PORT_E_INIT_FAILED            (0x0CU)   /* SWS name */
#define PORT_E_PARAM_CONFIG           PORT_E_INIT_FAILED /* legacy alias */
#define PORT_E_PARAM_INVALID_MODE     (0x0DU)
#define PORT_E_MODE_UNCHANGEABLE      (0x0EU)
#define PORT_E_PARAM_INVALID_DIRECTION (0x11U)
#define PORT_E_UNINIT                 (0x0FU)
#define PORT_E_PARAM_POINTER          (0x10U)

typedef uint8 Port_PinType;

/* Port_PinModeType: alternate function number 0..15 (v0: AF index; GPIO/ANALOG not selectable) */
typedef uint8 Port_PinModeType;

typedef enum
{
    PORT_PIN_IN  = 0,
    PORT_PIN_OUT = 1
} Port_PinDirectionType;

typedef struct Port_ConfigStruct Port_ConfigType;

#include "Port_Cfg.h"

extern const Port_ConfigType Port_Config;

void Port_Init(const Port_ConfigType *ConfigPtr);
void Port_SetPinDirection(Port_PinType Pin, Port_PinDirectionType Direction);
void Port_RefreshPortDirection(void);
void Port_SetPinMode(Port_PinType Pin, Port_PinModeType Mode);

#endif /* PORT_H */
