#include "mem.h"
typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
typedef signed char s8; typedef short s16; typedef int s32;
extern u8 FB[];
#define P8(o)  ((u8*)(FB+(o)))
#define P16(o) ((u16*)(FB+(o)))
#define P32(o) ((u32*)(FB+(o)))
#define GVAR(a) (*(volatile u16*)(FB+(a)))          /* variable de 16 bits del juego */
#define CR(n) (*(u16*)(FB+S_CRTC+(n)*2))
#define VC(o) (*(u16*)(FB+S_PAL+(o)))
#define SPR(o) (*(u16*)(FB+S_PCG+(o)))
#define HWR(o) (*(volatile u16*)(0xdff000+(o)))
#define HWL(o) (*(volatile u32*)(0xdff000+(o)))
#define MFP P8(S_MFP)
extern volatile u32 ticks;
extern u32 chipbase,machine;
extern void call_isr(u32 h);
extern void c2p_rows(u8*c,u8*p,u32 n);
