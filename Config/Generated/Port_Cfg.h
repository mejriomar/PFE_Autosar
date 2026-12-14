/* GENERATED FILE - DO NOT EDIT.
 * Generator : cfggen 0.1.0
 * Source    : config_default.yaml (sha256 11ba58fcf057)
 * Module    : Port
 */
#ifndef PORT_CFG_H
#define PORT_CFG_H

#include "Std_Types.h"

#define PORT_DEV_ERROR_DETECT  (STD_ON)
#define PORT_PIN_COUNT         (2U)

/* Pin identifiers (index in the configured pin table) */
#define PORT_PIN_LED_GREEN  ((Port_PinType)0U)   /* PA5 */
#define PORT_PIN_BTN_USER  ((Port_PinType)1U)   /* PC13 */

#endif /* PORT_CFG_H */
