/* GENERATED FILE - DO NOT EDIT.
 * Generator : cfggen 0.1.0
 * Source    : config_default.yaml (sha256 11ba58fcf057)
 * Module    : Dio
 */
#ifndef DIO_CFG_H
#define DIO_CFG_H

#include "Std_Types.h"

#define DIO_DEV_ERROR_DETECT  (STD_ON)
#define DIO_CHANNEL_COUNT     (2U)

/* Channel identifiers */
#define DIO_LED_GREEN  ((Dio_ChannelType)0U)   /* LED_GREEN = PA5 */
#define DIO_BTN_USER  ((Dio_ChannelType)1U)   /* BTN_USER = PC13 */

#endif /* DIO_CFG_H */
