/**
 * Port.c - Port driver for STM32C5. Register accesses go through ST's LL drivers
 * (stm32c5xx_ll_gpio.h, stm32c5xx_ll_bus.h); no HAL, no direct register access.
 *
 * Note: enabling the GPIO bus clock (LL_AHB2_GRP1_EnableClock) is done here in v0 from the
 * generated mask. In AUTOSAR it belongs to the Mcu driver (clock gating):
 * documented deviation, to be revisited.
 */
#include "Port.h"
#include "Port_Types.h"
#include "Det.h"
#include "SchM.h"
#include "stm32c5xx_ll_gpio.h"
#include "stm32c5xx_ll_bus.h"

#if (PORT_DEV_ERROR_DETECT == STD_ON)
#define PORT_DET(api, err) \
    ((void)Det_ReportError(PORT_MODULE_ID, PORT_INSTANCE_ID, (api), (err)))
#else
#define PORT_DET(api, err) ((void)0)
#endif

static const Port_ConfigType *Port_ConfigPtr;

/* The numeric constants of Port_Types.h are used as is by the LL calls: check it. */
_Static_assert(PORT_MODE_INPUT == LL_GPIO_MODE_INPUT, "mode");
_Static_assert(PORT_MODE_OUTPUT == LL_GPIO_MODE_OUTPUT, "mode");
_Static_assert(PORT_MODE_ALTERNATE == LL_GPIO_MODE_ALTERNATE, "mode");
_Static_assert(PORT_MODE_ANALOG == LL_GPIO_MODE_ANALOG, "mode");
_Static_assert(PORT_OTYPE_PUSHPULL == LL_GPIO_OUTPUT_PUSHPULL, "otype");
_Static_assert(PORT_OTYPE_OPENDRAIN == LL_GPIO_OUTPUT_OPENDRAIN, "otype");
_Static_assert(PORT_SPEED_LOW == LL_GPIO_SPEED_FREQ_LOW, "speed");
_Static_assert(PORT_SPEED_MEDIUM == LL_GPIO_SPEED_FREQ_MEDIUM, "speed");
_Static_assert(PORT_SPEED_HIGH == LL_GPIO_SPEED_FREQ_HIGH, "speed");
_Static_assert(PORT_SPEED_VERYHIGH == LL_GPIO_SPEED_FREQ_VERY_HIGH, "speed");
_Static_assert(PORT_PULL_NONE == LL_GPIO_PULL_NO, "pull");
_Static_assert(PORT_PULL_UP == LL_GPIO_PULL_UP, "pull");
_Static_assert(PORT_PULL_DOWN == LL_GPIO_PULL_DOWN, "pull");

void Port_Init(const Port_ConfigType *ConfigPtr)
{
    uint8 i;

    if (ConfigPtr == NULL_PTR)
    {
        PORT_DET(PORT_INIT_ID, PORT_E_PARAM_POINTER);
        return;
    }
    if ((ConfigPtr->pins == NULL_PTR) || (ConfigPtr->pinCount == 0U))
    {
        PORT_DET(PORT_INIT_ID, PORT_E_PARAM_CONFIG);
        return;
    }

    LL_AHB2_GRP1_EnableClock(ConfigPtr->ahb2enr);   /* includes the read-back delay */

    for (i = 0U; i < ConfigPtr->pinCount; i++)
    {
        const Port_PinConfigType *p = &ConfigPtr->pins[i];
        GPIO_TypeDef *g = p->gpio;
        uint32 mask = 1UL << p->pin;

        /* Output level first, so the pin never glitches when it becomes output */
        if (p->mode == PORT_MODE_OUTPUT)
        {
            if (p->initLevel == STD_HIGH)
            {
                LL_GPIO_SetOutputPin(g, mask);
            }
            else
            {
                LL_GPIO_ResetOutputPin(g, mask);
            }
        }
        LL_GPIO_SetPinOutputType(g, mask, p->otype);
        LL_GPIO_SetPinSpeed(g, mask, p->speed);
        LL_GPIO_SetPinPull(g, mask, p->pull);
        if (p->pin < 8U)
        {
            LL_GPIO_SetAFPin_0_7(g, mask, (uint32)(p->af & 0xFU));
        }
        else
        {
            LL_GPIO_SetAFPin_8_15(g, mask, (uint32)(p->af & 0xFU));
        }
        LL_GPIO_SetPinMode(g, mask, p->mode);          /* last */
    }

    Port_ConfigPtr = ConfigPtr;
}

void Port_SetPinDirection(Port_PinType Pin, Port_PinDirectionType Direction)
{
    const Port_PinConfigType *p;
    uint32 mode;
    uint32 mask;

    if (Port_ConfigPtr == NULL_PTR)
    {
        PORT_DET(PORT_SETPINDIRECTION_ID, PORT_E_UNINIT);
        return;
    }
    if (Pin >= Port_ConfigPtr->pinCount)
    {
        PORT_DET(PORT_SETPINDIRECTION_ID, PORT_E_PARAM_PIN);
        return;
    }
    if ((Direction != PORT_PIN_IN) && (Direction != PORT_PIN_OUT))
    {
        PORT_DET(PORT_SETPINDIRECTION_ID, PORT_E_PARAM_INVALID_DIRECTION);
        return;
    }
    p = &Port_ConfigPtr->pins[Pin];
    if ((p->dirChangeable != TRUE) ||
        ((p->mode != PORT_MODE_INPUT) && (p->mode != PORT_MODE_OUTPUT)))
    {
        PORT_DET(PORT_SETPINDIRECTION_ID, PORT_E_DIRECTION_UNCHANGEABLE);
        return;
    }

    mode = (Direction == PORT_PIN_OUT) ? PORT_MODE_OUTPUT : PORT_MODE_INPUT;

    SchM_Enter_Port_PORT_EXCLUSIVE_AREA_0();
    mask = 1UL << p->pin;
    LL_GPIO_SetPinMode(p->gpio, mask, mode);
    SchM_Exit_Port_PORT_EXCLUSIVE_AREA_0();
}

/* SWS_Port_00060: re-apply the configured direction of every pin whose direction is NOT changeable. */
void Port_RefreshPortDirection(void)
{
    uint8 i;

    if (Port_ConfigPtr == NULL_PTR)
    {
        PORT_DET(PORT_REFRESHPORTDIRECTION_ID, PORT_E_UNINIT);
        return;
    }
    SchM_Enter_Port_PORT_EXCLUSIVE_AREA_0();
    for (i = 0U; i < Port_ConfigPtr->pinCount; i++)
    {
        const Port_PinConfigType *p = &Port_ConfigPtr->pins[i];

        if ((p->dirChangeable != TRUE) &&
            ((p->mode == PORT_MODE_INPUT) || (p->mode == PORT_MODE_OUTPUT)))
        {
            LL_GPIO_SetPinMode(p->gpio, 1UL << p->pin, p->mode);
        }
    }
    SchM_Exit_Port_PORT_EXCLUSIVE_AREA_0();
}

/* Mode = alternate function number; only for pins configured as alternate function
 * with modeChangeable = TRUE. */
void Port_SetPinMode(Port_PinType Pin, Port_PinModeType Mode)
{
    const Port_PinConfigType *p;
    uint32 mask;

    if (Port_ConfigPtr == NULL_PTR)
    {
        PORT_DET(PORT_SETPINMODE_ID, PORT_E_UNINIT);
        return;
    }
    if (Pin >= Port_ConfigPtr->pinCount)
    {
        PORT_DET(PORT_SETPINMODE_ID, PORT_E_PARAM_PIN);
        return;
    }
    p = &Port_ConfigPtr->pins[Pin];
    if (Mode > 15U)
    {
        PORT_DET(PORT_SETPINMODE_ID, PORT_E_PARAM_INVALID_MODE);
        return;
    }
    if ((p->modeChangeable != TRUE) || (p->mode != PORT_MODE_ALTERNATE))
    {
        PORT_DET(PORT_SETPINMODE_ID, PORT_E_MODE_UNCHANGEABLE);
        return;
    }
    mask = 1UL << p->pin;
    SchM_Enter_Port_PORT_EXCLUSIVE_AREA_0();
    if (p->pin < 8U)
    {
        LL_GPIO_SetAFPin_0_7(p->gpio, mask, (uint32)Mode);
    }
    else
    {
        LL_GPIO_SetAFPin_8_15(p->gpio, mask, (uint32)Mode);
    }
    SchM_Exit_Port_PORT_EXCLUSIVE_AREA_0();
}
