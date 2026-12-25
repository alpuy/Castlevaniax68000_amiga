/* Sonido: del YM2151 y los ADPCM que maneja KMDRV a Paula.
 * Tres voces FM suenan directas (el tono es el periodo de Paula) y las demas se mezclan por software en la cuarta; la
 * percusion y las voces digitales le quitan la suya a una de las directas mientras duran. Cada onda es un ciclo exacto del sonido FM con las envolventes de ese instante, y se rehace cuando los
 * moduladores cambian de nivel. */
#include "eng.h"
#include "sinttab.h"
s16 sint_sin[1024]; static u16 sint_amp[1024];
u8 opm[256],ochg[8],okey[16];         /* registros, cambios por canal, teclas y, detras, las que acaban de bajar */
#define okon (okey+8)
#define AUD(v) ((volatile u16*)(0xdff0a0+(v)*16))
extern u32 opgen(s16*dst,const s16*mod,u32 n,u32 step,u32 amp,u32 add,u32 ph),opfb(s16*dst,s16*last,u32 n,u32 step,u32 amp,u32 sh,u32 ph);   /* fase de 16 bits; devuelven la final */
extern void mixv(s8*dst,const s8*w,u32 width,u32*phase,u32 inc,u32 n,u32 add);
extern void k_call(u32 f,u32 d0);
#define MIXN 92
#define MIXP 315                                /* 3546895/315/92 = 122,39 pasos por segundo: medio KMDRV cada uno (244,1) */
#define MIXR 11260
#define CLK 3546895u
#define WMAX 128
#define NMAX 256
#define NC 8
struct op { u16 lev,ref; u8 st,ar,dr,sr,rr,tl,mul,dt2; u16 sl; };      /* lev: atenuacion en 1/64 de paso */
struct ch { struct op o[4]; u8 alg,fb,on,dirty,slot,pan,dup; s16 last[2]; u32 note,freq;     /* note: Hz*256 de la nota; freq: Hz*256 del ciclo */
    u8 lg,sh,vol,g2; u16 cref,score; u8 tog; s8*w; u32 ph; u8 mv,nz; s8 mw[WMAX]; u16 oph[4]; };
static struct ch cs[NC]; static s8*chipw[NC][2],*mixb[2],*pcmb[3],*sil; static u8 pbi; static u8 owner[3]={255,255,255};
u32 sndt,sndclip; u8 half,mixi,sndoff; u8 gain=3,nmix=4;
static const u8 carr[8]={8,8,8,8,10,14,14,15};  /* portadoras: M1 C1 M2 C2 = bits 0-3 */
static s8 mixf[MIXN+4] __attribute__((aligned(4)));
static s16 b1[NMAX],b2[NMAX],bo[NMAX];

static void synth_init(void){
    for(u32 i=0;i<1024;i++){ s16 v=sint_s4[i&256?255-(i&255):i&255]; sint_sin[i]=i&512?-v:v; sint_amp[i]=i<900?(sint_a8[i&63]+(4u<<(i>>6)))>>(3+(i>>6)):0; }
    s8*p=(s8*)(chipbase+0x1cb000); for(u32 i=0;i<0x2000/4;i++)((u32*)p)[i]=0;
    for(u32 c=0;c<NC;c++)for(u32 k=0;k<2;k++){chipw[c][k]=p;p+=NMAX;}
    for(u32 k=0;k<2;k++){mixb[k]=p;p+=96;} for(u32 k=0;k<3;k++){pcmb[k]=p;p+=96;} sil=p;
    for(u32 c=0;c<NC;c++){ cs[c].slot=255; cs[c].w=sil; cs[c].lg=5; for(u32 k=0;k<4;k++){cs[c].o[k].lev=1023*64;cs[c].o[k].st=3;} ochg[c]=7; }
    HWR(0x96)=0x000f; HWR(0x9e)=0x00ff;
    for(u32 v=0;v<4;v++){ volatile u16*a=AUD(v); *(volatile u32*)a=(u32)(v==3?mixb[0]:sil); a[2]=v==3?MIXN/2:16; a[3]=v==3?MIXP:400; a[4]=v==3?64:0; }
    HWR(0x96)=0x820f; }

/* registros nuevos: grupos de operadores M1,M2,C1,C2 en el chip */
static void pitch(struct ch*c,u32 n){ u32 k=opm[0x28+n],f=sint_f[(k&15)>14?15*64-1:(((k&15)-(k>>2&3))<<6)+(opm[0x30+n]>>2)]; u32 o=k>>4&7; c->note=o>4?f<<(o-4):f>>(4-o); }
static void params(struct ch*c,u32 n){
    static const u8 of[4]={0,16,8,24};
    u8*r=opm+n; u32 v=r[0x20]; c->alg=v&7; c->fb=v>>3&7; c->pan=v>>6;
    u32 kc=(r[0x28]&0x7f)>>2;
    for(u32 k=0;k<4;k++){ struct op*o=&c->o[k]; u8*q=r+of[k]; u32 ks=kc>>(3-(q[0x80]>>6));
        #define RT(x) ({ u32 z=(x); z?(z*2+ks>63?63:z*2+ks):0; })
        o->mul=q[0x40]&15; o->dt2=q[0xc0]>>6; o->tl=q[0x60]&127; o->ar=RT(q[0x80]&31); o->dr=RT(q[0xa0]&31); o->sr=RT(q[0xc0]&31);
        o->rr=RT((q[0xe0]&15)*2+1); u32 s=q[0xe0]>>4; o->sl=(s==15?31:s)*32; } }
static void env(struct op*o,u32 key){
    u32 l=o->lev;
    if(!key){ o->st=3; l+=sint_dec[o->rr]; }
    else if(o->st==0){ l=l*sint_att[o->ar]>>16; if(l<4*64){l=0;o->st=1;} }
    else if(o->st==1){ l+=sint_dec[o->dr]; if(l>=(u32)o->sl<<6){ o->st=2; if(l>((u32)o->sl<<6)+2048)l=(u32)o->sl<<6; } }
    else l+=sint_dec[o->sr];
    o->lev=l>1023*64?1023*64:l; }
#define ATT(o) ({ u32 a_=((o)->lev>>6)+((o)->tl<<3); a_>1023?1023:a_; })

static const u8 pdiv[16]={1,2,4,6,8,10,12,14,16,18,20,22,24,26,28,30};
static u32 cyc(struct ch*c){ return c->note*c->g2>>1; }
/* calcula la onda de un ciclo del canal */
static void wave(struct ch*c,u32 nmax){
    static const u16 d2[4]={256,362,402,443};
    u32 A[4],m[4],ph[4]={0,0,0,0},g=0,dt=0; u32 car=carr[c->alg];
    for(u32 k=0;k<4;k++){ struct op*o=&c->o[k]; u32 a=ATT(o); o->ref=a; A[k]=sint_amp[a]; if(A[k]<6&&!(car>>k&1))A[k]=0;
        m[k]=pdiv[o->mul]; if(A[k]>5){ dt|=o->dt2; u32 x=m[k],y=g; while(y){u32 t=x%y;x=y;y=t;} g=x; } }
    if(!g)g=2; for(u32 k=0;k<4;k++)m[k]=A[k]>5?m[k]/g:1;
    c->g2=g; u32 f=cyc(c),n,st[4];
    /* realimentacion fuerte = ruido (platos, golpes) y operadores desafinados: no hay ciclo que repetir, se genera seguido */
    c->nz=dt||(c->fb>4&&(u32)A[0]*2>>(10-c->fb)>700);
    if(c->nz){ n=222; for(u32 k=0;k<4;k++){ u32 x=f*m[k]; x=(x>>4)*d2[c->o[k].dt2]>>4; if(x>3000000)x=3000000; st[k]=x*1230>>16; ph[k]=c->oph[k]; } c->freq=~0u; c->lg=0; }
    else { c->freq=f; u32 lg=5; while((1u<<lg)<nmax&&(f<<(lg+1)>>8)<20000)lg++; while(lg>2&&(f<<lg>>8)>20000)lg--;
        n=1<<lg; c->lg=lg; for(u32 k=0;k<4;k++)st[k]=(65536>>lg)*m[k]; }
    #define G(d,mm,k,ad) ph[k]=opgen(d,mm,n,st[k],A[k],ad,ph[k])
    if(A[0]) ph[0]=opfb(b1,c->last,n,st[0],A[0],c->fb?10-c->fb:16,ph[0]); else for(u32 i=0;i<n;i++)b1[i]=0;
    const s16*m1=A[0]?b1:0;
    switch(c->alg){
    case 0: G(b2,m1,1,0); G(b2,b2,2,0); G(bo,b2,3,0); break;
    case 1: G(b1,0,1,1); G(b2,b1,2,0); G(bo,b2,3,0); break;
    case 2: G(b2,0,1,0); G(b1,b2,2,1); G(bo,b1,3,0); break;
    case 3: G(b2,m1,1,0); G(b2,0,2,1); G(bo,b2,3,0); break;
    case 4: G(bo,m1,1,0); G(b2,0,2,0); G(bo,b2,3,1); break;
    case 5: G(bo,m1,1,0); G(bo,m1,2,1); G(bo,m1,3,1); break;
    case 6: G(bo,m1,1,0); G(bo,0,2,1); G(bo,0,3,1); break;
    default: for(u32 i=0;i<n;i++)bo[i]=b1[i]; G(bo,0,1,1); G(bo,0,2,1); G(bo,0,3,1); }
    for(u32 k=0;k<4;k++)c->oph[k]=ph[k];
    u32 pk=0; for(u32 i=0;i<n;i++){ s32 v=bo[i]; if(v<0)v=~v; pk|=v; }
    u32 sh=0; while(pk>>sh>127)sh++; c->sh=sh;
    c->tog^=1; s8*w=chipw[c-cs][c->tog]; for(u32 i=0;i<n;i++)w[i]=bo[i]>>sh; c->w=w;
    u32 cr=1023; for(u32 k=0;k<4;k++)if(car>>k&1&&c->o[k].ref<cr)cr=c->o[k].ref; c->cref=cr; c->dirty=0; c->mv=255; }

/* volumen 0..64 con la envolvente actual de las portadoras; tambien mide cuanto ha envejecido la onda */
static void level(struct ch*c){
    u32 car=carr[c->alg],cr=1023,s=0; for(u32 k=0;k<4;k++){ u32 a=ATT(&c->o[k]);
        if(car>>k&1){ if(a<cr)cr=a; } else { u32 r=c->o[k].ref,d=a>r?a-r:r-a,lo=a<r?a:r; if(lo<560)s+=d; } }
    s32 d=(s32)cr-c->cref; c->score=c->nz?3000:s+(d<-64?-d:0);
    u32 v=0; if(cr<700){ u32 full=(u32)gain<<(c->sh>6?6:c->sh)>>2;
        u32 a=d>=0?sint_amp[d>1023?1023:d]:8191; v=(full*a>>13); if(!v&&cr<560)v=1; if(v>64){v=64;sndclip++;} }
    c->vol=v; }

/* ---- ADPCM (MSM6258): se descomprimen al arrancar, a la frecuencia de la mezcla ---- */
struct smp { const u8*src; u32 fast; s8*d; u32 n; }; static struct smp sm[160]; static u32 nsm; static s8*pcmtop;
static const s8*pcmp; static u32 pcmn; u32 pcmcount;
static void decode(const u8*b,const u8*end,u32 fast){
    static struct { s16 e; u16 nx; } tr[49*16]; if(!tr[0].e){ static const s8 ix[8]={-1,-1,-1,-1,2,4,6,8}; u32 v=16<<16;       /* paso y muestra de 4 bits -> salto y paso siguiente */
        for(s32 i=0;i<49;i++){ s32 t=v>>16; v=v/10*11; for(u32 n=0;n<16;n++){ s32 e=t>>3,k=i+ix[n&7]; if(n&1)e+=t>>2; if(n&2)e+=t>>1; if(n&4)e+=t; if(k<0)k=0; if(k>48)k=48; tr[i*16+n].e=n&8?-e:e; tr[i*16+n].nx=k*16; } } }
    if(nsm>=160||b+4>end)return; for(u32 i=0;i<nsm;i++)if(sm[i].src==b&&sm[i].fast==fast)return;
    u32 ln=*(const u32*)b; if(ln>65535)ln=65535; if(ln>(u32)(end-b-4))ln=end-b-4; if(ln<16)return;
    struct smp*q=&sm[nsm++]; q->src=b; q->fast=fast; s8*d=q->d=pcmtop; const u8*s=b+4,*se=s+ln;
    s32 x=0,x1=0,x2=0; u32 i=0;
    #define SAT(v) ({ s32 v_=(v); v_>127?127:v_<-128?-128:v_; })
    #define NIB(n) { u32 k=i+(n); x+=tr[k].e; i=tr[k].nx; if(x>2047)x=2047; else if(x<-2048)x=-2048; }
    if(fast){ u16 ph=0; const u16 inc=(MIXR<<16)/15625;      /* salida por cada muestra de entrada, 1/65536 */
        #define OUT { u16 o=ph; ph+=inc; if(ph<o)*d++=SAT((x2+x1+x1+x)>>5); x2=x1; x1=x; }
        while(s<se){ u32 c=*s++; NIB(c&15) OUT NIB(c>>4) OUT } }
    else { u16 ph=0; const u16 inc=((u32)(MIXR*2-15625)<<16)/15625;
        #define OUT2 { u16 o=ph; ph+=inc; if(ph<o)*d++=SAT((x1+x)>>4); *d++=SAT(x>>3); x1=x; }
        while(s<se){ u32 c=*s++; NIB(c&15) OUT2 NIB(c>>4) OUT2 } }
    u32 n=d-q->d,f=n<200?n:200; for(u32 k=0;k<f;k++){ s8*z=d-1-k; *z=*z*(s32)k/(s32)f; }
    q->n=n; pcmtop=d; }
static void pcm_play(const u8*b,u32 fast){
    struct smp*q=0; for(u32 i=0;i<nsm;i++)if(sm[i].src==b){ q=&sm[i]; if(q->fast==fast)break; }
    pcmn=0; if(q){ pcmp=q->d; pcmn=q->n; pcmcount++; } }

static void synth(void){
    sndt++; *(volatile u32*)AUD(3)=(u32)mixb[mixi]; mixi^=1;       /* mezcla: el bufer preparado en el paso anterior sale ahora */
    half^=1; struct ch*worst=0;
    for(u32 i=0;i<NC;i++){ if((i&1)!=half&&!okon[i])continue;
        struct ch*c=&cs[i]; u32 k=okey[i],z=ochg[i];
        if(z){ ochg[i]=0; if(z&2||z&1)params(c,i); if(z&1){ pitch(c,i); if(c->g2&&!c->nz){ u32 o=c->freq; c->freq=cyc(c); if(c->freq>o*2-o/4||c->freq<o/2+o/8)c->dirty=1; } } if(z&4)c->dirty=1; }
        if(okon[i]){ u32 a=okon[i]; okon[i]=0; k|=a; for(u32 j=0;j<4;j++)if(a>>j&1){ c->o[j].st=0; if(c->o[j].ar>=60){c->o[j].lev=0;c->o[j].st=1;} } c->on=1; c->dirty=2; c->last[0]=c->last[1]=0; }
        if(!c->on)continue;
        for(u32 j=0;j<4;j++)env(&c->o[j],k>>j&1);
        if(c->dirty==2||c->nz)wave(c,WMAX);
        level(c);
        if(!c->vol&&!k){ c->on=0; if(c->slot<3){owner[c->slot]=255;c->slot=255;} continue; }
        if(c->dirty)c->score=2000;
        if(c->score>48&&!c->nz&&(!worst||c->score>worst->score))worst=c; }
    if(worst){ wave(worst,WMAX); level(worst); }
    /* voces dobladas (la misma nota desafinada un poco): suena una, mas fuerte */
    u8 vol[NC]; u32 non=0; for(u32 i=0;i<NC;i++){ cs[i].dup=0; vol[i]=cs[i].on&&cs[i].pan?cs[i].vol:0; if(vol[i])non++; }
    if(non>5)for(u32 i=0;i<NC;i++)if(vol[i]&&!cs[i].nz)for(u32 j=0;j<NC;j++)if(j!=i&&vol[j]&&!cs[j].nz&&!cs[j].dup&&vol[j]<=vol[i]){
        u32 a=cs[i].freq,b=cs[j].freq,d=a>b?a-b:b-a; if(d<=a>>6){ cs[j].dup=1; u32 v=vol[i]+(vol[j]>>1); vol[i]=v>64?64:v; vol[j]=0; } }
    /* reparto: las mas agudas directas, el resto a la mezcla */
    for(u32 v=0;v<3;v++)if(owner[v]!=255&&!vol[owner[v]]){ cs[owner[v]].slot=255; owner[v]=255; }
    u32 nd=pcmn?2:3; if(nd==2&&owner[2]!=255){ cs[owner[2]].slot=255; owner[2]=255; }
    for(u32 i=0;i<NC;i++){ struct ch*c=&cs[i]; if(!vol[i]||c->slot<3)continue;
        u32 b=255; for(u32 v=0;v<nd;v++)if(owner[v]==255){b=v;break;}
        if(b==255){ u32 lo=c->freq/2; for(u32 v=0;v<nd;v++){ struct ch*o=&cs[owner[v]]; if(!o->nz&&o->freq<lo){lo=o->freq;b=v;} } if(b!=255)cs[owner[b]].slot=255; }
        if(b!=255){ owner[b]=i; c->slot=b; } }
    /* percusion: bloques de un paso, con tres bufers porque la voz no va en fase con la mezcla */
    if(pcmn){ volatile u16*a=AUD(2); s8*b=pcmb[pbi]; if(++pbi>2)pbi=0; u32*o=(u32*)b; const u32*q=(const u32*)pcmp; u32 n=pcmn<MIXN?pcmn>>2:MIXN/4,i=0;
        for(;i<n;i++)*o++=*q++; for(;i<MIXN/4;i++)*o++=0; pcmp+=MIXN; pcmn=pcmn>MIXN?pcmn-MIXN:0; *(volatile u32*)a=(u32)b; a[2]=MIXN/2; a[3]=MIXP; a[4]=64; }
    for(u32 v=0;v<nd;v++){ volatile u16*a=AUD(v); if(owner[v]==255){a[4]=0;continue;}
        struct ch*c=&cs[owner[v]]; u32 p=c->nz?260:c->freq<<c->lg?(CLK<<8)/(c->freq<<c->lg):65535; if(p<124)p=124; if(p>65535)p=65535;
        *(volatile u32*)a=(u32)c->w; a[2]=c->nz?111:1<<(c->lg-1); a[3]=p; a[4]=vol[owner[v]]; }
    /* mezcla por software, normalizada para que no desborde */
    u8 mx[NC]; u32 nm=0,sum=0,cap=64;
    for(u32 i=0;i<NC;i++)if(vol[i]&&cs[i].slot==255&&!cs[i].nz)mx[nm++]=i;
    while(nm>nmix){ u32 q=0; for(u32 i=1;i<nm;i++)if(vol[mx[i]]<vol[mx[q]])q=i; mx[q]=mx[--nm]; }
    for(u32 i=0;i<nm;i++)sum+=vol[mx[i]];
    if(!nm)for(u32 i=0;i<MIXN/4;i++)((u32*)mixf)[i]=0;
    for(u32 i=0;i<nm;i++){ struct ch*c=&cs[mx[i]]; u32 v=vol[mx[i]],n=1<<c->lg; if(sum>cap)v=v*cap/sum;
        if(c->mv!=v){ c->mv=v; for(u32 j=0;j<n;j++)c->mw[j]=c->w[j]*(s32)v>>6; }
        mixv(mixf,c->mw,c->lg,&c->ph,c->freq*1490u,MIXN,i); }     /* 2^32/(256*11260) */
    u32*o=(u32*)mixb[mixi]; const u32*q=(const u32*)mixf; for(u32 i=0;i<MIXN/4;i++)*o++=*q++; }

/* ---- KMDRV ---- */
#define KV(a) (*(volatile u32*)(FB+KMD+(a)))
#define KB(a) (*(volatile u8*)(FB+KMD+(a)))
static volatile u8 cq[32]; static volatile u32 cqw,cqr; u16 sndlog[64]; u32 sndn;
void snd_cmd(u32 c){ sndlog[sndn++&63]=c; if(cqw-cqr<32){ cq[cqw&31]=c; cqw++; } }
extern u8*ffile(const char*n,u32*len);
void snd_step(void){
    while(cqr!=cqw){ u8 c=cq[cqr&31]; cqr++; k_call((u32)FB+KMD+0x1976,c); }
    for(u32 i=0;i<2;i++){ k_call((u32)FB+KMD+0x23ec,0);
        volatile u8*stop=P8(S_SND+0xc7); if(*stop==0x10){ *stop=0; pcmn=0; }
        u32 a=KV(0x1764); if(a){ KV(0x1764)=0; pcm_play((u8*)a,KB(0x16f6)); } }
    if(sndoff){ HWR(0x96)=0xf; return; }
    synth(); }
void snd_init(void){
    static const struct { u16 v; char n[14]; } t[]={{0x171c,"ADPCM_BG.DAT"},{0x1720,"ADPCM_SE.DAT"},{0x1724,"ADPCM_01.DAT"},{0x1728,"SOUND_BG.DAT"},{0x172c,"SOUND_SE.DAT"},{0x1730,"TABLE_BG.DAT"},{0x1738,"VOICE_SE.DAT"},{0x175c,"VOICE_BG.DAT"},
        {0x173c,"ADPCM_01.DAT"},{0x1740,"ADPCM_01.DAT"},{0x1744,"ADPCM_01.DAT"},{0x1748,"ADPCM_04.DAT"},{0x174c,"ADPCM_05.DAT"},{0x1750,"ADPCM_06.DAT"},{0x1754,"ADPCM_06.DAT"},{0x1758,"ADPCM_08.DAT"}};
    u32 l; pcmtop=(s8*)ffile(0,&l);
    for(u32 i=0;i<sizeof t/sizeof*t;i++){ u8*f=ffile(t[i].n,&l); KV(t[i].v)=(u32)f; if(t[i].n[0]!='A')continue;
        u32 n=*(u32*)f/4; for(u32 k=0;k<n;k++){ u32 o=((u32*)f)[k]; if(o&1||o>=l)continue; if(i==1){ decode(f+o,f+l,0); if(k==2)decode(f+o,f+l,1); } else decode(f+o,f+l,1); } }
    k_call((u32)FB+KMD+0x2210,0); synth_init(); }
