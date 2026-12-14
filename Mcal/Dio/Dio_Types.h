/**
 * Dio_Types.h - configuration layout of the Dio driver.
 * Included by Dio.c and by the generated Dio_PBcfg.c only.
 */
#ifndef DIO_TYPES_H
#define DIO_TYPES_H

#include "Std_Types.h"
#include "stm32c5xx.h"

typedef struct
{
    GPIO_TypeDef *gpio;
    uint8         pin;     /* 0..15 */
} Dio_ChannelConfigType;

struct Dio_ConfigStruct
{
    const Dio_ChannelConfigType *channels;
    uint8                        channelCount;
};

#endif /* DIO_TYPES_H */
