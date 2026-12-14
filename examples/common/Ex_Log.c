#include "Ex_Log.h"
#include "Dio.h"

volatile char  Ex_LogBuf[EX_LOG_SIZE];
volatile uint8 Ex_Result;
static volatile uint8 LogLen;

/* Optional observer (used by the PC/QEMU check); does nothing on the target. */
__attribute__((weak)) void Ex_Hook(char c) { (void)c; }

void Ex_Log(char c)
{
    uint8 n = LogLen;

    if (n < (EX_LOG_SIZE - 1U))
    {
        Ex_LogBuf[n] = c;
        Ex_LogBuf[n + 1U] = '\0';
        LogLen = (uint8)(n + 1U);
    }
    Ex_Hook(c);
}

void Ex_Verdict(const char *expected)
{
    uint8 i = 0U;
    volatile uint32 d;

    while ((expected[i] != '\0') && (Ex_LogBuf[i] == expected[i])) { i++; }
    if ((expected[i] == '\0') && (Ex_LogBuf[i] == '\0'))
    {
        Ex_Result = 1U;
        Dio_WriteChannel(DIO_LED_GREEN, STD_HIGH);
        return;
    }
    Ex_Result = 2U;
    for (;;)
    {
        (void)Dio_FlipChannel(DIO_LED_GREEN);
        for (d = 0U; d < 300000UL; d++) { }
    }
}
