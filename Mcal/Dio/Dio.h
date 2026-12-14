/**
 * Dio.h - Digital I/O driver (v0): channel read / write / flip.
 *
 * Public API, free of any STM32 register type (the application includes this
 * header). Channel identifiers (e.g. DIO_LED_GREEN) are generated in Dio_Cfg.h.
 *
 * v0 scope: channels only. Ports and channel groups are planned extensions.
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
#define DIO_FLIPCHANNEL_ID    (0x11U)

#define DIO_E_PARAM_INVALID_CHANNEL_ID (0x0AU)
#define DIO_E_PARAM_CONFIG             (0x10U)  /* project */
#define DIO_E_PARAM_POINTER            (0x20U)
#define DIO_E_UNINIT                   (0xF0U)  /* project */

typedef uint8 Dio_ChannelType;
typedef uint8 Dio_LevelType;

typedef struct Dio_ConfigStruct Dio_ConfigType;

#include "Dio_Cfg.h"

extern const Dio_ConfigType Dio_Config;

void          Dio_Init(const Dio_ConfigType *ConfigPtr);
Dio_LevelType Dio_ReadChannel(Dio_ChannelType ChannelId);
void          Dio_WriteChannel(Dio_ChannelType ChannelId, Dio_LevelType Level);
Dio_LevelType Dio_FlipChannel(Dio_ChannelType ChannelId);

#endif /* DIO_H */
