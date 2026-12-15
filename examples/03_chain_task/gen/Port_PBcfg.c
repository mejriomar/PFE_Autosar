/* GENERATED FILE - DO NOT EDIT.
 * Generator : cfggen 0.1.0
 * Source    : config.yaml (sha256 f417cf8c5729)
 * Module    : Port
 */
#include "stm32c5xx_ll_bus.h"
#include "Port.h"
#include "Port_Types.h"

static const Port_PinConfigType Port_Pins[PORT_PIN_COUNT] =
{
    /* 0 LED_GREEN (PA5) */
    { GPIOA, 5U, PORT_MODE_OUTPUT, PORT_OTYPE_PUSHPULL, PORT_SPEED_LOW, PORT_PULL_NONE, 0U, STD_LOW, FALSE },
    /* 1 BTN_USER (PC13) */
    { GPIOC, 13U, PORT_MODE_INPUT, PORT_OTYPE_PUSHPULL, PORT_SPEED_LOW, PORT_PULL_NONE, 0U, STD_LOW, FALSE }
};

const Port_ConfigType Port_Config =
{
    Port_Pins,
    PORT_PIN_COUNT,
    LL_AHB2_GRP1_PERIPH_GPIOA | LL_AHB2_GRP1_PERIPH_GPIOC   /* GPIO clocks for ports: A, C */
};
