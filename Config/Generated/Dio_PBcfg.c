/* GENERATED FILE - DO NOT EDIT.
 * Generator : cfggen 0.1.0
 * Source    : config_default.yaml (sha256 11ba58fcf057)
 * Module    : Dio
 */
#include "Dio.h"
#include "Dio_Types.h"

static const Dio_ChannelConfigType Dio_Channels[DIO_CHANNEL_COUNT] =
{
    { GPIOA, 5U },   /* DIO_LED_GREEN = PA5 */
    { GPIOC, 13U }   /* DIO_BTN_USER = PC13 */
};

const Dio_ConfigType Dio_Config =
{
    Dio_Channels,
    DIO_CHANNEL_COUNT
};
