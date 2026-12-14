# Fichiers tiers (copiés sans modification)
- CMSIS Core : https://github.com/STMicroelectronics/cmsis-core @ 01d18147527e30ed69ace1cb03b818de78bc7062  -> Stm32/CMSIS (Apache-2.0)
- Composant STM32C5 (DFP) : https://github.com/STMicroelectronics/stm32c5xx-dfp @ fe2ebccf3fd293f26d0f5d6b543ce057c69782c4
  -> Stm32/Device : stm32c5xx.h, stm32c562xx.h, system_stm32c5xx.h/.c, startup_stm32c562xx.c, linker stm32c562xe_flash.ld
Séquence d'horloge (HSE -> PSI 144 MHz, 4 WS) reprise de l'exemple ST hal/gpio/toggle pour NUCLEO-C562RE
(STM32CubeC5 + stm32c5xx-drivers @ 7bbce49b0a50f70b3ed705061d74bdbaf508d51b).

## Pilotes LL (utilisés par Mcal/Mcu, Mcal/Port, Mcal/Dio)
- stm32c5xx_ll_rcc.h, stm32c5xx_ll_flash.h, stm32c5xx_ll_gpio.h, stm32c5xx_ll_bus.h (en-têtes seuls, fonctions static inline)
  -> Stm32/Drivers/Include, source : stm32c5xx-drivers @ 7bbce49b0a50f70b3ed705061d74bdbaf508d51b
