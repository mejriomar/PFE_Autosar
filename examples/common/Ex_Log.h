/**
 * Ex_Log.h - tiny helper shared by the examples (not part of the BSW).
 *
 *  Ex_Log(c)        append one character to Ex_LogBuf (watch it in the debugger)
 *  Ex_Verdict(s)    compare Ex_LogBuf with the expected string s:
 *                     equal     -> LED stays ON (steady)
 *                     different -> LED blinks fast, forever
 */
#ifndef EX_LOG_H
#define EX_LOG_H

#include "Std_Types.h"

#define EX_LOG_SIZE 48U

extern volatile char  Ex_LogBuf[EX_LOG_SIZE];   /* the sequence of events, zero terminated */
extern volatile uint8 Ex_Result;                /* 0 not yet, 1 OK, 2 KO */

void Ex_Log(char c);
void Ex_Verdict(const char *expected);

#endif
