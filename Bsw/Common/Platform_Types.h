/**
 * Platform_Types.h - AUTOSAR-like platform types (STM32 / Cortex-M, host tests).
 * Based on <stdint.h> so the same file builds on target and on the host.
 */
#ifndef PLATFORM_TYPES_H
#define PLATFORM_TYPES_H

#include <stdint.h>

typedef uint8_t  uint8;
typedef uint16_t uint16;
typedef uint32_t uint32;
typedef int8_t   sint8;
typedef int16_t  sint16;
typedef int32_t  sint32;
typedef uint8    boolean;

#ifndef TRUE
#define TRUE  (1U)
#endif
#ifndef FALSE
#define FALSE (0U)
#endif

#endif /* PLATFORM_TYPES_H */
