/* Stubs to run an example on a simulated Cortex-M33 (QEMU): no clock/GPIO hardware needed.
 * main() and StartupHook() come from the example's own main.c. */
#include "Os.h"
#include "Dio.h"
#include "EcuM.h"
extern void sh_puts(const char *s);
Std_ReturnType EcuM_Init(void) { sh_puts("log: "); return E_OK; }
void EcuM_StartupTwo(void) { }
Dio_LevelType Dio_FlipChannel(Dio_ChannelType c) { (void)c; sh_puts("~"); return 0; }
void Dio_WriteChannel(Dio_ChannelType c, Dio_LevelType l) { (void)c; (void)l; sh_puts("\nLED_ON(OK)\n"); }
void Ex_Hook(char c) { char b[2]; b[0] = c; b[1] = 0; sh_puts(b); }
