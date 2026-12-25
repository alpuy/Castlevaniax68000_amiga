/* Imagen, motor nativo de las fases (incluido desde video.c).
 * Cada imagen es un mapa de bits entrelazado mayor que la pantalla que el hardware desplaza. Solo se rehacen las celdas de 16x16
 * cuyo contenido cambia, y lo hace el blitter con una cola por interrupciones: fondo desplazado, frente con mascara y sprites (BOBs).
 * La CPU convierte a planos lo que el juego escribe en su VRAM (una vez) y compone solo las celdas translucidas o con tres capas. */
#define PCOLS 40
#define PROWS 20
#define FRP ((u8*)chipbase+0xa8000)             /* frente: 512x512, 64 bytes por plano */
#define FMP ((u8*)chipbase+0xe8000)             /* su mascara, repetida en los 8 planos */
#define BGP ((u8*)chipbase+0x128000)            /* fondo: 528x512 (una columna repetida) */
#define TXP ((u8*)chipbase+0x16a000)            /* texto: 1040x256 */
#define NBOB 152
#define HUDM ((u8*)chipbase+0x1ae000)           /* marcador sin sprites */
#define APAR(i) ((u8*)chipbase+0x1b3000+(i)*0x2800)     /* 40 celdas que la CPU hace aparte, con el paso de la imagen */
#define BOBP ((u8*)chipbase+0x1b8000)           /* NBOB BOBs: 256 bytes de dibujo y 256 de mascara */
/* Fondos de fichas en planos, como anillos de 528x256 (la fila de fichas r esta en la r&31), con mascara. Modo 1 (fichas detras del
 * frente): el fondo 0 y su mascara ocupan BGP y el fondo 1, TXP. Modo 2 (fichas delante): los dos fondos juntos en TXP. El texto, si
 * hace falta en esos modos, lo pone la CPU */
#define RING 0x21000
/* Modo 1: el frente tambien es un anillo (512x256) y quedan 6 mas: fondo 0, fondo 1 (con mascaras), texto y el
 * fondo 1 ya puesto sobre el texto, que sirve mientras no se muevan uno respecto a otro */
#define FMD (pmode==1?0x20000:FMP-FRP)          /* de dibujo a mascara del frente */
#define M1(i) ((u8*)chipbase+0xe8000+(i)*RING)
static u32 pmode,imgn;
extern u8 gdirty[2048]; extern void markall(void);
extern void c2p16(const u8*ck,u8*d,u32 ps,u32 rs,u16*mk);
struct bq { u32 con,fl,c,b,a,d; u16 mc,mb,ma,md; u16 size,pad; } __attribute__((packed,aligned(2)));
extern struct bq *bq_rd,*bq_wr,bqbuf[]; extern volatile u8 bq_run; extern void bq_kick(void);
static struct bq*bqw;                           /* donde se apunta: la cola de esta imagen se prepara mientras el blitter hace la anterior */
static u32 bqn;
static void bq_va(void){ while(bq_run); bq_rd=bqbuf+bqn*1500; bq_wr=bqw; bq_kick(); }      /* la lanza */
static void bq_mas(void){ bq_wr=bqw; bq_kick(); }
static u32 stamp[2048],tstamp[1024],tsum[1024]; static u8 kind[2048],tnz[16]; static u32 scnt;
static u32 sig[3][PROWS][PCOLS]; static u32 hsig[3][4];
static s32 wx,wy,lgx,lgy,cx0,cy0; static u32 fp1=9; static s32 e1ok;
u32 e1fl,e1on=1,e1frames,e1cpu,e1blits;              /* para las pruebas */
static u8 ls1[256],zseen[256]; static u32 lsver,zpend,lspal,pgen[16];        /* lspal: paletas de sprites y fichas con algun color que aparece o desaparece */
static u8 bobk[16384]; static u16 bkey[256]; static u32 bpst[256],bused[256]; static u8 bempty[256],bhole[256]; static u32 hole,holes; static u32 bnext;
#define psnap ((u32(*)[32])P8(0x98000))         /* hueco tras S_VEC */
static u32 pst[256],pchk[256];
#define FC P8(CAPAS)                            /* frente en plumas, 512x512 */
#define TXC P8(CAPAS+0x40000)                   /* texto, 1024x256 */
#define BC(l) P8(CAPAS+0x80000+(l)*0x40000)     /* fondos de fichas, 512x512 */
#define NOIN __attribute__((noinline))
#define GC P8(CAPAS+0x100000)                    /* pagina grafica de detras, 512x512 */
extern void c2p_blk(u8*c,u8*p,u32 n,u32 g,u32 skip);
extern void ovr(u8*d,const u8*s,u32 n),cpyl(u8*d,const u8*s,u32 n); extern u32 c2pskip;
static u32 tkey[2][4096];                       /* lo que hay en cada ficha de BC */
static u32 rvn; static u16 tgen=1; static u32 pmgen; static u32 rv[2][64],pin[2][64][2],ovs[32]; static s32 rtx[2][64]; static u8 own[2][32]; static u32 ovc[2][64][2];     /* por fila: version, dibujos que usa, columna desde la que se reviso */
/* fichas ya convertidas, por contenido: las animadas repiten las mismas una y otra vez. En el hueco que deja la sombra de PCG */
struct tc { u32 key,mh; u16 gen; u8 nz,op; u32 ck[16]; u8 pl[64]; };
#define NTC 2048
#define TC ((struct tc*)P8(0xb0000))
#define PK(i) P32(0xf6000+(i)*0x2000)           /* que ficha hay en cada sitio de los anillos */
#define PMK(i) P32(0xfa000+(i)*0x2000)                        /* y que mascara */
static u8 cc[256] __attribute__((aligned(4))); static u16 mk[16];

static void e1_sigs(void){ for(u32 i=0;i<3*PROWS*PCOLS;i++)((u32*)sig)[i]=0; }
static u32 tow[16][32];                         /* modo 1: sello del texto que hay en cada sitio de su anillo */
static void bob_flush(void){ pmgen+=0x01000193; for(u32 i=0;i<8192;i++)((u32*)tkey)[i]=0; tgen++; if(!tgen){ tgen=1; for(u32 i=0;i<NTC;i++)TC[i].gen=0; } for(u32 i=0;i<4096;i++)PK(0)[i]=0; for(u32 i=0;i<4096;i++)PMK(0)[i]=2; for(u32 i=0;i<512;i++)((u32*)tow)[i]=0; for(u32 i=0;i<128;i++)((s32*)rtx)[i]=-1; for(u32 i=0;i<32;i++)ovs[i]=0; for(u32 i=0;i<16384;i++)bobk[i]=0; for(u32 i=0;i<256;i++)bkey[i]=0,bused[i]=0; }
static void palflush(u32 m){                    /* solo lo pintado con esas paletas */
    for(u32 p=0;p<16;p++)if(m>>p&1)pgen[p]+=0x9E3779B0u; for(u32 i=0;i<128;i++)((s32*)rtx)[i]=-1;
    for(u32 i=0;i<NBOB;i++)if(bpst[i]&&m>>(bkey[i]>>8&15)&1){ if(bobk[bkey[i]]==i+1)bobk[bkey[i]]=0; bpst[i]=0; } }
static void text_flush(void){ for(u32 i=0;i<16;i++)tnz[i]=0; for(u32 i=0;i<1024;i++)tstamp[i]=0; }
void e1_flush(void){ markall(); text_flush(); bob_flush(); e1_sigs(); e1ok=0; for(u32 i=0;i<12;i++)((u32*)hsig)[i]=0;
    for(u32 i=0;i<256;i++){ ls1[i]=palc[256+i]?255:0; zseen[i]=0; } ls1[0]=palc[256]?255:0; }
static void ls1_change(u32 k,u16 c){            /* cambia el color k de sprites o texto */
    if(!c&&k>15&&ls1[k])zpend=1;
    if(c&&!ls1[k]){ ls1[k]=255; if(zseen[k]){ zseen[k]=0; lsver|=k<16?3:1; lspal|=1u<<(k>>4); } } }
static u32 remap,rmt; static u16 ztime[256];
static void e1_remap(u32 j){ if(j<256){ if(!remap)remap=1,rmt=frames; } else if(ls1[j-256]){ ls1[j-256]=255; lsver|=j<272?3:1; lspal|=1u<<(j-256>>4); } }     /* indice sin pluma propia que cambia de color */
static u16 tpor[16];                            /* colores de texto 0-15 en cualquier tramo de la zona de juego: el raster los cambia bajo el marcador */
static void ls1_zero(void){                     /* un color que se queda a 0 pasa a transparente (en un fundido, no enseguida) */
    for(u32 k=0;k<16;k++)tpor[k]=0;
    for(u32 i=1,l=99;i<nsg;i++)if(sg[i].pal!=l&&sg[i].y<254){ l=sg[i].pal; u32*a=(u32*)tpal[l],*b=(u32*)tpor; for(u32 k=0;k<8;k++)b[k]|=a[k]; }
    for(u32 k=0;k<16;k++)if(tpor[k])ls1_change(k,1);
    if(ls1[0]&&!tpor[0]){ ls1[0]=0; zseen[0]=1; lsver|=3; lspal|=1; }
    for(u32 k=frames&7;k<256;k+=8)if(ls1[k]){ if(k<16?tpor[k]:palc[256+k])ztime[k]=0; else if(++ztime[k]>5){ ztime[k]=0; ls1[k]=0; zseen[k]=1; lsver|=k<16?3:1; lspal|=1u<<(k>>4); } }
    static u32 uz; if(zpend&&frames-uz>4){ zpend=0; uz=frames; for(u32 k=16;k<256;k++)if(ls1[k]&&!palc[256+k]){ ls1[k]=0; zseen[k]=1; lsver|=1; lspal|=1u<<(k>>4); } } }      /* fuera del texto, a la vez y como mucho cada 5 cuadros */
static u32 lspen(u32 k){ if(ls1[k]==255){ u32 p=pen[256+k]; if(!p)p=getpen(256+k); return ls1[k]=p; } if(!ls1[k])zseen[k]=1; return ls1[k]; }

/* ---- conversiones ---- */
static u32 kindof(void){ u32 o=0,a=0xffffffff; for(u32 i=0;i<8;i++){ u32 v=((u32*)mk)[i]; o|=v; a&=v; } return !o?0:a==0xffffffff?2:1; }
static void gv2ck(const u16*s,u32 stride){
    u32*d=(u32*)cc;
    for(u32 r=0;r<16;r++,s+=stride/2){ const u32*q=(const u32*)s; u32 bad=0;
        for(u32 k=0;k<4;k++){ u32 a=q[k*2],b=q[k*2+1],v;
            if(!((a|b)&0xff00ff)){ d[k]=0; continue; }
            v=lg[a>>16&255]<<24|lg[a&255]<<16|lg[b>>16&255]<<8|lg[b&255]; d[k]=v; v=~v; bad|=(v-0x01010101)&~v&0x80808080; }
        if(bad){ for(u32 x=0;x<16;x++){ u32 v=s[x]&255; if(lg[v]==255)getpen(v); ((u8*)d)[x]=lg[v]; } }
        d+=4; } }
static u32 salto; static u16 fow[512];                            /* modo 1: celda que hay en cada sitio del anillo del frente */
static void conv(u32 pg,u32 g){
    u32 cy=g>>5,cx=g&31,i=pg<<10|g; if(salto&&pmode==1){ while(bq_run); salto=0; } gdirty[i]=0; gv2ck(P16(S_GV+pg*0x80000+cy*0x4000+cx*32),1024);
    stamp[i]=++scnt<<2|3;
    if(pg==fp1){ u32*q=(u32*)(FC+cy*8192+cx*16),*c=(u32*)cc; for(u32 r=0;r<16;r++,q+=128,c+=4){ q[0]=c[0];q[1]=c[1];q[2]=c[2];q[3]=c[3]; }
        u32 o=0; { const u32*g=P32(S_GV+pg*0x80000+cy*0x4000+cx*32); for(u32 r=0;r<16;r++,g+=256)for(u32 k=0;k<8;k++)o|=g[k]; } c2p16(cc,FRP+(pmode==1?cy&15:cy)*8192+cx*2,64,512,mk); fow[(cy&15)<<5|cx]=g; u32 k=kindof(); kind[i]=k|(o&0x10001?4:0);      /* 4: con indices impares, que se mezclan si hay translucidez */
        if(k==1){ u16*d=(u16*)(FRP+FMD+(pmode==1?cy&15:cy)*8192+cx*2); for(u32 r=0;r<16;r++){ u32 v=mk[r]; for(u32 p=0;p<8;p++){ *d=v; d+=32; } } } }
    else { u32*q=(u32*)(GC+cy*8192+cx*16),*c=(u32*)cc; for(u32 r=0;r<16;r++,q+=128,c+=4){ q[0]=c[0];q[1]=c[1];q[2]=c[2];q[3]=c[3]; }
        u8*d=BGP+cy*8448+cx*2; c2p16(cc,d,66,528,mk); if(!cx)c2p16(cc,d+64,66,528,mk); kind[i]=kindof(); } }
static u32 textsum(u32 g){ u32 s=1; for(u32 p=0;p<4;p++){ u16*t=P16(S_TV+p*0x20000+(g>>6)*2048+(g&63)*2); for(u32 r=0;r<16;r++,t+=64)s=(s<<1|s>>31)+*t; } return s; }
static void textconv(u32 g){
    u32 cy=g>>6,cx=g&63; u8*t=P8(S_TV+cy*2048+cx*2); u32*d=(u32*)cc; tsum[g]=textsum(g); tstamp[g]=++scnt;
    for(u32 r=0;r<16;r++,t+=128)for(u32 k=0;k<2;k++){ u32 a=t[k],b=t[0x20000+k],c=t[0x40000+k],e=t[0x60000+k];
        d[0]=xp[a][0]|xp[b][0]<<1|xp[c][0]<<2|xp[e][0]<<3; d[1]=xp[a][1]|xp[b][1]<<1|xp[c][1]<<2|xp[e][1]<<3; d+=2; }
    for(u32 i=0;i<256;i++)cc[i]=lspen(cc[i]);
    { u32*q=(u32*)(TXC+cy*16384+cx*16),*c=(u32*)cc; for(u32 r=0;r<16;r++,q+=256,c+=4){ q[0]=c[0];q[1]=c[1];q[2]=c[2];q[3]=c[3]; } }
    if(pmode){ u32 o=0; for(u32 i=0;i<64;i++)o|=((u32*)cc)[i]; if(o)tnz[g>>6]=1; return; }
    u8*q=TXP+cy*16640+cx*2; c2p16(cc,q,130,1040,mk); if(!cx)c2p16(cc,q+128,130,1040,mk); if(kindof())tnz[g>>6]=1; }
static u32 patstamp(u32 c){                     /* sello del dibujo c: depende solo de su contenido */
    if(pchk[c]!=frames+1){ pchk[c]=frames+1; u32*a=P32(S_PCG+0x8000+c*128),*b=psnap[c],i=0; while(i<32&&a[i]==b[i])i++; if(i<32||!pst[c]){ u32 h=1; for(i=0;i<32;i++){ b[i]=a[i]; h=(h^a[i])*0x9E3779B1u; h^=h>>15; } pst[c]=h|1; } }
    return pst[c]; }
#define BOBC P8(CAPAS+0x140000)                 /* los BOB en puntos, 256 x 256 bytes */
static void sprck(u32 at,s32 dx,s32 dy,u8*o){    /* pinta el sprite con atributo at en la celda o (16x16) desplazado */
    const u32*g=P32(S_PCG+0x8000+(at&255)*128); u32 hi=at>>4&0xf0;
    for(s32 j=0;j<16;j++){ s32 y=dy+j; if(y<0||y>15)continue; const u32*q=g+(at&0x8000?15-j:j);
        for(u32 k=0;k<2;k++){ u32 v=q[k*16]; if(!v)continue; s32 x=dx+((at&0x4000?1-k:k)<<3); if(x<=-8||x>=16)continue;
            for(s32 i=0;i<8;i++,v<<=4){ u32 w=v>>28; if(!w)continue; s32 xx=x+(at&0x4000?7-i:i); if((u32)xx<16){ u32 p=ls1[hi|w]; if(p==255||!p)p=lspen(hi|w); if(p)o[y*16+xx]=p; else hole=1; } } } } }
static s32 bobget(u32 at){                      /* BOB del sprite; -1 si no pinta nada */
    u32 c=at&255,key=c|(at>>8&15)<<8|(at>>14&3)<<12,st=patstamp(c),e=bobk[key];
    if(e){ e--; if(bpst[e]==st){ bused[e]=imgn; hole=bhole[e]; return bempty[e]?-1:(s32)e; } }
    else { u32 n=0; do{ if(++bnext>=NBOB)bnext=0; }while(bused[bnext]+1>=imgn&&++n<NBOB); e=bnext; if(bpst[e]&&bobk[bkey[e]]==e+1)bobk[bkey[e]]=0; bobk[key]=e+1; bkey[e]=key; }
    bpst[e]=st; bused[e]=imgn; for(u32 i=0;i<64;i++)((u32*)cc)[i]=0;
    hole=0; sprck(at,0,0,cc); bhole[e]=hole; u8*d=BOBP+e*512; c2p16(cc,d,2,16,mk); bempty[e]=!kindof(); cpyl(BOBC+e*256,cc,256);
    u32*m=(u32*)(d+256); for(u32 r=0;r<16;r++){ u32 v=mk[r]; v|=v<<16; *m++=v;*m++=v;*m++=v;*m++=v; }
    return bempty[e]?-1:(s32)e; }

/* ---- cola del blitter ---- */
static inline void bq(u32 con,u32 fl,const void*c,const void*b,const void*a,void*d,u32 mc,u32 mb,u32 ma,u32 md,u32 h,u32 w){
    struct bq*q=bqw; q->con=con;q->fl=fl;q->c=(u32)c;q->b=(u32)b;q->a=(u32)a;q->d=(u32)d;q->mc=mc;q->mb=mb;q->ma=ma;q->md=md;q->size=h<<9|w; bqw=q+1; e1blits++; }
/* copia desplazada: h filas de n celdas desde (X,Y) de un plano de bytes pb a d; libre: la palabra de la izquierda se puede ensuciar */
static u32 dpb=80;                              /* bytes por linea y plano del destino */
static void bshift(const u8*src,u32 pb,u32 X,u32 Y,u8*d,u32 h,u32 n,u32 libre){
    src+=Y*pb*8+(X>>4)*2; u32 s=X&15;
    if(!s)bq(0x09f00000,~0u,0,0,src,d,0,0,pb-2*n,dpb-2*n,h,n);
    else { u32 r=16-s,w=n+1; if(libre)bq(r<<28|0x09f00000,~0u,0,0,src,d-2,0,0,pb-2*w,dpb-2*w,h,w);
        else bq(0x07ca0000|r<<12,0x0000ffff,d-2,src,0,d-2,dpb-2*w,pb-2*w,0,dpb-2*w,h,w); } }

/* ---- composicion por CPU de una celda de pantalla (sx,sy puede empezar fuera) ---- */
static struct { s16 x,y; u16 at; u8 pr,cpu; } spl[128]; static u32 nspl;
static const struct seg*segof[256];
static u8 blk[16*(PCOLS*16)] __attribute__((aligned(4)));       /* un tramo de celdas, 16 lineas de n*16 puntos */
NOIN static void layer(const u8*base,u32 w,u32 hm,u32 X,u32 Y,u32 n,u32 W,u32 h,u8*d,u32 op){   /* rectangulo de n x h de una capa que da la vuelta */
    X&=w-1; u32 a=w-X; if(a>n)a=n;
    for(;h;h--,Y++,d+=W){ const u8*s=base+(Y&hm)*w; if(op){ ovr(d,s+X,a); if(n>a)ovr(d+a,s,n-a); } else { cpyl(d,s+X,a); if(n>a)cpyl(d+a,s,n-a); } } }
static u8 und[16*(PCOLS*16)] __attribute__((aligned(4)));       /* lo que hay detras del plano de sprites */
static void sprblk(u32 at,s32 dx,s32 dy,u8*o,s32 W){    /* sprite con recorte en el tramo */
    const u32*g=P32(S_PCG+0x8000+(at&255)*128); u32 hi=at>>4&0xf0;
    for(s32 j=0;j<16;j++){ s32 y=dy+j; if((u32)y>15)continue; const u32*q=g+(at&0x8000?15-j:j); u8*l=o+y*W;
        for(u32 k=0;k<2;k++){ u32 v=q[k*16]; if(!v)continue; s32 x=dx+((at&0x4000?1-k:k)<<3); if(x<=-8||x>=W)continue;
            for(s32 i=0;i<8;i++,v<<=4){ u32 w=v>>28; if(!w)continue; s32 xx=x+(at&0x4000?7-i:i); if((u32)xx<(u32)W){ u32 p=ls1[hi|w]; if(p==255||!p)p=lspen(hi|w); if(p)l[xx]=p; else if(holes)l[xx]=und[y*W+xx]; } } } } }
/* celdas act==4 de la columna c, m seguidas; sx,sy: pantalla; g: celda del frente */
NOIN static void runcpu(const struct seg*s,s32 sx,s32 sy,u32 m,const u8*F,u32 bg,u32 text,u32 tr,u32 oy,u32 ox,u8*dst){
    u32 W=m*16,pg[4],n=gorder(s,pg),ps=s->r1>>12&3,pt=s->r1>>10&3,pq=s->r1>>8&3; for(u32 i=0;i<W*4;i++)((u32*)blk)[i]=0;
    for(s32 k=2;k>=0;k--){
        if(pq==(u32)k){
            if(n>1)layer(GC,512,511,s->gx[pg[1]*4]+sx,s->gx[pg[1]*4+1]+sy,W,W,16,blk,k!=2);
            for(u32 c=0;c<m;c++){ u32 gy=oy&31,gx=ox+c&31; u8 kk=kind[pg[0]<<10|gy<<5|gx]; if(!kk)continue; u8*o=blk+c*16; const u8*f=FC+gy*8192+gx*16;
                if(!tr||!(kk&4)){ for(u32 y=0;y<16;y++,o+=W,f+=512)ovr(o,f,16); continue; }
                const u16*g=P16(S_GV+pg[0]*0x80000)+gy*8192+gx*16; u32 p0=pen[0]?pen[0]:getpen(0);
                const u16*b1=0; u32 X1=0,Y1=0; if(n>1){ b1=P16(S_GV+pg[1]*0x80000); X1=s->gx[pg[1]*4]+sx+c*16; Y1=s->gx[pg[1]*4+1]+sy; }
                if(!b1){ for(u32 y=0;y<16;y++,g+=512,o+=W){ const u16*q=g; u8*z=o,*ze=o+16; do{ if(!*(u32*)q){ q+=2; z+=2; continue; }      /* lo normal: sin segunda pagina */
                        for(u32 i=2;i;i--,z++){ u32 v=*q++&255,p; if(!v)continue; if(!(v&1)){ p=lg[v]; *z=p==255?getpen(v):p; continue; }
                            u32 a=pen[v^1]; if(!a)a=v==1?p0:getpen(v^1); p=blend[a<<8|*z]; *z=p?p:getblend(a,*z); } }while(z<ze); } continue; }
                for(u32 y=0;y<16;y++,Y1++,g+=512,o+=W){ for(u32 x=0;x<16;x++){ u32 v=g[x]&255; if(!v)continue;
                    if(!(v&1)){ u32 p=lg[v]; o[x]=p==255?getpen(v):p; continue; }
                    u32 a=v&~1u; a=a?pen[a]?pen[a]:getpen(a):p0; u32 b=o[x]; if(b1){ u32 w=b1[(Y1&511)*512+((X1+x)&511)]&255; if(w)b=pen[w]?pen[w]:getpen(w); } { u32 z=blend[a<<8|b]; o[x]=z?z:getblend(a,b); } } } } }
        if(pt==(u32)k&&text)for(s32 y=0;y<16;){ s32 yy=sy+y; const struct seg*q=segof[yy<32?32:yy>255?255:yy]; s32 z=y+1; while(z<16&&segof[sy+z<32?32:sy+z>255?255:sy+z]->tx==q->tx)z++;
            layer(TXC,1024,255,q->tx+sx,sy+y,W,W,z-y,blk+y*W,k!=2); y=z; }
        if(ps==(u32)k&&s->r2&0x40&&s->bc&0x200){ u32 any=0; for(u32 c=0;c<m;c++)any|=F[c]; if(any&&holes)cpyl(und,blk,W*16);
            for(u32 pr=1;pr<4;pr++){ if(any)for(u32 i=0;i<nspl;i++)if(spl[i].pr==pr){ s32 dx=spl[i].x-sx,dy=spl[i].y-sy; if(dx>-16&&dx<(s32)W&&dy>-16&&dy<16){
                    s32 e; if(!holes&&(e=bobget(spl[i].at),1)){ if(e<0)continue; s32 x0=dx<0?0:dx,x1=dx+16>(s32)W?(s32)W:dx+16; const u8*f=BOBC+e*256+x0-dx; u8*o=blk+x0; s32 y=dy,y1=dy+16>16?16:dy+16; if(y<0)f+=-y*16,y=0; for(o+=y*W;y<y1;y++,o+=W,f+=16)ovr(o,f,x1-x0); }
                    else sprblk(spl[i].at,dx,dy,blk,W); } }
                if(pr==1&&s->bc&8&&bg&2)layer(BC(1),512,511,s->bx1+sx,s->by1+sy,W,W,16,blk,1); if(pr==2&&s->bc&1&&bg&1)layer(BC(0),512,511,s->bx0+sx,s->by0+sy,W,W,16,blk,1); } } }
    u32 c=0; c2pskip=W-16; if((u32)dst&2)c2p16(blk,dst,80,640,mk),c=1;
    if(m-c>1){ u32 g=(m-c)>>1; c2p_blk(blk+c*16,dst+c*2,16,g,W-g*32); c+=g*2; }
    if(c<m)c2p16(blk+c*16,dst+c*2,80,640,mk); c2pskip=0; }
#ifdef CENSO
u32 censo[8];
#endif
u32 e1tiles;
static u16 mapc[2][64][64]; static u8 nb[3][64][104],nf[3][64][104];     /* copia del mapa, fichas no vacias y opacas (con las primeras columnas repetidas); 2: los dos fondos juntos */
static void tcfin(struct tc*e){                 /* a partir de los puntos: vacia, opaca, planos y mascara */
    u32*o=e->ck,z=0,f=1; for(u32 j=0;j<16;j++){ u32 a=o[j]; z|=a; if((a-0x01010101)&~a&0x80808080)f=0; } e->nz=z!=0; e->op=f; if(!pmode)return;
    u32 m[2]; u8*d=e->pl; for(u32 j=0;j<8;j++,o+=2,d+=8){ u32 a=o[0],b=o[1],x;       /* transpuesta de 8x8 bits */
        if(a|b){ x=(a^a>>7)&0x00aa00aa; a^=x^x<<7; x=(b^b>>7)&0x00aa00aa; b^=x^x<<7;
            x=(a^a>>14)&0xcccc; a^=x^x<<14; x=(b^b>>14)&0xcccc; b^=x^x<<14;
            x=(a&0xf0f0f0f0)|(b>>4&0x0f0f0f0f); b=(a<<4&0xf0f0f0f0)|(b&0x0f0f0f0f); a=x; }
        d[0]=b;d[1]=b>>8;d[2]=b>>16;d[3]=b>>24;d[4]=a;d[5]=a>>8;d[6]=a>>16;d[7]=a>>24; a|=b; a|=a>>16; ((u8*)m)[j]=a|a>>8; }
    { e->mh=!(m[0]|m[1])?0:!~(m[0]&m[1])?1:((m[0]*0x9E3779B1u^m[1])*0x85EBCA6Bu)|4; } }
static inline struct tc*tcidx(u32 key){ return &TC[(key^key>>11^key>>22)&(NTC-1)]; }
NOIN static struct tc*tget(u32 key,u32 c){      /* ficha de 8x8 con atributo c */
    struct tc*e=tcidx(key); if(e->key==key&&e->gen==tgen)return e; e->key=key; e->gen=tgen; e1tiles++;
    u32*g=P32(S_PCG+0x8000+(c&255)*32); u32*o=e->ck; u8*L=ls1+(c>>4&0xf0);
    s32 st=1; if(c&0x8000)g+=7,st=-1;
    { static u32 us[8]; u32 u=0; for(u32 j=0;j<8;j++)us[j]=g[(s32)j*st]; for(u32 j=0;j<8;j++)for(u32 v=us[j];v;v<<=4)u|=1u<<(v>>28);       /* plumas al dia antes de pintar */
      u&=~1u; for(u32 w=1;u>>w;w++)if(u>>w&1&&(L[w]==255||!L[w]))lspen(L-ls1+w); }
    u32 z=L[0]; L[0]=0;      /* el indice 0 siempre es transparente */
    for(u32 j=0;j<8;j++,o+=2,g+=st){ u32 v=*g; if(!v){ o[0]=o[1]=0; continue; }
        #define NB(s) L[v>>(s)&15]
        if(c&0x4000){ o[0]=NB(0)<<24|NB(4)<<16|NB(8)<<8|NB(12); o[1]=NB(16)<<24|NB(20)<<16|NB(24)<<8|NB(28); }
        else { o[0]=NB(28)<<24|NB(24)<<16|NB(20)<<8|NB(16); o[1]=NB(12)<<24|NB(8)<<16|NB(4)<<8|NB(0); } }
    L[0]=z; tcfin(e); return e; }
static struct tc tvac;                          /* la vacia */
/* ficha que va en el sitio: k0 delante (atributo c0) y k1 detras (c1); 0: no hay */
static u32 pairkey(u32 k0,u32 n0,u32 k1,u32 n1){ return n0&1?(n1&&!(n0&2)?(k0<<3|k0>>29)^k1|1:k0):n1?k1:1; }
NOIN static struct tc*tget2(u32 k0,u32 c0,u32 n0,u32 k1,u32 c1,u32 n1){
    if(!(n0&1))return n1?tget(k1,c1):&tvac; if(!n1||n0&2)return tget(k0,c0);
    u32 key=pairkey(k0,n0,k1,n1); struct tc*e=tcidx(key); if(e->key==key&&e->gen==tgen)return e;
    static u32 t[16]; u32*a=tget(k0,c0)->ck; for(u32 i=0;i<16;i++)t[i]=a[i]; a=tget(k1,c1)->ck;
    for(u32 i=0;i<16;i++){ u32 v=t[i],m=(v&0x7f7f7f7f)+0x7f7f7f7f|v; m=(m>>7&0x01010101)*255; t[i]=v|a[i]&~m; }
    for(u32 i=0;i<16;i++)e->ck[i]=t[i]; e->key=key; e->gen=tgen; tcfin(e); return e; }
/* dos fichas vecinas (k par) en el anillo. oa,ob: las que habia, si aun se recuerdan: solo se escriben las palabras distintas, que la chip es lenta */
static inline struct tc*tvieja(u32 key){ static struct tc v; if(key==1)return &v; struct tc*e=tcidx(key); return key&&e->key==key&&e->gen==tgen?e:0; }
#define MZ(p,q) ({ u32 v_=((u32*)(p))[0]|((u32*)(p))[1],w_=((u32*)(q))[0]|((u32*)(q))[1]; v_|=v_>>16; w_|=w_>>16; ((v_|v_>>8)&255)<<8|((w_|w_>>8)&255); })
NOIN static void place(u8*img,u8*msk,u32*pm,u32 slot,u32 k,const struct tc*a,const struct tc*b,u32 ka,u32 kb){
    u32 o=slot*8*528+k; const u8*p=a->pl,*q=b->pl; u8*d=img+o; u32 dup=!k; const struct tc*oa=dup?0:tvieja(ka),*ob=oa?tvieja(kb):0;
    if(dup)for(u32 j=64;j;j--,d+=66){ u32 v=*p++<<8|*q++; *(u16*)d=v; *(u16*)(d+64)=v; }
    else if(ob){ const u8*r=oa->pl,*t=ob->pl; for(u32 j=16;j;j--,d+=264,p+=4,q+=4,r+=4,t+=4){ u32 v=*(u32*)p,w=*(u32*)q,e=(v^*(u32*)r)|(w^*(u32*)t); if(!e)continue; u32 x=(v&0xff00ff00)|(w>>8&0xff00ff),y=(v<<8&0xff00ff00)|(w&0xff00ff);
        if(e>>24)*(u16*)d=x>>16; if(e&0xff0000)*(u16*)(d+66)=y>>16; if(e&0xff00)*(u16*)(d+132)=x; if(e&0xff)*(u16*)(d+198)=y; } }
    else for(u32 j=16;j;j--,d+=264,p+=4,q+=4){ u32 v=*(u32*)p,w=*(u32*)q,x=(v&0xff00ff00)|(w>>8&0xff00ff),y=(v<<8&0xff00ff00)|(w&0xff00ff);     /* cuatro planos de una vez */
        *(u16*)d=x>>16; *(u16*)(d+66)=y>>16; *(u16*)(d+132)=x; *(u16*)(d+198)=y; }
    u32*m=pm+slot*64+k; if(m[0]==a->mh&&m[1]==b->mh)return; m[0]=a->mh; m[1]=b->mh;
    d=msk+o; p=a->pl; q=b->pl; const u8*r=ob?oa->pl:0,*t=ob?ob->pl:0; for(u32 j=8;j;j--,p+=8,q+=8,d+=528){ u32 v=MZ(p,q); if(r){ u32 z=MZ(r,t); r+=8; t+=8; if(z==v)continue; }
        u8*f=d; for(u32 i=8;i;i--,f+=66){ *(u16*)f=v; if(dup)*(u16*)(f+64)=v; } } }
/* pone al dia las fichas visibles de la capa l en BC y, en el modo 1, en su anillo. Solo revisa las filas con algo distinto */
NOIN static void bgtiles(u32 l,u32 map,u32 tx,u32 ty,u32 nt){
    static u32 smap[2],pss[2][64]; static u8 chp[64]; u16*m=&SPR(map); u32 cb[2]={0,0},pu[2]={0,0}; if(smap[l]!=map){ smap[l]=map; for(u32 i=0;i<64;i++)rtx[l][i]=-1; } tx&=~1;
    for(u32 y=0;y<nt;y++){ u32 r=ty+y&63; pu[0]|=pin[l][r][0]; pu[1]|=pin[l][r][1]; }
    for(u32 p=0;p<64;p++)if(pu[p>>5]>>(p&31)&1){ u32 z=patstamp(p); if(pss[l][p]!=z){ pss[l][p]=z; cb[p>>5]|=1u<<(p&31); chp[p]=1; } }
    for(u32 r=0;r<64;r++)if((pin[l][r][0]&cb[0]||pin[l][r][1]&cb[1])&&(rtx[l][r]!=(s32)tx||(r-ty&63)>=nt))rtx[l][r]=-1;       /* las que ahora no se ven, enteras */
    for(u32 y=0;y<nt;y++){ u32 r=ty+y&63,sl=r&31; u16*t=m+r*64,*mc=mapc[l][r]; u32*K=tkey[l]+r*64; u8*N=nb[l][r],*F=nf[l][r]; u32 pl=pmode==1,solo=0; if(pl&&own[l][sl]!=r)own[l][sl]=r,rtx[l][r]=-1;
        if(rtx[l][r]==(s32)tx){ u32*a=(u32*)t,*b=(u32*)mc,k=tx>>1,n=18; while(n&&a[k&31]==b[k&31])k++,n--; 
            if(!n){ if(!(pin[l][r][0]&cb[0]||pin[l][r][1]&cb[1]))continue; solo=1; } }
        rtx[l][r]=tx; u32 p0=0,p1=0,ch=0; u32*Q=ovc[l][r];
        u8 li[40]; u32 nl=36; if(solo){ u8*z=li; for(u32 k=tx,n=36;n;n--,k=k+1&63)if(chp[t[k]>>2&63])*z++=k; nl=z-li; }     /* columnas que mirar */
        for(u32 x=0;x<nl;x++){ u32 k=solo?li[x]:tx+x&63,c=t[k],q=c>>2&63; mc[k]=c; if(q&32)p1|=1u<<(q&31); else p0|=1u<<q;
            u32 st=pchk[q]==frames+1?pst[q]:patstamp(q); pss[l][q]=st; u32 z=(st^(c<<16|c))+pgen[c>>8&15]|0x80000000;
            if(K[k]!=z){ K[k]=z; ch=1; Q[k>>5]|=1u<<(k&31); struct tc*e=tget(z,c); u32*o=(u32*)(BC(l)+r*4096+k*8); const u32*i=e->ck; for(u32 j=0;j<8;j++,o+=128,i+=2)o[0]=i[0],o[1]=i[1];
                N[k]=e->nz; F[k]=e->op; if(k<40)N[k+64]=e->nz,F[k+64]=e->op; } }
        if(!solo)pin[l][r][0]=p0,pin[l][r][1]=p1; if(ch)rv[l][r]=++rvn;
        if(pl&&(ch||!solo)){ u32*P=PK(l)+sl*64; for(u32 x=0;x<36;x+=2){ u32 k=tx+x&63,a=N[k]?K[k]:1,b=N[k+1]?K[k+1]:1; u32 va=P[k],vb=P[k+1]; if(va==a&&vb==b)continue; P[k]=a; P[k+1]=b;
                struct tc*e=a==1?&tvac:tget(a,mc[k]),*f=b==1?&tvac:tget(b,mc[k+1]); if(a!=1&&e->key!=a){ static struct tc w; for(u32 i=0;i<sizeof w/4;i++)((u32*)&w)[i]=((u32*)f)[i]; f=&w; e=tget(a,mc[k]); }
                place(M1(l*2),M1(l*2+1),PMK(l),sl,k,e,f,va,vb); } } }
    if(cb[0]|cb[1])for(u32 p=0;p<64;p++)chp[p]=0; }
/* modo 2: junta en un anillo los dos fondos; dx,dy: fichas entre uno y otro; on: cuales hay */
NOIN static void ovtiles(u32 on,u32 tx,u32 ty,u32 dx,u32 dy,u32 nt){
    static const u32 cero[64]; tx&=~1;
    for(u32 y=0;y<nt;y++){ u32 r=ty+y&63,s=r+dy&63,sl=r&31,v=(on<<28|dx<<20|dy<<13|r<<6|tx)|1u<<27,c0=ovc[0][r][0],c1=ovc[0][r][1],d0=ovc[1][s][0],d1=ovc[1][s][1]; if(ovs[sl]!=v)ovs[sl]=v,c0=c1=~0u; else if(!(c0|c1|d0|d1))continue;
        ovc[0][r][0]=ovc[0][r][1]=ovc[1][s][0]=ovc[1][s][1]=0;
        { u32 a=d0,b=d1,h=dx&31; if(dx&32)a=d1,b=d0; if(h){ u32 z=a>>h|b<<32-h; b=b>>h|a<<32-h; a=z; } c0|=a; c1|=b; }       /* bit k: hay que mirar la columna k */
        const u32*K0=tkey[0]+r*64,*K1=tkey[1]+s*64; const u8*N0=on&1?nb[0][r]:(u8*)cero,*F0=nf[0][r],*N1=on&8?nb[1][s]:(u8*)cero,*F1=nf[1][s]; u8*N=nb[2][r],*F=nf[2][r]; u32*P=PK(0)+sl*64;
        for(u32 x=0;x<36;x+=2){ u32 k=tx+x&63; if(!((k&32?c1:c0)>>(k&31)&3))continue; u32 h=k+dx&63,i=h+1&63; u32 n0=N0[k]?1|F0[k]<<1:0,n1=N0[k+1]?1|F0[k+1]<<1:0,m0=N1[h],m1=N1[i];
            u32 a=pairkey(K0[k],n0,K1[h],m0),b=pairkey(K0[k+1],n1,K1[i],m1);
            N[k]=(n0|m0)!=0; F[k]=n0>>1|(m0&&F1[h]); N[k+1]=(n1|m1)!=0; F[k+1]=n1>>1|(m1&&F1[i]); if(k<40)N[k+64]=N[k],F[k+64]=F[k],N[k+65]=N[k+1],F[k+65]=F[k+1];
            u32 va=P[k],vb=P[k+1]; if(va==a&&vb==b)continue; P[k]=a; P[k+1]=b;
            struct tc*e=tget2(K0[k],mapc[0][r][k],n0,K1[h],mapc[1][s][h],m0),*f=tget2(K0[k+1],mapc[0][r][k+1],n1,K1[i],mapc[1][s][i],m1);
            if(a!=1&&e->key!=a){ static struct tc w; for(u32 i=0;i<sizeof w/4;i++)((u32*)&w)[i]=((u32*)f)[i]; f=&w; e=tget2(K0[k],mapc[0][r][k],n0,K1[h],mapc[1][s][h],m0); }
            place(TXP,TXP+RING,PMK(0),sl,k,e,f,va,vb); } } }
/* por celda de pantalla: nada, algo u opaco (nb/nf de la capa l) */
NOIN static void cubre(u32 l,u32 X,u32 Y,u32 nr,u32 nc,u8 (*o)[PCOLS]){
    u32 mx=X&7,my=Y&7,tx=X>>3,ty=Y>>3;
    for(u32 r=0;r<nr;r++){ u32 t[9],f[9]; const u32*a=(u32*)&nb[l][ty+r*2&63][tx],*b=(u32*)&nb[l][ty+r*2+1&63][tx],*c=(u32*)&nb[l][ty+r*2+2&63][tx],*d=(u32*)&nf[l][ty+r*2&63][tx],*e=(u32*)&nf[l][ty+r*2+1&63][tx],*g=(u32*)&nf[l][ty+r*2+2&63][tx];
        for(u32 k=0;k<9;k++){ u32 u=a[k]|b[k],v=d[k]&e[k]; if(my)u|=c[k],v&=g[k]; t[k]=u; f[k]=v; }
        const u8*q=(u8*)t,*w=(u8*)f; u8*z=o[r]; for(u32 c=0;c<nc;c++,q+=2,w+=2)z[c]=w[0]&w[1]&(mx?w[2]:1)?2:(q[0]|q[1]|(mx?q[2]:0)); } }
static u32 csum[2][PROWS][PCOLS];               /* resumen del contenido de las fichas que toca cada celda */
NOIN static void sumas(u32 l,u32 X,u32 Y,u32 nr,u32 nc){
    static u32 key[2][PROWS]; u32 mx=X&7,my=Y&7,tx=X>>3,ty=Y>>3; static u32 t[2*PCOLS+4];
    for(u32 r=0;r<nr;r++){ u32 a=ty+r*2&63,b=a+1&63,c=a+2&63,k=(rv[l][a]*0x9E3779B1u^rv[l][b])*0x85EBCA6Bu^(my?rv[l][c]:0)*0xC2B2AE35u^(a<<12|tx<<4|(mx!=0)<<1|(my!=0))|1u<<20; k+=nc<<24; if(key[l][r]==k)continue; key[l][r]=k;
        const u32*A=tkey[l]+a*64,*B=tkey[l]+b*64,*C=tkey[l]+c*64; const u8*na=nb[l][a],*nb_=nb[l][b],*nc_=nb[l][c]; u32 n=nc*2+1;
        for(u32 i=0;i<n;i++){ u32 j=tx+i&63,v=0; if(na[j])v=A[j]*3; if(nb_[j])v+=B[j]*5; if(my&&nc_[j])v+=C[j]*9; t[i]=v; }
        u32*o=csum[l][r],*q=t; for(u32 i=0;i<nc;i++,q+=2)o[i]=q[0]+q[1]*17+(mx?q[2]*65:0); } }
static u8 tbk[2][PROWS][PCOLS];                 /* fondos de fichas en cada celda de pantalla: nada, algo, opaco */

/* ---- marcador: 4 tiras de 8 lineas, con el motor general ---- */
/* las celdas de un tramo, con las mascaras justas: no toca nada fuera */
static void bover(const u8*img,const u8*msk,u32 pb,u32 X,u8*o,u32 h,u32 n){
    u32 s=X&15,r=s?16-s:0,w=n+(s!=0),x=s?2:0,k=(X>>4)*2; bq(r<<28|0x0fca0000|r<<12,s?(0xffff>>s)<<16|(0xffff&~(0xffff>>s)):~0u,o-x,img+k,msk+k,o-x,dpb-2*w,pb-2*w,pb-2*w,dpb-2*w,h,w); }
/* anillo del fondo 1 sobre el texto; X,Y: esquina de la pantalla en el fondo 1; X-tx, y el texto fila = linea */
NOIN static void funde(const struct seg*s,s32 fx,s32 fy,u32 nr,u32 nc,u32 tver){
    static u32 rk[16],ck2[16][32]; u32 X=(s->bx1-fx)&511,Y=(s->by1+32-fy)&511,rel=((s->tx-s->bx1)&1023)<<10|((-s->by1)&1023); s32 ty0=32-fy-(s32)Y;     /* linea de texto = linea del fondo + ty0 */
    dpb=66;
    for(u32 r=0;r<=nr;r++){ u32 m=(Y>>4)+r&31,sl=m&15,a=m*2,k=(rv[1][a]*0x9E3779B1u^rv[1][a+1])*0x85EBCA6Bu^rel*0x101^(tver<<8)^(X>>4)<<27^m<<21^pmgen; k|=1; if(rk[sl]==k)continue; rk[sl]=k;
        const u32*A=tkey[1]+a*64,*B=A+64; const u8*na=nb[1][a],*nb_=nb[1][a+1]; u8 q[PCOLS+1]; s32 ty=(s32)(((Y>>4)+r)*16)+ty0;
        for(u32 c=0;c<=nc;c++){ u32 mc=(X>>4)+c&31,j=mc*2,h=(na[j]?A[j]*3:0)+(na[j+1]?A[j+1]*5:0)+(nb_[j]?B[j]*9:0)+(nb_[j+1]?B[j+1]*17:0); u32 tx=(s->tx+(s32)(c*16)-(s32)(X&15)-fx)&1023;
            for(u32 v=0;v<2;v++)for(u32 w=0;w<2;w++){ s32 y=ty+(s32)v*15; if(y<0||y>255)continue; h=h*33+tstamp[(y>>4)<<6|((tx+w*15)&1023)>>4]; } h=(h^rel*0x9E3779B1u^m<<8^pmgen)|1; q[c]=ck2[sl][mc]!=h; ck2[sl][mc]=h; }
        s32 y0=ty<0?0:ty,y1=ty+16>256?256:ty+16; if(y1<=y0)continue;
        for(u32 c=0;c<=nc;){ if(!q[c]){ c++; continue; } u32 mc=(X>>4)+c&31,tx=(s->tx+(s32)(c*16)-(s32)(X&15)-fx)&511,e=c+1; while(e<=nc&&q[e]&&mc+(e-c)<32&&tx+(e-c)*16<512)e++;
            /* en una pasada: fondo 1 | texto desplazado & ~mascara. Ensucia la palabra de la izquierda, asi que la primera celda va aparte
             * salvo en el borde, donde la que se ensucia no se ve */
            s32 yo=sl*16+(y0-ty); u32 h=y1-y0,n=e-c,sh=tx&15,k=!sh||!c&&mc?0:1; if(sh&&!k)ck2[sl][mc-1]=0;
            if(n>k){ u32 X_=tx+k*16,m_=mc+k,w=n-k+(sh!=0),x=sh?2:0; bq((sh?16-sh:0)<<28|0x0fdc0000,~0u,M1(3)+yo*528+m_*2-x,M1(2)+yo*528+m_*2-x,M1(4)+y0*528+(X_>>4)*2,M1(5)+yo*528+m_*2-x,66-2*w,66-2*w,66-2*w,66-2*w,h,w); }
            for(u32 d=k?0:1;d<=(mc==0);d++){ u8*o=M1(5)+yo*528+mc*2+d*64; bshift(M1(4)+y0*528,66,tx,0,o,h,1,0); bover(M1(2)+yo*528+d*64,M1(3)+yo*528+d*64,66,mc*16,o,h,1); } c=e; } }
    dpb=80; }
static void splane(u32 ymax); static void rowline(const struct seg*s,u32 y);
static void hud(u32 bk){
    /* lo normal: solo texto y sprites encima. El texto se guarda ya hecho y el blitter lo repone y pinta los sprites */
    { const struct seg*s=&sg[0]; u32 ps=s->r1>>12&3,pt=s->r1>>10&3,m=0,h[4]={1,1,1,1}; static u32 hm[4]; static struct { s16 x,y,b; u8 p; } l[128]; u32 n=0;
      if(s->r2&0xf||!(s->r2&0x40)||!(s->bc&0x200)||s->bc&9||ps>=pt)goto viejo;
      for(s32 i=127;i>=0;i--){ u16*q=&SPR(i*8); u32 p=q[3]&3; s32 x=(q[0]&1023)-16,y=(q[1]&1023)-16; if(!p||x<=-16||x>=256||y<=-16||y>=32)continue; if(!(q[2]&0xf00))goto viejo;
          s32 b=bobget(q[2]); if(hole)goto viejo; if(b<0)continue; l[n].x=x; l[n].y=y; l[n].b=b; l[n++].p=p; u32 v=*(u32*)q+(q[2]<<3)+p+pst[q[2]&255]; for(s32 k=0;k<4;k++)if(y<k*8+8&&y+16>k*8)h[k]=(h[k]<<5|h[k]>>27)+v; }
      u32 a0=s->r1*31+s->r2+s->bc*7; for(u32 i=0;i<16;i++)a0=a0*33+ls[i];
      for(u32 k=0;k<4;k++){ u32 a=a0; if(s->r2&0x20)for(u32 p=0;p<4;p++){ u32*t=P32(S_TV+p*0x20000+((k*8+s->ty)&1023)*128+(s->tx>>3&127&~3)); for(u32 r=0;r<8;r++,t+=24)for(u32 i=0;i<8;i++)a=(a<<1|a>>31)+*t++; }
          a+=(s->tx&31)*0x10001; if(hm[k]!=a||!hsig[0][k]&&!hsig[1][k]&&!hsig[2][k]){ hm[k]=a; u32 z=sg[0].r2; sg[0].r2=z&~0x40; for(u32 y=k*8;y<k*8+8;y++)rowline(&sg[0],y); sg[0].r2=z; c2p_rows(ck,HUDM+k*8*640+4,8); }
          h[k]=(h[k]*0x9E3779B1u^a)|1; if(hsig[bk][k]!=h[k]){ hsig[bk][k]=h[k]; m|=1u<<k; } }
      for(u32 k=0;k<4;k++)if(m>>k&1){ u32 e=k+1; while(e<4&&m>>e&1)e++; bq(0x09f00000,~0u,0,0,HUDM+k*8*640+4,HUD(bk)+k*8*640+4,0,0,80-32,80-32,(e-k)*8,16); k=e; }
      if(m)for(u32 p=1;p<4;p++)for(u32 i=0;i<n;i++)if(l[i].p==p){ s32 y=l[i].y,o=0,g=16; if(y<0)o=-y,g=16-o,y=0; if(y+g>32)g=32-y; u32 x=32+l[i].x,s_=x&15,w=s_?2:1; u8*d=HUD(bk)+y*640+(x>>4)*2; const u8*q=BOBP+l[i].b*512+o*16;
          bq(s_<<28|0x0fca0000|s_<<12,s_?0xffff0000:~0u,d,q,q+256,d,80-2*w,2-2*w,2-2*w,80-2*w,g,w); }
      return; viejo:; }
    u32 hs[4]={0,0,0,0},done=0; const struct seg*s=&sg[0];
    for(u32 n=0;n<128;n++){ u16*q=&SPR(n*8); if(!(q[3]&3)||(q[1]&1023)>=48||!(q[1]&1023)||(q[0]&1023)>=272)continue;
        u32 v=*(u32*)q+(q[2]<<3)+(q[3]&3)+patstamp(q[2]&255); s32 y=(q[1]&1023)-16; for(s32 k=0;k<4;k++)if(y<k*8+8&&y+16>k*8)hs[k]=(hs[k]<<5|hs[k]>>27)+v; }
    for(u32 k=0;k<4;k++){ u32 a=((hs[k]^0x5bd1e995)*31+s->r1+s->r2+s->bc*7)|1; for(u32 p=0;p<4;p++){ u32*t=P32(S_TV+p*0x20000+((k*8+s->ty)&1023)*128+(s->tx>>3&127&~3)); for(u32 r=0;r<8;r++,t+=24)for(u32 i=0;i<8;i++)a=(a<<1|a>>31)+*t++; }
        if(hsig[bk][k]==a)continue; hsig[bk][k]=a; if(!done){ done=1; splane(32); }
        for(u32 y=k*8;y<k*8+8;y++)rowline(s,y);
        c2p_rows(ck,HUD(bk)+k*8*640+4,8); } }

/* ---- un cuadro de la fase; 0 si no puede ---- */
static u8 act[PROWS][PCOLS],frc[PROWS][PCOLS]; static u32 bfr[PROWS][PCOLS]; static u8 sel[PROWS][PCOLS],ovl[PROWS][PCOLS];
static void segcols(void);
NOIN static void bobs(u8*pic,u32 clip,const s16*bl){
    for(u32 p=1;p<4;p++)for(u32 k=0;k<nspl;k++)if(spl[k].pr==p&&bl[k]>=0){ u32 x=vx+spl[k].x,y=vy+spl[k].y-32,s_=x&15,w=s_?2:1,h=16; if(spl[k].y+16>(s32)clip)h=clip-spl[k].y;
        u8*d=pic+y*640+(x>>4)*2; const u8*q=BOBP+bl[k]*512; bq(s_<<28|0x0fca0000|s_<<12,s_?0xffff0000:~0u,d,q,q+256,d,80-2*w,2-2*w,2-2*w,80-2*w,h,w); } }
NOIN static s32 native(void){
    u32 i; const struct seg*s;
    if(!e1on||GVAR(BSS0+0xca4)!=9){ if(e1ok||e1on)markall(); e1ok=0; return 0; }
    for(i=1;i<nsg&&sg[i].y<32;i++); if(i>=nsg||sg[i].y!=32||(i!=1))return 0;
    s=&sg[i]; u32 clip=256,pg[4],n=gorder(s,pg); if(s->r0!=1||!n)return 0;
    for(u32 j=i;j<nsg&&sg[j].y<254;j++){ const struct seg*t=&sg[j];
        if(t->r0!=s->r0||t->r1!=s->r1||((t->r2^s->r2)&~0x40)||t->bc!=s->bc||t->gx[0]!=s->gx[0]||t->gx[1]!=s->gx[1]||t->gx[4]!=s->gx[4]||t->gx[5]!=s->gx[5]||t->bx0!=s->bx0||t->by0!=s->by0||t->bx1!=s->bx1||t->by1!=s->by1||t->ty&1023)return 0;
        if((t->r2^s->r2)&0x40){ if(!(s->r2&0x40))return 0; clip=t->y; } }
    { u32 j=i; for(u32 y=0;y<256;y++){ while(j+1<nsg&&sg[j+1].y<=y&&sg[j+1].y<254)j++; segof[y]=&sg[j]; } }
    u32 ps=s->r1>>12&3,pt=s->r1>>10&3,pq=s->r1>>8&3,tr=(s->r2&0x1800)==0x1800&&s->r2&3,ton=s->r2&0x20,son=s->r2&0x40&&s->bc&0x200;
    if(pq>2)return 0;
    u32 front=pg[0],back_=n>1?pg[1]:9; if(fp1!=front){ while(bq_run); fp1=front; markall(); e1ok=0; }
    ls1_zero(); if(remap&&frames-rmt>8){ while(bq_run); remap=0; markall(); }
    if(lsver){ while(bq_run); e1fl++; if(lsver&2)text_flush(),e1_sigs(); palflush(lspal); lsver=lspal=0; }
    s32 gx=s->gx[front*4],gy=s->gx[front*4+1]+32;
    if(!e1ok){ wx=gx&511; wy=gy&511; e1ok=1; cx0=-1000; } else { wx+=((gx-lgx+256)&511)-256; wy+=((gy-lgy+256)&511)-256; } 
    s32 ox=wx>>4,oy=wy>>4; u32 fx=wx&15,fy=wy&15,nc=fx?17:16,nr=fy?15:14;
    if(ox-cx0<1||ox-cx0>22||oy-cy0<1||oy-cy0>4){ cx0=ox-(cx0==-1000?11:gx-lgx<0&&ox-cx0<1?22:ox-cx0>22?1:11); cy0=oy-(oy-cy0>4?1:oy-cy0<1&&cy0!=0?4:2); e1_sigs(); }
    lgx=gx; lgy=gy; u32 pc=ox-cx0,pr=oy-cy0;
    u32 bgon=son?s->bc&9:0,bgr=0;
    { static u32 nal; u32 al=(bgon&9)==9&&((s->bx0^s->bx1)&7||(s->by0^s->by1)&7),tx=0; if(ton)for(u32 r=2;r<16;r++)tx|=tnz[r]; if(al)nal=frames+100;
      u32 pm=!bgon||SPR(0x810)&3?0:n==1&&bgon==9&&ps>pq&&pt>ps?1:n>1&&!ps&&ps<pt&&ps<pq&&!tx&&!tr&&(s32)(frames-nal)>=0?2:0;
      if(pm!=pmode){ while(bq_run); if(pmode)text_flush(); pmode=pm; bob_flush(); markall(); e1_sigs(); } }
    /* en los anillos, un salto vertical grande pisa filas que la imagen anterior aun puede necesitar */
    { static s32 yy[3]; s32 v[3]={gy,s->by0,s->by1}; for(u32 k=0;k<3;k++){ s32 d=((v[k]-yy[k]+256)&511)-256; if(!k)salto=d>8||d<-8; else if(pmode&&(d>20||d<-20))while(bq_run); yy[k]=v[k]; } }
    bqn^=1; bqw=bqbuf+bqn*1500; imgn++;
    u8*pic=PIC(back); vx=pc*16+fx; vy=pr*16+fy; u32(*sg_)[PCOLS]=sig[back];
    /* texto que se ve: comprueba por turnos si ha cambiado */
    u32 trh[16],tne[16]; static u8 tvar[16]; static u32 tver; for(u32 r=0;r<nr;r++)trh[r]=tne[r]=0;
    if(ton){ static u8 tall[16]; static u32 tcnt; if(!tstamp[32]){ for(u32 r=0;r<16;r++)tall[r]=0; }
        for(u32 z=0;z<24;z++){ tcnt=tcnt>=1023?128:tcnt+1; if(tstamp[tcnt]&&tsum[tcnt]!=textsum(tcnt))textconv(tcnt),tver++; }     /* por turnos, por si el juego lo cambia */
        for(u32 r=0;r<nr;r++){ s32 y0=32+(s32)r*16-(s32)fy,y1=y0+16; if(y0<32)y0=32; if(y1>256)y1=256; u32 h=0; const struct seg*q=0;
            for(s32 y=y0;y<y1;y++){ if(segof[y]==q)continue; q=segof[y]; h=h*37+((q->tx-gx)&1023)+(y<<10); }
            for(u32 cy=y0>>4,ce=(y1-1)>>4;cy<=ce;cy++){
                if(!tall[cy]){ tall[cy]=1; for(u32 g=cy<<6,e=g+64;g<e;g++)if(!tstamp[g])textconv(g),tver++; }
                tne[r]|=tnz[cy]; }
            trh[r]=h+tver*0x1001; tvar[r]=0; if(pmode==1&&tne[r]){ s32 T=segof[y0]->tx; for(s32 y=y0;y<y1;y++)if(segof[y]->tx!=T)tvar[r]=1;
                if(!tvar[r])for(u32 cy=y0>>4,ce=(y1-1)>>4;cy<=ce;cy++)for(u32 c=0;c<18;c++){ u32 g=cy<<6|((T-(s32)fx>>4)+c&63),x=g&31; if(tow[cy][x]==tstamp[g])continue; tow[cy][x]=tstamp[g];
                    u8*q=M1(4)+cy*8448+x*2; const u8*k=TXC+cy*16384+(g&63)*16; c2pskip=1008; c2p16(k,q,66,528,mk); if(!x)c2p16(k,q+64,66,528,mk); c2pskip=0; } } } }
    u32 tfront=ton&&pt<=pq;
    /* sprites y fondos de fichas */
    nspl=0; if(bgon&&SPR(0x810)&3)return 0;
    for(u32 r=0;r<PROWS;r++)for(u32 k=0;k<PCOLS/4;k++)((u32*)frc[r])[k]=0;
    /* un punto de sprite con indice pero de color 0 tapa los sprites y fichas de debajo y deja ver los graficos (los espejos de la 17):
     * eso lo hace la CPU, y con el todo sprite que quede debajo de uno hecho por la CPU, porque los del blitter van despues */
    u32 hk[4]={0,0,0,0}; holes=0;
    if(son)for(s32 k=127;k>=0;k--){ u16*q=&SPR(k*8); u32 p=q[3]&3; if(!p)continue; s32 x=(q[0]&1023)-16,y=(q[1]&1023)-16; if(x<=-16||x>=256||y<=16||y>=(s32)clip)continue;
        spl[nspl].x=x;spl[nspl].y=y;spl[nspl].at=q[2];spl[nspl].pr=p; u32 c=spl[nspl].cpu=pmode==1?p<3:ps||(bgon&&p<3)||tr||(tfront&&ps>=pt);
        bobget(q[2]); if(hole){ holes=1; hk[nspl>>5]|=1u<<(nspl&31); if((bgon||pmode==1)&&!c)spl[nspl].cpu=1; } nspl++; }
    if(holes&&(pmode==1||!ps&&!tr))for(u32 p=3;p;p--)for(s32 k=nspl-1;k>=0;k--){ if(spl[k].pr!=p)continue; u32 h=hk[k>>5]>>(k&31)&1; if(!h&&!spl[k].cpu)continue;
        for(s32 j=nspl-1;j>=0;j--){ if(j==k||spl[j].pr>p||(spl[j].pr==p&&j>k))continue; s32 a=spl[j].x-spl[k].x,b=spl[j].y-spl[k].y; if(a>-16&&a<16&&b>-16&&b<16)spl[j].cpu=spl[k].cpu=1; } }
    for(u32 k=0;k<nspl;k++){ s32 a=vx+spl[k].x,b=vy+spl[k].y-32; u32 v=spl[k].cpu?2:1; u8*f=&frc[b>>4][a>>4]; f[0]|=v; if(a&15)f[1]|=v; if(b&15){ f[PCOLS]|=v; if(a&15)f[PCOLS+1]|=v; } }
    u32 X0=(s->bx0-fx)&511,Y0=(s->by0+32-fy)&511,X1=(s->bx1-fx)&511,Y1=(s->by1+32-fy)&511,OX=bgon&1?X0:X1,OY=bgon&1?Y0:Y1;
    if(bgon){ for(u32 r=0;r<nr;r++)for(u32 c=0;c<nc;c++)bfr[r][c]=0;
        for(u32 l=0;l<2;l++)if(bgon>>(l*3)&1){ u32 bc=s->bc>>(l*3),X=l?X1:X0,Y=l?Y1:Y0; bgtiles(l,(bc>>1&3)==1?0xe000:0xc000,X>>3,Y>>3,nr*2+1); sumas(l,X,Y,nr,nc); cubre(l,X,Y,nr,nc,tbk[l]);
            u32 rl=(((l?s->bx1:s->bx0)-gx)&511)<<9|(((l?s->by1:s->by0)-gy)&511); rl=rl*0x1003+l+1;
            for(u32 r=0;r<nr;r++){ const u8*q=tbk[l][r]; u32*B=bfr[r],*S=csum[l][r]; for(u32 c=0;c<nc;c++)if(q[c])B[c]=(B[c]*3+rl+S[c])|1,bgr|=1u<<l; } }
        if(pmode==2){ ovtiles(bgon,OX>>3,OY>>3,bgon==9?(X1-X0>>3)&63:0,bgon==9?(Y1-Y0>>3)&63:0,nr*2+1); cubre(2,OX,OY,nr,nc,tbk[0]); } }
#ifdef CENSO
    censo[5]=n|bgon<<4|(tr!=0)<<8|holes<<12; censo[6]=0; for(u32 r=2;r<16;r++)censo[6]|=tnz[r]<<r; censo[7]=bgr;
#endif
    /* celdas: que hay que hacer con cada una */
    s32 gxb=n>1?s->gx[back_*4]:0,gyb=n>1?s->gx[back_*4+1]:0; u32 rel=((gxb-s->gx[front*4])&511)<<9|((gyb-s->gx[front*4+1])&511),ncpu=0;
    if(n>1){ u32 X=(gxb-fx)>>4,Y=(gyb+32-fy)>>4; for(u32 r=0;r<=nr;r++)for(u32 c=0;c<=nc;c++){ u32 g=((Y+r)&31)<<5|((X+c)&31); if(gdirty[back_<<10|g])conv(back_,g); } }
    for(u32 r=0;r<PROWS;r++)for(u32 c=0;c<PCOLS;c++)if(frc[r][c]&&(r<pr||r>=pr+nr||c<pc||c>=pc+nc))sg_[r][c]=0;
    for(u32 r=0;r<nr;r++){ u32*S=&sg_[pr+r][pc]; u8*F=&frc[pr+r][pc]; u32 by=(gyb+32+r*16-fy)&511,bx0=(gxb-fx)&511;
        for(u32 c=0;c<nc;c++){ u32 g=((oy+r)&31)<<5|((ox+c)&31),j=front<<10|g; if(gdirty[j]||pmode==1&&fow[g&511]!=g)conv(front,g); u32 h=stamp[j],k=kind[j]&3,a=1,bk=0,bl=tr&&kind[j]&4;
            if(k!=2||bl){
                if(n>1){ u32 bx=bx0+c*16,q=back_<<10|(by>>4)<<5|(bx>>4&31),lo=kind[q],hi=lo; h+=stamp[q]*3+rel*0x2001;
                    #define ADD(q1) { u32 z=q1; h+=stamp[z]*5; z=kind[z]; if(z<lo)lo=z; if(z>hi)hi=z; }
                    if(bx&15)ADD(back_<<10|(by>>4)<<5|((bx>>4)+1&31)); if(by&15){ ADD(back_<<10|((by>>4)+1&31)<<5|(bx>>4&31)); if(bx&15)ADD(back_<<10|((by>>4)+1&31)<<5|((bx>>4)+1&31)); }
                    bk=lo==2?2:hi?1:0; }
                else if(pmode==1){ u32 u=tbk[0][r][c],v=tbk[1][r][c]; h+=bfr[r][c]*3; bk=u==2||v==2?2:u|v; sel[r][c]=u==2?0:v==2?u?9:1:ton&&tne[r]?3|(v?4:0)|(u?8:0):!v&&u?0:u?9:1; if(sel[r][c]&2)h+=trh[r]*7; }
                if(bl||pmode==1&&sel[r][c]&2&&tvar[r])a=4,h+=trh[r]*7; else if(pmode==1)a=2; else if(bk==2)a=2; else if(ton&&!tfront&&tne[r]){ h+=trh[r]*7; a=bk?4:3; } else a=bk?2:1; }
            if(tfront&&tne[r]){ a=4; h+=trh[r]*7; }
            u32 f=F[c]; ovl[r][c]=0; if(pmode==1); else if(ps>pq&&k==2&&!bl)f=0; else if(pmode==2){ if(tbk[0][r][c]){ h+=bfr[r][c]*7; if(a>2)a=4; else if(tbk[0][r][c]==2)a=5; else ovl[r][c]=1; } } else if(bgon&&bfr[r][c]){ h+=bfr[r][c]; a=4; } if(f&2)a=4; h|=1;
            if(f)h=0; else if(S[c]==h)a=0;
            S[c]=h; if(a==4){ ncpu++;
#ifdef CENSO
                censo[0]++; if(bl)censo[1]++; if(tne[r])censo[2]++; if(f&2)censo[3]++; if(bgon&&bfr[r][c])censo[4]++;
#endif
                } act[r][c]=a; } act[r][nc]=0; }
    static s16 bl[128]; if(pmode==1)for(u32 k=0;k<nspl;k++)bl[k]=spl[k].cpu?-1:bobget(spl[k].at);
    /* modo 1: fondo (0: solo el fondo 0, 1: solo el 1, 2: los dos, el 0 encima); los sprites; y el frente por encima. Donde no hay sprite ni
     * dos fondos, fondo y frente van en una pasada */
    if(pmode==1){ u32 fun=0,k=0; for(u32 r=0;r<nr;r++){ k|=tvar[r]; for(u32 c=0;c<nc;c++)if(act[r][c]==2&&(sel[r][c]&7)==7)fun=1; } if(k)fun=0;
        if(fun){ funde(s,fx,fy,nr,nc,tver); for(u32 r=0;r<nr;r++)for(u32 c=0;c<nc;c++)if((sel[r][c]&7)==7)sel[r][c]=2|(sel[r][c]&8); }
        for(u32 r=0;r<nr;r++){ u8*A=act[r],*Z=sel[r],*d=pic+(pr+r)*16*640+pc*2,*F=&frc[pr+r][pc]; s32 y=32+(s32)r*16-(s32)fy,y1=y+16>256?256:y+16,ya=y<32?32:y; const u8*kf=&kind[front<<10|(oy+r&31)<<5],*q0=FRP+(oy+r&15)*8192;
            #define KF(c) (kf[ox+(c)&31]&3)
            #define TIPO(c) ((Z[c]&3)|(Z[c]>3||!KF(c)||F[c]?0:16))
            s32 XB[4]={X0,X1,X1,segof[ya]->tx-(s32)fx},YB[4]={s->by0,s->by1,s->by1,0}; static const u8 im[4]={0,2,5,4};
            for(s32 e=nc;e>0;){ if(A[e-1]!=2){ e--; continue; } s32 c=e-1; u32 t=TIPO(c),b=t&3; u32 X=(XB[b]+c*16)&511;
                while(c>0&&A[c-1]==2&&TIPO(c-1)==t&&X>=16&&(!(t&16)||(ox+c&31)))c--,X-=16;
                u32 n_=e-c,libre=!c||A[c-1]&3; if(!c)sg_[pr+r][pc-1]=0; const u8*src=M1(im[b]); u8*D=d+c*2; const u8*fr=q0+(ox+c&31)*2;
                for(s32 y0=ya;y0<y1;){ u32 Y=(YB[b]+y0)&255; s32 z=y0+(s32)(256-Y); if(z>y1)z=y1; u32 h=z-y0; u8*o=D+(y0-y)*640; const u8*g=fr+(y0-y)*512;
                    if(!(t&16))bshift(src+Y*528,66,X,0,o,h,n_,libre);
                    else if(libre||!(X&15)){ u32 s_=X&15,w=n_+(s_!=0),x=s_?2:0; bq((s_?16-s_:0)<<28|0x0fdc0000,~0u,g+0x20000-x,g-x,src+Y*528+(X>>4)*2,o-x,64-2*w,64-2*w,66-2*w,80-2*w,h,w); }
                    else { bshift(src+Y*528,66,X,0,o,h,n_,0); bq(0x0fca0000,~0u,o,g,g+0x20000,o,80-2*n_,64-2*n_,64-2*n_,80-2*n_,h,n_); }
                    y0=z; }
                e=c; }
            for(s32 l=1;l>=0;l--)for(u32 c=0,m=l?4:8;c<nc;){ if(A[c]!=2||!(Z[c]&m)){ c++; continue; } u32 X=(XB[l]+c*16)&511,e=c+1; while(e<nc&&A[e]==2&&Z[e]&m&&X+(e-c)*16<512)e++;
                for(s32 y0=ya;y0<y1;){ u32 Y=(YB[l]+y0)&255; s32 z=y0+(s32)(256-Y); if(z>y1)z=y1; bover(M1(l*2)+Y*528,M1(l*2+1)+Y*528,66,X,d+c*2+(y0-y)*640,z-y0,e-c); y0=z; } c=e; } }
        bobs(pic,clip,bl);
        for(u32 r=0;r<nr;r++){ u8*A=act[r],*Z=sel[r],*d=pic+(pr+r)*16*640+pc*2,*F=&frc[pr+r][pc]; const u8*kf=&kind[front<<10|(oy+r&31)<<5],*q0=FRP+(oy+r&15)*8192;
            #define FMAS(c) (A[c]==2&&KF(c)&&(Z[c]>3||F[c]))
            for(u32 c=0;c<nc;){ if(!FMAS(c)){ c++; continue; } u32 e=c+1; while(e<nc&&(ox+e&31)&&FMAS(e))e++; bover(q0,q0+0x20000,64,(ox+c&31)*16,d+c*2,16,e-c); c=e; } } }
    /* capa de abajo y frente en una pasada: D = frente | (fondo desplazado & ~mascara). La palabra de mas que sale a la izquierda la tapa el
     * tramo siguiente (se va de derecha a izquierda), la columna de margen o un frente opaco; si no, dos pasadas conservando lo que hay */
    else for(u32 r=0;r<nr;r++){ u8*A=act[r],*d=pic+(pr+r)*16*640+pc*2; s32 y=32+(s32)r*16-(s32)fy; const u8*kf=&kind[front<<10|(oy+r&31)<<5]; const u8*q0=FRP+(oy+r&31)*8192;
        for(s32 e=nc;e>0;){ u32 a=A[e-1]; if(a!=2&&a!=3){ e--; continue; }
            s32 c=e-1; u32 mx=(kf[ox+c&31]&3)!=0; u32 wm=a==2?511:1023;
            u32 X=(a==2?gxb:segof[y<32?32:y]->tx)-fx+c*16; X&=wm;
            while(c>0&&A[c-1]==a&&((kf[ox+c-1&31]&3)!=0)==mx&&(X>=16)&&(!mx||(ox+c&31)))c--,X-=16;
            u32 n_=e-c,libre=!c||A[c-1]&3; if(!c)sg_[pr+r][pc-1]=0;
            u8*D=d+c*2; const u8*fr=q0+(ox+c&31)*2;
            for(s32 y0=y<32?32:y,y1=y+16>256?256:y+16;y0<y1;){ s32 z; const u8*src; u32 pb,Xs;
                if(a==2){ u32 Y=(gyb+y0)&511; z=y0+(s32)(512-Y); if(z>y1)z=y1; pb=66; src=BGP+Y*528; Xs=X; }
                else { const struct seg*q=segof[y0]; z=y0+1; while(z<y1&&segof[z]->tx==q->tx)z++; pb=130; src=TXP+y0*1040; Xs=(q->tx-fx+c*16)&1023; }
                u32 h=z-y0; u8*o=D+(y0-y)*640; const u8*g=fr+(y0-y)*512;
                if(a==3&&Xs+n_*16>1024+15){ /* el texto da la vuelta a mitad del tramo */ u32 t=((1023-Xs)>>4)+1; bshift(src,130,(Xs+t*16)&1023,0,o+t*2,h,n_-t,0); bshift(src,130,Xs,0,o,h,t,libre); if(mx)bq(0x0fca0000,~0u,o,g,g+(FMP-FRP),o,80-2*n_,64-2*n_,64-2*n_,80-2*n_,h,n_); }
                else if(!mx)bshift(src,pb,Xs,0,o,h,n_,libre);
                else if(libre||!(Xs&15)){ u32 s_=Xs&15,w=n_+(s_!=0),x=s_?2:0; bq((s_?16-s_:0)<<28|0x0fdc0000,~0u,g+(FMP-FRP)-x,g-x,src+(Xs>>4)*2,o-x,64-2*w,64-2*w,pb-2*w,80-2*w,h,w); }
                else { bshift(src,pb,Xs,0,o,h,n_,0); bq(0x0fca0000,~0u,o,g,g+(FMP-FRP),o,80-2*n_,64-2*n_,64-2*n_,80-2*n_,h,n_); }
                y0=z; }
            e=c; } }
    /* frente opaco */
    for(u32 r=0;r<nr;r++){ u8*A=act[r],*d=pic+(pr+r)*16*640+pc*2; u32 gr=(oy+r)&(pmode==1?15:31);
        for(u32 c=0;c<nc;){ u32 gc=(ox+c)&31; if(A[c]!=1){ c++; continue; } u32 e=c+1,x=gc+1; while(e<nc&&x<32&&A[e]==1)e++,x++;
            u32 w=e-c; bq(0x09f00000,~0u,0,0,FRP+gr*8192+gc*2,d+c*2,0,0,64-2*w,80-2*w,16,w); c=e; } }
    /* modo 2: las fichas encima; donde son opacas basta copiarlas */
    if(pmode==2)for(u32 r=0;r<nr;r++){ u8*A=act[r],*V=ovl[r],*d=pic+(pr+r)*16*640+pc*2; s32 y=32+(s32)r*16-(s32)fy,y1=y+16>256?256:y+16,ya=y<32?32:y;
        #define TV(c) (A[c]==5?1:(A[c]==1||A[c]==2)&&V[c]?2:0)
        for(u32 c=0;c<nc;){ u32 t=TV(c); if(!t){ c++; continue; } u32 X=(OX+c*16)&511,e=c+1; while(e<nc&&TV(e)==t&&X+(e-c)*16<512)e++;
            for(s32 y0=ya;y0<y1;){ u32 Y=((bgon&1?s->by0:s->by1)+y0)&255; s32 z=y0+(s32)(256-Y); if(z>y1)z=y1; u8*o=d+c*2+(y0-y)*640; const u8*q=TXP+Y*528;
                if(t==1)bshift(q,66,X,0,o,z-y0,e-c,0); else bover(q,q+RING,66,X,o,z-y0,e-c); y0=z; } c=e; } }
    /* las celdas de la CPU no esperan al blitter, que no las toca, salvo en el modo 1 si tienen algun sprite del blitter */
    #define RCPU(q) for(u32 r=0;r<nr;r++){ u8*F=&frc[pr+r][pc]; for(u32 c=0;c<nc;c++)if(act[r][c]==4&&(q)){ u32 b=c,e=c+1; while(e<nc&&act[r][e]==4&&(c=e,q))e++; c=b; \
            runcpu(s,(s32)c*16-(s32)fx,32+(s32)r*16-(s32)fy,e-c,&F[c],bgr,ton&&tne[r],tr,oy+r,ox+c,pic+(pr+r)*16*640+(pc+c)*2); c=e-1; } }
    u32 va=!bq_run; if(va)bq_va();
    hud(back); e1cpu+=ncpu; if(!va&&!bq_run)va=1,bq_va();
    if(pmode!=1)for(u32 k=0;k<nspl;k++)bl[k]=spl[k].cpu?-1:bobget(spl[k].at);
    if(ncpu){ if(pmode==1){ RCPU(!(F[c]&1)) } else RCPU(1) }
    if(!va)bq_va();
    /* modo 1, celdas de la CPU con sprites del blitter: se hacen aparte y el blitter las copia al final, sin que nadie espere */
    if(ncpu&&pmode==1){ u32 na=0; for(u32 r=0;r<nr;r++){ u8*F=&frc[pr+r][pc]; for(u32 c=0;c<nc;c++)if(act[r][c]==4&&F[c]&1){ u32 e=c+1; while(e<nc&&act[r][e]==4&&F[e]&1)e++; u32 n_=e-c; u8*d=pic+(pr+r)*16*640+(pc+c)*2,*o=d;
            if(na+n_<=40)o=APAR(bqn)+na*2; else { bq_mas(); while(bq_run); }
            runcpu(s,(s32)c*16-(s32)fx,32+(s32)r*16-(s32)fy,n_,&F[c],bgr,ton&&tne[r],tr,oy+r,ox+c,o);
            if(o!=d){ na+=n_; bq(0x09f00000,~0u,0,0,o,d,0,0,80-2*n_,80-2*n_,16,n_); } c=e-1; } } }
    if(pmode!=1)bobs(pic,clip,bl);
    segcols(); 
    while(ready>=0);
    { struct bq*q=bqw; q->c=back<<16; q->size=0; bqw=q+1; }
    ultima=back; e1frames++; bq_mas(); return 1; }
