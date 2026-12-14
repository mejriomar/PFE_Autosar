#include <stdint.h>
extern uint32_t __StackTop, _sdata, _edata, _sbss, _ebss, _sidata;
extern int main(void);
extern void PendSV_Handler(void), SysTick_Handler(void);
void sh_puts(const char *s){ register uint32_t r0 __asm("r0")=4; register const char*r1 __asm("r1")=s; __asm volatile("bkpt 0xAB":"+r"(r0):"r"(r1):"memory"); }
static void hex(uint32_t v){ char b[11]="0x00000000"; for(int i=0;i<8;i++){b[9-i]="0123456789abcdef"[v&15];v>>=4;} sh_puts(b);} 
void HF(void){ sh_puts("HARDFAULT HFSR="); hex(*(volatile uint32_t*)0xE000ED2C); sh_puts(" CFSR="); hex(*(volatile uint32_t*)0xE000ED28);
  sh_puts(" BFAR="); hex(*(volatile uint32_t*)0xE000ED38); sh_puts(" MMFAR="); hex(*(volatile uint32_t*)0xE000ED34); sh_puts("\n");
  register uint32_t r0 __asm("r0")=0x18; register uint32_t r1 __asm("r1")=0x20026; __asm volatile("bkpt 0xAB"::"r"(r0),"r"(r1)); for(;;); }
extern uint32_t __StackLimit;
void Reset(void){ __asm volatile("msr msplim,%0\n msr psplim,%0"::"r"(&__StackLimit));  uint32_t*s=&_sidata,*d=&_sdata; while(d<&_edata)*d++=*s++; for(d=&_sbss;d<&_ebss;)*d++=0; main(); for(;;); }
void Dflt(void){ sh_puts("UNEXPECTED EXC\n"); HF(); }
void EXTI0_IRQHandler(void) __attribute__((weak, alias("Dflt")));
__attribute__((section(".vectors"),used)) void (*const vt[])(void)={ (void(*)(void))&__StackTop, Reset, Dflt, HF, HF,HF,HF,0,0,0,0,Dflt,Dflt,0,PendSV_Handler,SysTick_Handler,
  0,0,0,0,0,0,0,EXTI0_IRQHandler };   /* IRQ 7 = EXTI0 */
