/* Imagen, motor general: compone por linea las capas del X68000 (graficos, texto, fondos y sprites) y pasa a planos */
#include "eng.h"
#define TOP 0x2c                                /* primera linea de la imagen: 256 lineas PAL */
extern u32 frames; extern void read_joy(void);
/* ---- estado de los registros por tramos de lineas ---- */
struct seg { u16 y,r0,r1,r2,tx,ty,gx[8],bc,bx0,by0,bx1,by1; s16 pal; };      /* pal: version de los colores de texto 0-15 */
static struct seg sg[260]; static u32 nsg; static u16 tpal[8][16]; static u32 ntp;
void raster_seg(u32 y){
    if(!y)nsg=ntp=0;
    struct seg*s=&sg[nsg]; if(nsg&&s[-1].y==y)s--; else { if(nsg>=258)return; nsg++; }
    s->y=y; s->r0=VC(0x400)&3; s->r1=VC(0x500); s->r2=VC(0x600);
    s->tx=CR(10);s->ty=CR(11); for(u32 i=0;i<8;i++)s->gx[i]=CR(12+i);
    s->bc=SPR(0x808);s->bx0=SPR(0x800);s->by0=SPR(0x802);s->bx1=SPR(0x804);s->by1=SPR(0x806);
    u32*p=(u32*)&VC(0x200); for(u32 k=0;k<ntp;k++){ u32*q=(u32*)tpal[k],i; for(i=0;i<8&&q[i]==p[i];i++); if(i==8){s->pal=k;return;} }
    if(ntp<8){ u32*q=(u32*)tpal[ntp]; for(u32 i=0;i<8;i++)q[i]=p[i]; s->pal=ntp++; } else s->pal=7; }

/* ---- plumas: 256 colores para los 512 de las paletas del X68000, repartidas segun aparecen ---- */
u16 palc[512];                                  /* copia de las paletas */
static u8 pen[512];                             /* 0: sin pluma */
static u8 lg[256],ls[256];                      /* indice -> pluma; 0 transparente, 255 por asignar */
static u16 pcol[256]; static u16 powner[256]; static u8 pa[256],pb[256];        /* color (formato X68000); dueno: indice, 0x200 mezcla de pa y pb */
u32 npen; static u8 overflow; static u32 lastreset;
u8 pdirty[256]; static u8 blend[65536];
struct col { u16 r,g; };                        /* nibbles altos y bajos */
static inline u32 mix(u32 a,u32 b){ return (((a>>11)+(b>>11))>>1)<<11|(((a>>6&31)+(b>>6&31))>>1)<<6|(((a>>1&31)+(b>>1&31))>>1)<<1; }
static void setpen(u32 p,u16 c){ if(pcol[p]!=c){ pcol[p]=c; for(u32 i=0;i<3;i++); pdirty[p]=7; } }
void e1_flush(void); static void ls1_change(u32,u16),e1_remap(u32);
static void pen_reset(void){ e1_flush(); npen=0; overflow=0; lastreset=frames; for(u32 i=0;i<512;i++)pen[i]=0; for(u32 i=0;i<16384;i++)((u32*)blend)[i]=0;
    lg[0]=ls[0]=0; for(u32 i=0;i<256;i++){ if(i)lg[i]=255; ls[i]=palc[256+i]?255:0; } ls[0]=palc[256]?255:0; }
static u32 nearest(u16 c,u32*d_){ u32 best=1,bd=~0u; s32 r=c>>6&31,g=c>>11,b=c>>1&31;
    for(u32 p=1;p<=npen;p++){ s32 x=(pcol[p]>>6&31)-r,y=(pcol[p]>>11)-g,z=(pcol[p]>>1&31)-b; u32 d=x*x*2+y*y*3+z*z; if(d<bd){bd=d;best=p;} }
    *d_=bd; return best; }
static u32 newpen(u16 c,u16 own){
    if(npen<254){ u32 p=++npen; powner[p]=own; setpen(p,c); pdirty[p]=7; return p; }
    overflow=1; return nearest(c,&(u32){0}); }
static u32 getpen(u32 i){ if(!pen[i])pen[i]=newpen(palc[i],i); if(i<256){ if(i)lg[i]=pen[i]; } else ls[i-256]=pen[i]; return pen[i]; }
static u32 getblend(u32 a,u32 b){ if(!b)b=0; u32 k=a<<8|b; if(blend[k])return blend[k]; u16 c=mix(pcol[a],b?pcol[b]:0); u32 d,p=nearest(c,&d); if(npen&&d<=(npen<170?1u:npen<215?5u:12u))return blend[k]=p;     /* una mezcla se conforma con un color casi igual */
    p=newpen(c,0x200); if(powner[p]==0x200&&!overflow){pa[p]=a;pb[p]=b;} return blend[k]=p; }
static void pal_update(void){
    static u16 last[512]; u32*a=(u32*)&VC(0),*b=(u32*)last; u32 ch=0; const u16*t0=tpal[sg[0].pal];
    if(overflow&&frames-lastreset>30){ pen_reset(); }
    for(u32 i=0;i<256;i++){ u32 v=a[i]; if(i>=128&&i<136)v=((u32*)t0)[i-128]; if(v==b[i])continue; b[i]=v; ch=1;
        for(u32 j=i*2;j<i*2+2;j++){ u16 c=last[j]; if(palc[j]==c)continue; palc[j]=c; if(pen[j]&&powner[pen[j]]==j)setpen(pen[j],c); else if(pen[j]){ pen[j]=0; e1_remap(j); }
            if(j>=256)ls1_change(j-256,c); if(j>=256)ls[j-256]=c?pen[j]?pen[j]:255:0; else if(j&&!pen[j])lg[j]=255; } }
    if(ch)for(u32 p=1;p<=npen;p++)if(powner[p]==0x200)setpen(p,mix(pcol[pa[p]],pb[p]?pcol[pb[p]]:0)); }

/* ---- plano de sprites y fondos (1 byte por punto) ---- */
static u8 sp[256*257] __attribute__((aligned(4)));
static u8 rowused[256];
static void bgline(u8*d,u32 y,u32 n,const struct seg*s){       /* fondo n: 0 o 1 */
    u32 bc=s->bc>>(n*3); if(!(bc&1))return;
    u32 h16=SPR(0x810)&3,X=n?s->bx1:s->bx0,Y=y+(n?s->by1:s->by0); u16*m=&SPR((bc>>1&3)==1?0xe000:0xc000); u8*pc=P8(S_PCG+0x8000);
    if(!h16){ u16*t=m+((Y>>3)&63)*64; u32 py=Y&7,cx=X>>3; s32 x=-(X&7);
        for(;x<256;x+=8,cx++){ u32 c=t[cx&63]; u32 v=*(u32*)(pc+(c&255)*32+((c&0x8000?7-py:py)<<2)); if(!v)continue; u32 hi=c>>4&0xf0;
            if(c&0x4000){ for(u32 i=0;i<8;i++,v>>=4)if(v&15&&(u32)(x+i)<256)d[x+i]=hi|(v&15); }
            else for(s32 i=7;i>=0;i--,v>>=4)if(v&15&&(u32)(x+i)<256)d[x+i]=hi|(v&15); } }
    else { u16*t=m+((Y>>4)&63)*64; u32 py=Y&15,cx=X>>4; s32 x=-(X&15);
        for(;x<256;x+=16,cx++){ u32 c=t[cx&63]; u8*g=pc+(c&255)*128+((c&0x8000?15-py:py)<<2); u32 hi=c>>4&0xf0;
            for(u32 k=0;k<2;k++){ u32 v=*(u32*)(g+k*64); if(!v)continue; s32 x0=x+((c&0x4000?1-k:k)<<3);
                if(c&0x4000){ for(u32 i=0;i<8;i++,v>>=4)if(v&15&&(u32)(x0+i)<256)d[x0+i]=hi|(v&15); }
                else for(s32 i=7;i>=0;i--,v>>=4)if(v&15&&(u32)(x0+i)<256)d[x0+i]=hi|(v&15); } } }
    rowused[y]=1; }
static void sprites(u32 pr,u32 y0,u32 y1){
    for(s32 n=127;n>=0;n--){ u16*s=&SPR(n*8); if((s[3]&3)!=pr)continue;
        s32 x=(s[0]&1023)-16,y=(s[1]&1023)-16; if(x<=-16||x>=256||y+16<=(s32)y0||y>=(s32)y1)continue;
        u32 c=s[2]; u32*g=P32(S_PCG+0x8000+(c&255)*128); u32 hi=c>>4&0xf0;
        for(s32 j=0;j<16;j++){ s32 yy=y+j; if(yy<(s32)y0||yy>=(s32)y1)continue; u32*q=g+(c&0x8000?15-j:j); u8*d=sp+yy*256+x; 
            for(u32 k=0;k<2;k++){ u32 v=q[k*16]; if(!v)continue; s32 x0=(c&0x4000?1-k:k)<<3; rowused[yy]=1;
                if(x+x0>=0&&x+x0<=248){ u8*e=d+x0; if(c&0x4000)for(u32 i=0;i<8;i++,v>>=4){ if(v&15)e[i]=hi|(v&15); } else for(s32 i=7;i>=0;i--,v>>=4)if(v&15)e[i]=hi|(v&15); }
                else if(c&0x4000){ for(u32 i=0;i<8;i++,v>>=4)if(v&15&&(u32)(x+x0+i)<256)d[x0+i]=hi|(v&15); }
                else for(s32 i=7;i>=0;i--,v>>=4)if(v&15&&(u32)(x+x0+i)<256)d[x0+i]=hi|(v&15); } } } }
static void splane(u32 ymax){
    for(u32 y=0;y<256;y++)if(rowused[y]){ rowused[y]=0; u32*p=(u32*)(sp+y*256); for(u32 i=0;i<16;i++){*p++=0;*p++=0;*p++=0;*p++=0;} }
    for(u32 i=0;i<nsg;){ struct seg*s=&sg[i]; u32 on=s->r2&0x40&&s->bc&0x200,j=i+1;
        while(j<nsg&&(sg[j].r2&0x40&&sg[j].bc&0x200)==on&&(!on||(sg[j].bc==s->bc)))j++;
        u32 y0=s->y,y1=j<nsg?sg[j].y:256; if(y0>=ymax)break; if(y1>ymax)y1=ymax;
        if(on){ sprites(1,y0,y1); if(s->bc&8)for(u32 k=i;k<j;k++)for(u32 y=sg[k].y,e=k+1<nsg?sg[k+1].y:256;y<e&&y<ymax;y++)bgline(sp+y*256,y,1,&sg[k]);
            sprites(2,y0,y1); if(s->bc&1)for(u32 k=i;k<j;k++)for(u32 y=sg[k].y,e=k+1<nsg?sg[k+1].y:256;y<e&&y<ymax;y++)bgline(sp+y*256,y,0,&sg[k]);
            sprites(3,y0,y1); }
        i=j; } }

/* ---- texto: 4 planos -> puntos ---- */
static u32 xp[256][2];
static u8 tl[288] __attribute__((aligned(4)));
static u32 textline(u32 y,u32 xo){              /* deja la linea en tl+(xo&7); 0 si esta vacia */
    const u8*p=P8(S_TV+(y&1023)*128); u32 cx=xo>>3&127,any=0; u32*d=(u32*)tl;
    #define TB(k) { u32 a=A>>(24-k*8)&255,b=B>>(24-k*8)&255,c=C>>(24-k*8)&255,e=E>>(24-k*8)&255; d[k*2]=xp[a][0]|xp[b][0]<<1|xp[c][0]<<2|xp[e][0]<<3; d[k*2+1]=xp[a][1]|xp[b][1]<<1|xp[c][1]<<2|xp[e][1]<<3; }
    for(u32 i=0;i<9;i++,cx=(cx+4)&127,d+=8){ u32 A,B,C,E;
        if(cx<=124){ const u32*w=(const u32*)(p+cx); A=w[0];B=w[0x8000];C=w[0x10000];E=w[0x18000]; }
        else { A=B=C=E=0; for(u32 k=0;k<4;k++){ const u8*w=p+((cx+k)&127); A=A<<8|w[0];B=B<<8|w[0x20000];C=C<<8|w[0x40000];E=E<<8|w[0x60000]; } }
        if(!(A|B|C|E)){ for(u32 k=0;k<8;k++)d[k]=0; continue; } any=1; TB(0) TB(1) TB(2) TB(3) }
    return any; }

/* ---- composicion de una linea ---- */
static void over(u8*d,const u8*s,const u8*l){ for(u32 i=0;i<256;i+=4){ u32 v=*(u32*)(s+i); if(!v)continue; u32 p; if((p=l[v>>24]))d[i]=p; if((p=l[v>>16&255]))d[i+1]=p; if((p=l[v>>8&255]))d[i+2]=p; if((p=l[v&255]))d[i+3]=p; } }
static void gline(u8*d,const u16*g,u32 X,u32 m,u32 first){
    X&=511; u32 n=512-X; const u8*s=(const u8*)(g+X)+1; if(n>256)n=256; u32 r=256-n;
    for(;;){
        if(first){ while(n&&(u32)d&3){ *d++=lg[*s&m]; s+=2; n--; }
            const u32*q=(const u32*)(s-1); for(;n>=4;n-=4){ u32 a=*q++,b=*q++; *(u32*)d=(u32)lg[a>>16&m]<<24|(u32)lg[a&m]<<16|(u32)lg[b>>16&m]<<8|lg[b&m]; d+=4; }
            s=(const u8*)q+1; while(n){ *d++=lg[*s&m]; s+=2; n--; } }
        else { while(n&&!((u32)s&2)){ u32 v=*s&m; s+=2; if(v)*d=lg[v]; d++; n--; }
            const u32*q=(const u32*)(s-1); u32 M=m<<16|m; for(;n>=2;n-=2,d+=2){ u32 a=*q++&M; if(a){ if(a>>16)d[0]=lg[a>>16]; if((a&=0xffff))d[1]=lg[a]; } }
            s=(const u8*)q+1; if(n){ u32 v=*s&m; s+=2; if(v)*d=lg[v]; d++; } }
        if(!r)break; n=r;r=0; s=(const u8*)g+1; } }
static u32 gorder(const struct seg*s,u32*pg){     /* paginas visibles, de delante a atras */
    u32 n=0; if(s->r0==0){ for(u32 k=0;k<4;k++)if(s->r2>>k&1)pg[n++]=s->r1>>(k*2)&3; } else if(s->r0==1)for(u32 k=0;k<4;k+=2)if(s->r2>>k&3)pg[n++]=(s->r1>>(k*2)&3)>>1; return n; }
static inline const u16* gsrc(const struct seg*s,u32 pg,u32 y,u32*X){ u32 i=s->r0?pg*4:pg*2; *X=s->gx[i]; return P16(S_GV+pg*0x80000)+((y+s->gx[i+1])&511)*512; }
static void composite(const struct seg*s,u32 y,u8*d){
    u32 pg[4],n=gorder(s,pg),m=s->r0?255:15,first=1; u32 tr=(s->r2&0x1800)==0x1800&&n&&s->r2&3;
    u32 ps=s->r1>>12&3,pt=s->r1>>10&3,pq=s->r1>>8&3,tx=s->r2&0x20?textline(y+s->ty,s->tx):0; const u8*t=tl+(s->tx&7);
    if(pq>2)n=0,tr=0;
    if(tr&&s->r0==0&&!(s->r2&1))tr=0;
    #define CLRL for(u32 i=0;i<64;i++)((u32*)d)[i]=0
    for(s32 k=2;k>=0;k--){
        if(pq==(u32)k&&n){
            for(s32 i=n-1;i>=(tr?1:0);i--){ u32 X; const u16*g=gsrc(s,pg[i],y,&X); gline(d,g,X,m,first); first=0; }
            if(tr){ if(first)CLRL; first=0; u32 X; const u16*g=gsrc(s,pg[0],y,&X); static u8 below[256]; u32 hb=0;
                if(n>1){ /* lo que hay detras dentro de los graficos */ hb=1; u32 X1; const u16*h=gsrc(s,pg[1],y,&X1); for(u32 i=0;i<256;i++)below[i]=h[(X1+i)&511]&m; }
                for(u32 i=0;i<256;i++){ u32 v=g[(X+i)&511]&m; if(!v)continue; u32 a=v&~1u; a=a?pen[a]?pen[a]:getpen(a):0; if(!(v&1)){ d[i]=a?a:pen[0]?pen[0]:getpen(0); continue; }
                    u32 b=hb&&below[i]?pen[below[i]]?pen[below[i]]:getpen(below[i]):d[i]; if(b==255){ b=0; }
                    if(!a)a=pen[0]?pen[0]:getpen(0); d[i]=getblend(a,b); } } }
        if(pt==(u32)k&&tx){ if(first)CLRL; first=0; over(d,t,ls); }
        if(ps==(u32)k&&s->r2&0x40&&rowused[y]){ if(first)CLRL; first=0; over(d,sp+y*256,ls); } }
    if(first)CLRL; }
static u32 fixline(const struct seg*s,u32 y){     /* da pluma a los indices nuevos de la linea */
    static u8 uy; (void)uy; u32 pg[4],n=gorder(s,pg),m=s->r0?255:15;
    for(u32 i=0;i<n;i++){ u32 X; const u16*g=gsrc(s,pg[i],y,&X); for(u32 x=0;x<256;x++){ u32 v=g[(X+x)&511]&m; if(lg[v]==255)getpen(v); } }
    if(s->r2&0x20)for(u32 x=0;x<264;x++)if(ls[tl[x]]==255)getpen(256+tl[x]);
    if(s->r2&0x40){ u8*q=sp+y*256; for(u32 x=0;x<256;x++)if(ls[q[x]]==255)getpen(256+q[x]); }
    return 0; }

/* ---- pantalla: tres imagenes; la lista del copper de cada una se rehace al dibujarla ---- */
static u32 ultima=9;                            /* la ultima imagen entregada */
#define PIC(i) ((u8*)chipbase+(i)*0x32000)     /* 640x320, 8 planos entrelazados */
#define HUD(i) ((u8*)chipbase+0x96000+(i)*0x5000)       /* 32 lineas del marcador, mismo paso; la imagen empieza en el byte 4 */
#define COP(i) (chipbase+0xa5000+(i)*0x1000)
static u32 back; volatile s32 ready=-1; static u32 vx,vy;       /* vx,vy: punto del mapa que cae en la esquina de la imagen (linea 32) */ static volatile u32 front; volatile u32 vbls,shownn;
static struct { u8 p; u16 hi,lo; } pch[3][256]; static volatile u16 npch[3];
static u16*cp;
static void CM(u32 r,u32 v){ *cp++=r;*cp++=v; }
static void rgb(u16 c,u16*hi,u16*lo){ u32 i=c&1,r=(c>>5&62)|i,g=(c>>10&62)|i,b=(c&62)|i; r=r<<2|r>>4;g=g<<2|g>>4;b=b<<2|b>>4; *hi=(r>>4)<<8|(g&0xf0)|b>>4; *lo=(r&15)<<8|(g&15)<<4|(b&15); }
static void copptr(u32 a,u32 con1){ for(u32 p=0;p<8;p++,a+=80){ CM(0xe0+p*4,a>>16); CM(0xe2+p*4,a); if(p==4&&con1)CM(0x102,con1); } }
static void copbegin(u32 i){                    /* FMODE 1: 9 unidades de 32 puntos desde 0x38; el punto 0xa1 es el 32-D */
    cp=(u16*)COP(i); CM(0x1fc,1);CM(0x106,0x0c40);CM(0x10c,0x0011);CM(0x102,0);CM(0x104,0x0224);
    CM(0x8e,TOP<<8|0xa1);CM(0x90,((TOP+256)&255)<<8|0xa1);CM(0x1e4,0x2100);CM(0x92,0x38);CM(0x94,0xb8);CM(0x108,604);CM(0x10a,604);
    copptr((u32)HUD(i),0); CM(0x100,0x0211);
    *cp++=(TOP+31)<<8|0xc9;*cp++=0xfffe; u32 D=-vx&31; copptr((u32)PIC(i)+vy*640+((vx-32+(s32)D)>>3),0x10000|(D&15)*0x11|(D>>4)*0x4400); }
static u32 cwrap;
static void copwait(u32 y){ y+=TOP-1; if(y>255&&!cwrap){ cwrap=1; *cp++=0xffdf;*cp++=0xfffe; } *cp++=(y&255)<<8|0xd1;*cp++=0xfffe; }
static void copcol(u32 p,u16 c){ u16 h,l; rgb(c,&h,&l); CM(0x106,(p>>5)<<13|0x0c40);CM(0x180+(p&31)*2,h);CM(0x106,(p>>5)<<13|0x0e40);CM(0x180+(p&31)*2,l); }
void vblank_int(void){
    HWR(0x9c)=0x20; vbls++; read_joy();
    if(ready>=0){ u32 f=ready; HWL(0x80)=COP(f); HWR(0x88)=0; 
        for(u32 i=0,n=npch[f];i<n;i++){ u32 p=pch[f][i].p,b=(p>>5)<<13|0x0c40; HWR(0x106)=b; HWR(0x180+(p&31)*2)=pch[f][i].hi; HWR(0x106)=b|0x200; HWR(0x180+(p&31)*2)=pch[f][i].lo; }
        front=f; ready=-1; shownn++; } }
void video_init(void){
    for(u32 i=0;i<256;i++){ xp[i][0]=(i>>7&1)<<24|(i>>6&1)<<16|(i>>5&1)<<8|(i>>4&1); xp[i][1]=(i>>3&1)<<24|(i>>2&1)<<16|(i>>1&1)<<8|(i&1); }
    for(u32*p=(u32*)chipbase,n=0x1cb000/4;n;n--)*p++=0;
    for(u32 b=0;b<8;b++){ HWR(0x106)=b<<13|0x0c40; for(u32 i=0;i<32;i++)HWR(0x180+i*2)=0; HWR(0x106)=b<<13|0x0e40; for(u32 i=0;i<32;i++)HWR(0x180+i*2)=0; }
    pen_reset(); copbegin(0); *cp++=0xffff;*cp++=0xfffe; HWL(0x80)=COP(0); HWR(0x88)=0; front=0; back=1; HWR(0x96)=0x83c0; }

/* ---- un cuadro ---- */
static u8 ck[256*8] __attribute__((aligned(4)));
#include "nativo.c"
static void rowline(const struct seg*s,u32 y){
    u8*d=ck+(y&7)*256; composite(s,y,d);
    { u32*p=(u32*)d,bad=0; for(u32 k=0;k<64;k++){ u32 v=~*p++; if((v-0x01010101)&~v&0x80808080){bad=1;break;} } if(bad){ fixline(s,y); composite(s,y,d); } } }
/* copia en puntos de lo que tiene cada imagen: solo se convierte lo que cambia, en trozos de 32 x 8 */
#define VIST(i) P8(MEMFIN-0x30000+(i)*0x10000)
static s8 vist[3];
static u32 cambia(u32*a,u32*b){                 /* compara y copia un trozo */
    for(u32 r=0;r<8;r++,a+=56,b+=56)for(u32 k=0;k<8;k++)if(*a++!=*b++){ a-=k+1;b-=k+1; for(;r<8;r++,a+=56,b+=56)for(k=0;k<8;k++)*b++=*a++; return 1; }
    return 0; }
static void ochol(u32 y0){                      /* ocho lineas de ck a la imagen */
    u8*o=y0<32?HUD(back)+y0*640+4:PIC(back)+(16+y0-32)*640+4; u32*v=(u32*)(VIST(back)+y0*256);
    if(!vist[back]){ c2p_rows(ck,o,8); for(u32 i=0;i<512;i++)v[i]=((u32*)ck)[i]; return; }
    for(u32 c=0;c<8;){ u32 n=0; while(c+n<8&&cambia((u32*)ck+(c+n)*8,v+(c+n)*8))n++; if(n)c2p_blk(ck+c*32,o+c*4,8,n,256-n*32); c+=n+1; } }
static s32 curpal;
static void segpal(const struct seg*s,u32 y){    /* colores de texto que cambian en la linea y: al copper */
    if(s->pal==curpal)return; u16*a=tpal[curpal],*b=tpal[s->pal]; u32 w=0; curpal=s->pal;
    for(u32 k=0;k<16;k++)if(a[k]!=b[k]){ ls[k]=b[k]?pen[256+k]?pen[256+k]:255:0; if(b[k]&&!pen[256+k])getpen(256+k); if(pen[256+k]){ if(!w)copwait(y),w=1; copcol(pen[256+k],b[k]); } } }
static void copend(void){
    /* la imagen puede verse varios cuadros: bajo la ultima linea vuelven los colores de la primera franja */
    if(curpal!=(s32)sg[0].pal){ const u16*x=tpal[curpal],*y=tpal[sg[0].pal]; copwait(257); for(u32 k=0;k<16;k++)if(x[k]!=y[k]&&pen[256+k])copcol(pen[256+k],y[k]); }
    *cp++=0xffff;*cp++=0xfffe;
    /* colores que cambian: van con esta imagen. Los que parte el copper vuelven a su valor de arriba */
    u32 n=0; const u16*t0=tpal[sg[0].pal];
    static u32 partido; if(ntp>1||partido)for(u32 k=0;k<16;k++)if(pen[256+k])pdirty[pen[256+k]]|=1;
    partido=ntp>1;
    for(u32 p=1;p<=npen;p++)if(pdirty[p]){ pdirty[p]=0; pch[back][n].p=p; u16 c=pcol[p]; if(powner[p]>=256&&powner[p]<272)c=t0[powner[p]-256]; rgb(c,&pch[back][n].hi,&pch[back][n].lo); n++; }
    npch[back]=n; }
static void segcols(void){ copbegin(back); cwrap=0; curpal=sg[0].pal; for(u32 i=1;i<nsg;i++)segpal(&sg[i],sg[i].y); copend(); }
void render(void){
    if(!nsg)return;
    /* triple bufer: una imagen se ve, otra la termina el blitter (o espera su turno) y esta se prepara en la tercera */
    back=0; while(back==front||back==ultima)back++;
    pal_update(); if(GVAR(BSS0+0xca4)==9)vist[back]=0;      /* el motor nativo puede dejarla a medias */
    { const u16*b=tpal[sg[0].pal]; for(u32 k=0;k<16;k++)ls[k]=b[k]?pen[256+k]?pen[256+k]:255:0; }     /* el cuadro anterior pudo acabar con la paleta de otra franja */
    if(native())return;
    while(bq_run); while(ready>=0);
    e1ok=0; for(u32 i=0;i<PROWS*PCOLS;i++)((u32*)sig[back])[i]=0; for(u32 i=0;i<4;i++)hsig[back][i]=0;
    splane(256); vx=32; vy=16; copbegin(back); cwrap=0; curpal=sg[0].pal;
    u32 i=0; const struct seg*s=sg;
    for(u32 y=0;y<256;y++){
        while(i+1<nsg&&sg[i+1].y<=y){ i++; s=&sg[i]; segpal(s,y); }
        rowline(s,y);
        if((y&7)==7)ochol(y-7); }
    vist[back]=1;
    copend(); ultima=back; ready=back; }
