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
typedef int64_t  sint64;
typedef uint64_t uint64;
typedef uint8    boolean;

/* SWS_BSW_00120: *_least types (at least N bits, fastest on the 32-bit core) */
typedef uint32_t uint8_least;
typedef uint32_t uint16_least;
typedef uint32_t uint32_least;
typedef int32_t  sint8_least;
typedef int32_t  sint16_least;
typedef int32_t  sint32_least;

#define CPU_TYPE_32          (32U)
#define MSB_FIRST            (0U)
#define LSB_FIRST            (1U)
#define CPU_BIT_ORDER        LSB_FIRST
#define HIGH_BYTE_FIRST      (0U)
#define LOW_BYTE_FIRST       (1U)
#define CPU_BYTE_ORDER       LOW_BYTE_FIRST

#ifndef TRUE
#define TRUE  (1U)
#endif
#ifndef FALSE
#define FALSE (0U)
#endif

#endif /* PLATFORM_TYPES_H */
