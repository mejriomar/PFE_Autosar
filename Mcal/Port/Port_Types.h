/**
 * Port_Types.h - configuration layout of the Port driver.
 * Included by Port.c and by the generated Port_PBcfg.c only.
 */
#ifndef PORT_TYPES_H
#define PORT_TYPES_H

#include "Std_Types.h"
#include "stm32c5xx.h"

/* GPIO MODER encoding */
#define PORT_MODE_INPUT      (0U)
#define PORT_MODE_OUTPUT     (1U)
#define PORT_MODE_ALTERNATE  (2U)
#define PORT_MODE_ANALOG     (3U)

/* OTYPER */
#define PORT_OTYPE_PUSHPULL  (0U)
#define PORT_OTYPE_OPENDRAIN (1U)

/* OSPEEDR */
#define PORT_SPEED_LOW       (0U)
#define PORT_SPEED_MEDIUM    (1U)
#define PORT_SPEED_HIGH      (2U)
#define PORT_SPEED_VERYHIGH  (3U)

/* PUPDR */
#define PORT_PULL_NONE       (0U)
#define PORT_PULL_UP         (1U)
#define PORT_PULL_DOWN       (2U)

typedef struct
{
    GPIO_TypeDef *gpio;
    uint8         pin;              /* 0..15                                  */
    uint8         mode;             /* PORT_MODE_x                            */
    uint8         otype;            /* PORT_OTYPE_x                           */
    uint8         speed;            /* PORT_SPEED_x                           */
    uint8         pull;             /* PORT_PULL_x                            */
    uint8         af;               /* alternate function 0..15               */
    uint8         initLevel;        /* STD_LOW / STD_HIGH (outputs only)      */
    uint8         dirChangeable;    /* TRUE: Port_SetPinDirection allowed     */
    uint8         modeChangeable;   /* TRUE: Port_SetPinMode allowed          */
} Port_PinConfigType;

struct Port_ConfigStruct
{
    const Port_PinConfigType *pins;
    uint8                     pinCount;
    uint32                    ahb2enr;   /* GPIO clock enable bits to set     */
};

#endif /* PORT_TYPES_H */
