/**
 * Dio.c - Digital I/O driver for STM32C5. Register accesses go through ST's LL driver
 * (stm32c5xx_ll_gpio.h); no HAL, no direct register access.
 *
 * Writes use LL_GPIO_SetOutputPin / ResetOutputPin (atomic, no read-modify-write).
 * Flip reads the output state then calls LL_GPIO_TogglePin (ODR read + BSRR write): that
 * sequence is protected by SchM so a task and an ISR cannot interleave on the same pin.
 */
#include "Dio.h"
#include "Dio_Types.h"
#include "Det.h"
#include "SchM.h"
#include "stm32c5xx_ll_gpio.h"

#if (DIO_DEV_ERROR_DETECT == STD_ON)
#define DIO_DET(api, err) \
    ((void)Det_ReportError(DIO_MODULE_ID, DIO_INSTANCE_ID, (api), (err)))
#else
#define DIO_DET(api, err) ((void)0)
#endif

static const Dio_ConfigType *Dio_ConfigPtr;

/* Returns the channel config, or NULL_PTR after reporting the error. */
static const Dio_ChannelConfigType *Dio_Check(Dio_ChannelType id, uint8 api)
{
    if (Dio_ConfigPtr == NULL_PTR)
    {
        DIO_DET(api, DIO_E_UNINIT);
        return NULL_PTR;
    }
    if (id >= Dio_ConfigPtr->channelCount)
    {
        DIO_DET(api, DIO_E_PARAM_INVALID_CHANNEL_ID);
        return NULL_PTR;
    }
    return &Dio_ConfigPtr->channels[id];
}

void Dio_Init(const Dio_ConfigType *ConfigPtr)
{
    if (ConfigPtr == NULL_PTR)
    {
        DIO_DET(DIO_INIT_ID, DIO_E_PARAM_POINTER);
        return;
    }
    if ((ConfigPtr->channels == NULL_PTR) || (ConfigPtr->channelCount == 0U))
    {
        DIO_DET(DIO_INIT_ID, DIO_E_PARAM_CONFIG);
        return;
    }
    Dio_ConfigPtr = ConfigPtr;
}

Dio_LevelType Dio_ReadChannel(Dio_ChannelType ChannelId)
{
    const Dio_ChannelConfigType *c = Dio_Check(ChannelId, DIO_READCHANNEL_ID);

    if (c == NULL_PTR)
    {
        return STD_LOW;
    }
    return (LL_GPIO_IsInputPinSet(c->gpio, 1UL << c->pin) != 0UL) ? STD_HIGH : STD_LOW;
}

void Dio_WriteChannel(Dio_ChannelType ChannelId, Dio_LevelType Level)
{
    const Dio_ChannelConfigType *c = Dio_Check(ChannelId, DIO_WRITECHANNEL_ID);
    uint32 mask;

    if (c == NULL_PTR)
    {
        return;
    }
    mask = 1UL << c->pin;
    if (Level == STD_HIGH)
    {
        LL_GPIO_SetOutputPin(c->gpio, mask);
    }
    else
    {
        LL_GPIO_ResetOutputPin(c->gpio, mask);
    }
}

Dio_LevelType Dio_FlipChannel(Dio_ChannelType ChannelId)
{
    const Dio_ChannelConfigType *c = Dio_Check(ChannelId, DIO_FLIPCHANNEL_ID);
    uint32 mask;
    Dio_LevelType newLevel;

    if (c == NULL_PTR)
    {
        return STD_LOW;
    }
    mask = 1UL << c->pin;

    SchM_Enter_Dio_DIO_EXCLUSIVE_AREA_0();
    newLevel = (LL_GPIO_IsOutputPinSet(c->gpio, mask) != 0UL) ? STD_LOW : STD_HIGH;
    LL_GPIO_TogglePin(c->gpio, mask);     /* reads ODR then writes BSRR */
    SchM_Exit_Dio_DIO_EXCLUSIVE_AREA_0();

    return newLevel;
}
