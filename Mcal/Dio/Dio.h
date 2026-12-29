/**
 * Dio.h - Digital I/O driver (v0): channel read / write / flip.
 *
 * Public API, free of any STM32 register type (the application includes this
 * header). Channel identifiers (e.g. DIO_LED_GREEN) are generated in Dio_Cfg.h.
 *
 * Channels, ports (GPIOA..GPIOD, GPIOH = port ids 0..4) and channel groups
 * (SWS_Dio_00026..00039) are implemented. Dio_FlipChannel on a pin that is not an
 * output has no effect and returns the level read (SWS_Dio_00192/00193).
 * Deviation: Dio_Init() binds the configuration (AUTOSAR Dio has no Init);
 * it allows the "driver called before init" DET check.
 *
 * Identifiers follow AUTOSAR numbering as far as known; to be confirmed
 * against the AUTOSAR SWS DIO Driver.
 */
#ifndef DIO_H
#define DIO_H

#include "Std_Types.h"

#define DIO_MODULE_ID    (120U)
#define DIO_INSTANCE_ID  (0U)

#define DIO_INIT_ID           (0x10U)  /* project */
#define DIO_READCHANNEL_ID    (0x00U)
#define DIO_WRITECHANNEL_ID   (0x01U)
#define DIO_READPORT_ID           (0x02U)
#define DIO_WRITEPORT_ID          (0x03U)
#define DIO_READCHANNELGROUP_ID   (0x04U)
#define DIO_WRITECHANNELGROUP_ID  (0x05U)
#define DIO_FLIPCHANNEL_ID    (0x11U)
#define DIO_MASKEDWRITEPORT_ID    (0x13U)

#define DIO_E_PARAM_INVALID_CHANNEL_ID (0x0AU)
#define DIO_E_PARAM_INVALID_PORT_ID    (0x14U)
#define DIO_E_PARAM_INVALID_GROUP      (0x1FU)
#define DIO_E_PARAM_CONFIG             (0x10U)  /* project */
#define DIO_E_PARAM_POINTER            (0x20U)
#define DIO_E_UNINIT                   (0xF0U)  /* project */

typedef uint8 Dio_ChannelType;
typedef uint8 Dio_LevelType;
typedef uint8 Dio_PortType;
typedef uint16 Dio_PortLevelType;       /* 16 pins per GPIO port */

typedef struct
{
    Dio_PortLevelType mask;             /* bits of the group inside the port */
    uint8             offset;           /* position of the group's LSB       */
    Dio_PortType      port;
} Dio_ChannelGroupType;

typedef struct Dio_ConfigStruct Dio_ConfigType;

#include "Dio_Cfg.h"

extern const Dio_ConfigType Dio_Config;

void          Dio_Init(const Dio_ConfigType *ConfigPtr);
Dio_LevelType Dio_ReadChannel(Dio_ChannelType ChannelId);
void          Dio_WriteChannel(Dio_ChannelType ChannelId, Dio_LevelType Level);
Dio_LevelType Dio_FlipChannel(Dio_ChannelType ChannelId);
Dio_PortLevelType Dio_ReadPort(Dio_PortType PortId);
void          Dio_WritePort(Dio_PortType PortId, Dio_PortLevelType Level);
Dio_PortLevelType Dio_ReadChannelGroup(const Dio_ChannelGroupType *ChannelGroupIdPtr);
void          Dio_WriteChannelGroup(const Dio_ChannelGroupType *ChannelGroupIdPtr, Dio_PortLevelType Level);
void          Dio_MaskedWritePort(Dio_PortType PortId, Dio_PortLevelType Level, Dio_PortLevelType Mask);

#endif /* DIO_H */
