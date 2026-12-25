/* Lo que el juego espera del X68000: IOCS, DOS, interrupciones, teclado */
#include "eng.h"
static struct { u32 vbl,tim,ras,hbl; } vec;
static u8 keys[16],pausa; static volatile u8 joyl; static u16 joy=0xff;      /* matriz del teclado del X68000 y palanca (activa a 0) */
u32 frames,behind; extern void raster_run(void),render(void);

/* ---- ficheros: ya estan en memoria ---- */
struct fil { char n[16]; u32 off,len; };
#define DIR ((struct fil*)(FB+FILES))
static struct { struct fil*f; u32 pos; } fh[8];
u8 save_dirty;
static struct fil*ffind(const char*n){
    if(n[1]==':')n+=2; if(*n=='\\')n++;
    for(struct fil*f=DIR;f->n[0];f++){ u32 i=0; for(;;i++){ u8 a=n[i],b=f->n[i]; if(a==' ')a=0; if(a>='a'&&a<='z')a-=32; if(a!=b)break; if(!a)return f; } }
    return 0; }
u8*ffile(const char*n,u32*len){ struct fil*f; if(n){ f=ffind(n); *len=f->len; return FB+FILES+f->off; }     /* sin nombre: el final de los ficheros */
    u32 e=0; for(f=DIR;f->n[0];f++)if(f->off+f->len>e)e=f->off+f->len; return FB+FILES+(e+3&~3); }
static void cpy(u8*d,const u8*s,u32 n){ if(!(((u32)d|(u32)s)&3))for(;n>=4;n-=4){ *(u32*)d=*(const u32*)s; d+=4;s+=4; } while(n--)*d++=*s++; }
/* La partida queda en un sitio fijo de la chip que sobrevive a un reinicio en caliente: el cargador la pasa al disco la proxima vez */
static void guarda(void){
    u32 l,s=0,*d=(u32*)0x1e8000; u32*p=(u32*)ffile("SAVEDATA.DRA",&l);
    for(u32 i=0;i<12;i++){ u32 v=p[i]; d[i+2]=v; s+=v; s=s<<1|s>>31; }
    d[1]=~s; d[0]=0x44525356; save_dirty=0; }
u32 dos(u32 fn,u8*a){
    switch(fn){
    case 0x4e: { struct fil*f=ffind((char*)*(u32*)(a+4)); if(!f)return -2; u8*b=(u8*)*(u32*)a; *(u16*)(b+0x1a)=f->len>>16; *(u16*)(b+0x1c)=f->len; return 0; }
    case 0x3d: { struct fil*f=ffind((char*)*(u32*)a); if(!f)return -2; for(u32 i=0;i<8;i++)if(!fh[i].f){ fh[i].f=f;fh[i].pos=0; return i+5; } return -4; }
    case 0x3f: { u32 h=*(u16*)a-5,n=*(u32*)(a+6); if(h>7||!fh[h].f)return -6; u32 l=fh[h].f->len-fh[h].pos; if(n>l)n=l; cpy((u8*)*(u32*)(a+2),FB+FILES+fh[h].f->off+fh[h].pos,n); fh[h].pos+=n; return n; }
    case 0x40: { u32 h=*(u16*)a-5,n=*(u32*)(a+6); if(h>7||!fh[h].f)return -6; u32 l=fh[h].f->len-fh[h].pos; if(n>l)n=l; cpy(FB+FILES+fh[h].f->off+fh[h].pos,(u8*)*(u32*)(a+2),n); fh[h].pos+=n; save_dirty=1; return *(u32*)(a+6); }
    case 0x3e: { u32 h=*(u16*)a-5; if(h<8)fh[h].f=0; if(save_dirty)guarda(); return 0; }
    case 0x32: return -15; }
    return 0; }

/* ---- IOCS ---- */
static void clr(u32 o,u32 n){ u32*p=P32(o); for(n>>=4;n;n--){ *p++=0;*p++=0;*p++=0;*p++=0; } }
u32 iocs(u32 n,u32*r){                          /* r: d0-d7,a0-a6 */
    u32 d1=r[1],a1=r[9];
    switch(n){
    case 4: return keys[d1&15]|((d1&15)?0:pausa&3?2:0);          /* ESC: pausa */
    case 0x4e: return 2;
    case 0x3b: { if(d1&0xffff)return 0xff; u32 v=joy&~joyl&0xff; joyl=0; return v; }       /* con lo pulsado desde la lectura anterior */
    case 0x10: { static const u8 t[18]={0,0x2d,0,4,0,6,0,0x26,2,0x37,0,5,0,0x28,2,0x28,0,0x1b}; u8*c=P8(S_CRTC); for(u32 i=0;i<18;i++)c[i]=t[i]; c[0x28]=1;c[0x29]=0x10; VC(0x400)=1;VC(0x500)=0x21e4; break; }
    case 0x6c: vec.vbl=a1; if(a1)MFP[7]|=0x20; else MFP[7]&=~0x20; break;
    case 0x6b: vec.tim=a1; if(a1)MFP[9]|=0x10,MFP[0x1d]|=1; else MFP[9]&=~0x10; break;
    case 0x6d: vec.ras=a1; if(a1)MFP[7]|=0x40,CR(9)=d1; else MFP[7]&=~0x40; break;
    case 0x6e: vec.hbl=a1; *(u32*)(FB+S_VEC+0x13c)=a1; if(a1)MFP[7]|=0x80; else MFP[7]&=~0x80; break;
    case 0x90: clr(S_GV,0x200000); break;
    case 0xc0: clr(S_PCG,0x10000); break;
    case 0xc1: SPR(0x808)|=0x200; break;
    case 0x81: return 0; }
    return 0; }

/* ---- un tic del juego ---- */
extern volatile u8 nowait; static u32 done,shown;
void tick1(void){
    frames++;
    if(vec.vbl&&MFP[7]&0x20){ call_isr(vec.vbl); if(vec.tim&&MFP[9]&0x10&&MFP[0x1d]&7)call_isr(vec.tim); }
    raster_run(); }
/* interrupciones de linea del cuadro que se va a ver: se ejecutan seguidas y raster_seg apunta el estado de los registros */
extern void raster_seg(u32 line);
void raster_run(void){
    s32 v=CR(9); u32 n=0; raster_seg(0);
    if(!vec.ras)return;
    s32 h=-1;                                   /* linea siguiente con interrupcion de borrado horizontal */
    while(n++<700){
        u32 hb=MFP[7]&0x80&&h>=0;
        if(!(MFP[7]&0x40))v=9999;
        if(hb&&h<v){ if(h>=0x228)break; call_isr(*(u32*)(FB+S_VEC+0x13c)); raster_seg(h<0x28?0:(h-0x28)>>1); h=MFP[7]&0x80?h+1:-1; continue; }
        if(v>=0x237)break;
        call_isr(vec.ras); if(v<0x228)raster_seg(v<0x28?0:(v-0x28)>>1);
        if(MFP[7]&0x80&&h<0)h=v+1; else if(!(MFP[7]&0x80))h=-1;
        s32 w=CR(9); if(w<=v)w=9999; v=w; } }
extern volatile u8 nowait; u8 busy;
void tick_run(void){                            /* nivel 1 */
    u32 n=0;
    if(!vec.vbl){ done=ticks; return; }
    while(done!=ticks){
        if(++n>20){ behind+=ticks-done; done=ticks; break; }      /* la maquina no da: el juego va mas lento */
        done++; tick1(); }
    if(frames-shown>=6){ shown=frames; render(); } }             /* carga larga en el bucle principal: que la imagen siga viva */
void flash_wait(void){                          /* dentro de un tic: deja pasar un borrado vertical y lo ensena */
    u32 t=ticks; while(t==ticks&&!nowait); done=ticks; frames++; if(vec.vbl)call_isr(vec.vbl); raster_run(); render(); shown=~0u; }
u32 force;                                       /* pruebas: redibuja aunque no haya tic nuevo */
void idle(void){ if(shown!=frames||force){ shown=frames; render(); } }

/* ---- teclado y mandos ---- */
static const u8 k2x[128]={                      /* tecla de la Amiga -> tecla del X68000 */
 0x5f,2,3,4,5,6,7,8,9,10,11,12,13,14,0,0x4f, 0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x18,0x19,0x1a,0x1b,0x1c,0,0x4b,0x4c,0x4d,
 0x1e,0x1f,0x20,0x21,0x22,0x23,0x24,0x25,0x26,0x27,0x28,0,0,0x47,0x48,0x49, 0,0x2a,0x2b,0x2c,0x2d,0x2e,0x2f,0x30,0x31,0x32,0x33,0,0x51,0x43,0x44,0x45,
 0x35,0x0f,0x10,0x4e,0x1d,1,0x37,0,0,0,0x42,0,0x3c,0x3e,0x3d,0x3b, 0x63,0x64,0x65,0x66,0x67,0x68,0x69,0x6a,0x6b,0x6c,0,0,0,0,0,0,
 0x70,0x70,0x5d,0x71,0x55,0x56 };
u16 joyf; static u8 kj;                                   /* cursores y mandos desde el teclado, bits como los de la palanca */
void ports_int(void){
    u8 icr=*(volatile u8*)0xbfed01; HWR(0x9c)=8;
    if(icr&8){
        u8 k=~*(volatile u8*)0xbfec01; *(volatile u8*)0xbfee01|=0x40; k=k>>1|k<<7;
        u8 y=*(volatile u8*)0xdff006,c=0; while(c<3){ u8 z=*(volatile u8*)0xdff006; if(z!=y){y=z;c++;} }
        *(volatile u8*)0xbfee01&=~0x40;
        u8 up=k&128; k&=127; u8 x=k2x[k]; if(x){ if(up)keys[x>>3]&=~(1<<(x&7)); else keys[x>>3]|=1<<(x&7); }
        u8 b=k==0x4c?1:k==0x4d?2:k==0x4f?4:k==0x4e?8:k==0x63||k==0x64?0x40:k==0x65||k==0x66||k==0x40?0x20:0;      /* Ctrl/Alt izq: latigo; Alt der/Espacio: salto */
        if(up)kj&=~b; else kj|=b; if(k==0x44||k==0x19){ if(up)pausa&=~1; else pausa|=1; } } }
void read_joy(void){                            /* puerto 2; los dos botones de los mandos de dos botones o CD32 */
    u16 d=HWR(0x0c),e=d^d>>1; u8 r=(d&2?8:0)|(d&0x200?4:0)|(e&1?2:0)|(e&0x100?1:0);
    if(!(*(volatile u8*)0xbfe001&0x80))r|=0x40;      /* boton 1: latigo; 2: salto; 3: pausa */ u16 pt=HWR(0x16); if(!(pt&0x4000))r|=0x20; u8 ps=!(pt&0x1000);
    /* mando de CD32: botones por registro de desplazamiento; si no lo hay solo se busca de vez en cuando (la CIA es lenta) */
    static u8 cd32,tk; if(cd32||!(++tk&31)){
        volatile u8*pra=(u8*)0xbfe001,*ddr=(u8*)0xbfe201; u8 fuego=!(*pra&0x80);
        if(fuego&&!cd32)goto fin;               /* el mismo pin es el boton 1: no se fuerza mientras esta pulsado */
        *ddr|=0x80; *pra&=0x7f; HWR(0x34)=0x6f00; for(u32 i=0;i<8;i++)(void)*pra;
        u32 b=0; for(u32 i=0;i<9;i++){ (void)*pra;(void)*pra; if(HWR(0x16)&0x4000)b|=1<<i; *pra|=0x80; (void)*pra; *pra&=0x7f; }
        *ddr&=0x7f;
        cd32=(b&0x180)==0x080; if(cd32){ b=~b; r&=~0x60; if(b&(2|4))r|=0x40; if(b&(1|8))r|=0x20; ps=b>>6&1; } }
fin:pausa=pausa&~2|ps<<1; HWR(0x34)=0xf000;
    r|=kj; if(*(u16*)(FB+0x472ee)!=9)r=r&0x9f|(r&0x20)<<1|(r&0x40)>>1;        /* en los menus el boton 1 confirma */
    joy=0xff&~r; if(joyf)joy=joyf&255; joyl|=~joy; }

/* ---- DMA de texto (copias de linea del CRTC) ---- */
static void tclr(u32 a,u32 b){ for(u32 p=0;p<4;p++)clr(S_TV+p*0x20000+a,b-a); }
extern void text_dirty(void);
void txt0(void){ tclr(0x1000,0x8000); }         /* 43694 */
void txt4(void){ tclr(0,0x8000); }              /* 436d8 */
void txtscr(void){                              /* 20c7a: baja 32 filas de 4 lineas */
    u16 d0=0x393f; for(u32 i=0;i<0x32;i++){ for(u32 p=0;p<4;p++)cpy(P8(S_TV+p*0x20000+(d0&255)*512),P8(S_TV+p*0x20000+(d0>>8)*512),512); d0-=0x101; } }

extern void video_init(void),snd_init(void);
void engine_init(void){
    P8(S_CRTC)[8]=2;P8(S_CRTC)[9]=0x37; CR(6)=0x28;CR(7)=0x228; CR(9)=9999;
    MFP[1]=0x2f; MFP[0x17]=0x48; { static const u8 rtc[13]={0,0,0,0,0,2,1,5,4,2,1,2,9}; for(u32 i=0;i<13;i++)P8(S_RTC)[1+i*2]=rtc[i]; }
    video_init(); snd_init();
    *(volatile u8*)0xbfee01=0; *(volatile u8*)0xbfed01=0x88; HWR(0x34)=0xf000;
    *(volatile u8*)0xbfd400=12791&255; *(volatile u8*)0xbfd500=12791>>8; *(volatile u8*)0xbfde00=0x11; *(volatile u8*)0xbfdd00=0x81;   /* 709379/12791 = 55,46 Hz */
    HWR(0x9a)=0xe42c; }                         /* maestro, voz 3 de audio, exterior (CIA-B), VBLANK, puertos, SOFT */
