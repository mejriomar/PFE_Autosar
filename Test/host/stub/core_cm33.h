/**
 * core_cm33.h - HOST replacement of the CMSIS Cortex-M33 core header (unit tests only).
 * The real STM32C5 device header (stm32c562xx.h) and the real LL drivers are used
 * unchanged on the host; only the few core intrinsics they need are provided here.
 */
#ifndef CORE_CM33_HOST_H
#define CORE_CM33_HOST_H

#include <stdint.h>

#define __I   volatile const
#define __O   volatile
#define __IO  volatile
#define __IM  volatile const
#define __OM  volatile
#define __IOM volatile

#define __STATIC_INLINE      static inline
#define __STATIC_FORCEINLINE static inline

static inline uint32_t __RBIT(uint32_t v)
{
    uint32_t r = 0U;
    uint32_t i;

    for (i = 0U; i < 32U; i++)
    {
        r = (r << 1U) | ((v >> i) & 1U);
    }
    return r;
}

static inline uint8_t __CLZ(uint32_t v)
{
    return (v == 0U) ? 32U : (uint8_t)__builtin_clz(v);
}

/* Exclusive access: single threaded on the host, the store always succeeds. */
#define __LDREXB(p) (*(p))
#define __LDREXH(p) (*(p))
#define __LDREXW(p) (*(p))
#define __STREXB(v, p) ((*(p) = (v)), 0U)
#define __STREXH(v, p) ((*(p) = (v)), 0U)
#define __STREXW(v, p) ((*(p) = (v)), 0U)

/* Minimal SCB / SysTick so the device header's inline helpers compile on the host. */
typedef struct
{
    __IM  uint32_t CPUID;
    __IOM uint32_t ICSR;
    __IOM uint32_t VTOR;
    __IOM uint32_t AIRCR;
    __IOM uint32_t SCR;
    __IOM uint32_t CCR;
    __IOM uint8_t  SHPR[12];
    __IOM uint32_t SHCSR;
    __IOM uint32_t CFSR;
    __IOM uint32_t HFSR;
    __IOM uint32_t DFSR;
    __IOM uint32_t MMFAR;
    __IOM uint32_t BFAR;
    __IOM uint32_t AFSR;
    __IM  uint32_t ID_PFR[2];
    __IM  uint32_t ID_DFR;
    __IM  uint32_t ID_ADR;
    __IM  uint32_t ID_MMFR[4];
    __IM  uint32_t ID_ISAR[6];
    __IM  uint32_t CLIDR, CTR, CCSIDR, CSSELR;
    __IOM uint32_t CPACR;
} SCB_Type;

typedef struct
{
    __IOM uint32_t CTRL;
    __IOM uint32_t LOAD;
    __IOM uint32_t VAL;
    __IM  uint32_t CALIB;
} SysTick_Type;

extern SCB_Type     Stub_SCB;
extern SysTick_Type Stub_SysTick;
#define SCB     (&Stub_SCB)
#define SysTick (&Stub_SysTick)

#define SCB_SCR_SLEEPONEXIT_Msk   (1UL << 1)
#define SCB_SCR_SLEEPDEEP_Msk     (1UL << 2)
#define SCB_SCR_SEVONPEND_Msk     (1UL << 4)
#define SCB_SHCSR_MEMFAULTENA_Msk (1UL << 16)
#define SCB_SHCSR_BUSFAULTENA_Msk (1UL << 17)
#define SCB_SHCSR_USGFAULTENA_Msk (1UL << 18)
#define SysTick_CTRL_ENABLE_Msk    (1UL << 0)
#define SysTick_CTRL_TICKINT_Msk   (1UL << 1)
#define SysTick_CTRL_CLKSOURCE_Msk (1UL << 2)
#define SysTick_CTRL_COUNTFLAG_Msk (1UL << 16)
#define SysTick_LOAD_RELOAD_Msk    (0xFFFFFFUL)

#endif /* CORE_CM33_HOST_H */
