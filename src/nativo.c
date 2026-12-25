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
#define BOBP ((u8*)chipbase+0x1ab000)           /* 256 BOBs: 256 bytes de dibujo y 256 de mascara */
extern u8 gdirty[2048]; extern void markall(void);
extern void c2p16(const u8*ck,u8*d,u32 ps,u32 rs,u16*mk);
struct bq { u32 con,fl,c,b,a,d; u16 mc,mb,ma,md; u16 size,pad; } __attribute__((packed,aligned(2)));
extern struct bq *bq_rd,*bq_wr,bqbuf[]; extern volatile u8 bq_run; extern void bq_kick(void);
static u32 stamp[2048],tstamp[1024],tsum[1024]; static u8 kind[2048],tnz[16]; static u32 scnt;
static u32 sig[3][PROWS][PCOLS]; static u32 hsig[3][4];
static s32 wx,wy,lgx,lgy,cx0,cy0; static u32 fp1=9; static s32 e1ok;
u32 e1fl,e1on=1,e1frames,e1cpu,e1blits;              /* para las pruebas */
static u8 ls1[256],zseen[256]; static u32 lsver,zpend;
static u16 bobk[16384]; static u16 bkey[256]; static u32 bpst[256],bused[256]; static u8 bempty[256],bhole[256]; static u32 hole,holes; static u32 bnext;
static u32 psnap[256][32],pst[256],pchk[256];
#define FC P8(CAPAS)                            /* frente en plumas, 512x512 */
#define TXC P8(CAPAS+0x40000)                   /* texto, 1024x256 */
#define BC(l) P8(CAPAS+0x80000+(l)*0x40000)     /* fondos de fichas, 512x512 */
#define NOIN __attribute__((noinline))
#define GC P8(CAPAS+0x100000)                    /* pagina grafica de detras, 512x512 */
extern void c2p_blk(u8*c,u8*p,u32 n,u32 g,u32 skip);
extern void ovr(u8*d,const u8*s,u32 n),cpyl(u8*d,const u8*s,u32 n); extern u32 c2pskip;
static u32 tkey[2][4096];                       /* lo que hay en cada ficha de BC */
static u8 cc[256] __attribute__((aligned(4))); static u16 mk[16];

static void e1_sigs(void){ for(u32 i=0;i<3*PROWS*PCOLS;i++)((u32*)sig)[i]=0; }
static void bob_flush(void){ for(u32 i=0;i<8192;i++)((u32*)tkey)[i]=0; for(u32 i=0;i<16384;i++)bobk[i]=0; for(u32 i=0;i<256;i++)bkey[i]=0,bused[i]=0; }
static void text_flush(void){ for(u32 i=0;i<16;i++)tnz[i]=0; for(u32 i=0;i<1024;i++)tstamp[i]=0; }
void e1_flush(void){ markall(); text_flush(); bob_flush(); e1_sigs(); e1ok=0; for(u32 i=0;i<12;i++)((u32*)hsig)[i]=0;
    for(u32 i=0;i<256;i++){ ls1[i]=palc[256+i]?255:0; zseen[i]=0; } ls1[0]=palc[256]?255:0; }
static void ls1_change(u32 k,u16 c){            /* cambia el color k de sprites o texto */
    if(!c&&k>15&&ls1[k])zpend=1;
    if(c&&!ls1[k]){ ls1[k]=255; if(zseen[k]){ zseen[k]=0; lsver|=1; if(k<16)lsver|=2; } } }
static u32 remap,rmt; static u16 ztime[256];
static void e1_remap(u32 j){ if(j<256){ if(!remap)remap=1,rmt=frames; } else if(ls1[j-256]){ ls1[j-256]=255; lsver|=j<272?3:1; } }     /* indice sin pluma propia que cambia de color */
static u16 tpor[16];                            /* colores de texto 0-15 en cualquier tramo de la zona de juego: el raster los cambia bajo el marcador */
static void ls1_zero(void){                     /* un color que se queda a 0 pasa a transparente (en un fundido, no enseguida) */
    for(u32 k=0;k<16;k++)tpor[k]=0;
    for(u32 i=1,l=99;i<nsg;i++)if(sg[i].pal!=l&&sg[i].y<254){ l=sg[i].pal; u32*a=(u32*)tpal[l],*b=(u32*)tpor; for(u32 k=0;k<8;k++)b[k]|=a[k]; }
    for(u32 k=0;k<16;k++)if(tpor[k])ls1_change(k,1);
    if(ls1[0]&&!tpor[0]){ ls1[0]=0; zseen[0]=1; lsver|=3; }
    for(u32 k=frames&7;k<256;k+=8)if(ls1[k]){ if(k<16?tpor[k]:palc[256+k])ztime[k]=0; else if(++ztime[k]>5){ ztime[k]=0; ls1[k]=0; zseen[k]=1; lsver|=k<16?3:1; } }
    static u32 uz; if(zpend&&frames-uz>4){ zpend=0; uz=frames; for(u32 k=16;k<256;k++)if(ls1[k]&&!palc[256+k]){ ls1[k]=0; zseen[k]=1; lsver|=1; } } }      /* fuera del texto, a la vez y como mucho cada 5 cuadros */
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
static void conv(u32 pg,u32 g){
    u32 cy=g>>5,cx=g&31,i=pg<<10|g; gdirty[i]=0; gv2ck(P16(S_GV+pg*0x80000+cy*0x4000+cx*32),1024);
    stamp[i]=++scnt<<2|3;
    if(pg==fp1){ u32*q=(u32*)(FC+cy*8192+cx*16),*c=(u32*)cc; for(u32 r=0;r<16;r++,q+=128,c+=4){ q[0]=c[0];q[1]=c[1];q[2]=c[2];q[3]=c[3]; }
        u32 o=0; { const u32*g=P32(S_GV+pg*0x80000+cy*0x4000+cx*32); for(u32 r=0;r<16;r++,g+=256)for(u32 k=0;k<8;k++)o|=g[k]; } c2p16(cc,FRP+cy*8192+cx*2,64,512,mk); u32 k=kindof(); kind[i]=k|(o&0x10001?4:0);      /* 4: con indices impares, que se mezclan si hay translucidez */
        if(k==1){ u16*d=(u16*)(FMP+cy*8192+cx*2); for(u32 r=0;r<16;r++){ u32 v=mk[r]; for(u32 p=0;p<8;p++){ *d=v; d+=32; } } } }
    else { u32*q=(u32*)(GC+cy*8192+cx*16),*c=(u32*)cc; for(u32 r=0;r<16;r++,q+=128,c+=4){ q[0]=c[0];q[1]=c[1];q[2]=c[2];q[3]=c[3]; }
        u8*d=BGP+cy*8448+cx*2; c2p16(cc,d,66,528,mk); if(!cx)c2p16(cc,d+64,66,528,mk); kind[i]=kindof(); } }
static u32 textsum(u32 g){ u32 s=1; for(u32 p=0;p<4;p++){ u16*t=P16(S_TV+p*0x20000+(g>>6)*2048+(g&63)*2); for(u32 r=0;r<16;r++,t+=64)s=(s<<1|s>>31)+*t; } return s; }
static void textconv(u32 g){
    u32 cy=g>>6,cx=g&63; u8*t=P8(S_TV+cy*2048+cx*2); u32*d=(u32*)cc; tsum[g]=textsum(g); tstamp[g]=++scnt;
    for(u32 r=0;r<16;r++,t+=128)for(u32 k=0;k<2;k++){ u32 a=t[k],b=t[0x20000+k],c=t[0x40000+k],e=t[0x60000+k];
        d[0]=xp[a][0]|xp[b][0]<<1|xp[c][0]<<2|xp[e][0]<<3; d[1]=xp[a][1]|xp[b][1]<<1|xp[c][1]<<2|xp[e][1]<<3; d+=2; }
    for(u32 i=0;i<256;i++)cc[i]=lspen(cc[i]);
    { u32*q=(u32*)(TXC+cy*16384+cx*16),*c=(u32*)cc; for(u32 r=0;r<16;r++,q+=256,c+=4){ q[0]=c[0];q[1]=c[1];q[2]=c[2];q[3]=c[3]; } }
    u8*q=TXP+cy*16640+cx*2; c2p16(cc,q,130,1040,mk); if(!cx)c2p16(cc,q+128,130,1040,mk); if(kindof())tnz[g>>6]=1; }
static u32 patstamp(u32 c){                     /* sello del dibujo c: cambia con su contenido */
    if(pchk[c]!=frames+1){ pchk[c]=frames+1; u32*a=P32(S_PCG+0x8000+c*128),*b=psnap[c],i=0; while(i<32&&a[i]==b[i])i++; if(i<32||!pst[c]){ for(i=0;i<32;i++)b[i]=a[i]; pst[c]=++scnt; } }
    return pst[c]; }
#define BOBC P8(CAPAS+0x140000)                 /* los BOB en puntos, 256 x 256 bytes */
static void sprck(u32 at,s32 dx,s32 dy,u8*o){    /* pinta el sprite con atributo at en la celda o (16x16) desplazado */
    const u32*g=P32(S_PCG+0x8000+(at&255)*128); u32 hi=at>>4&0xf0;
    for(s32 j=0;j<16;j++){ s32 y=dy+j; if(y<0||y>15)continue; const u32*q=g+(at&0x8000?15-j:j);
        for(u32 k=0;k<2;k++){ u32 v=q[k*16]; if(!v)continue; s32 x=dx+((at&0x4000?1-k:k)<<3); if(x<=-8||x>=16)continue;
            for(s32 i=0;i<8;i++,v<<=4){ u32 w=v>>28; if(!w)continue; s32 xx=x+(at&0x4000?7-i:i); if((u32)xx<16){ u32 p=ls1[hi|w]; if(p==255||!p)p=lspen(hi|w); if(p)o[y*16+xx]=p; else hole=1; } } } } }
static s32 bobget(u32 at){                      /* BOB del sprite; -1 si no pinta nada */
    u32 c=at&255,key=c|(at>>8&15)<<8|(at>>14&3)<<12,st=patstamp(c),e=bobk[key];
    if(e){ e--; if(bpst[e]==st){ bused[e]=frames; hole=bhole[e]; return bempty[e]?-1:(s32)e; } }
    else { u32 n=0; do{ bnext=(bnext+1)&255; }while(bused[bnext]==frames&&++n<256); e=bnext; if(bpst[e]&&bobk[bkey[e]]==e+1)bobk[bkey[e]]=0; bobk[key]=e+1; bkey[e]=key; }
    bpst[e]=st; bused[e]=frames; for(u32 i=0;i<64;i++)((u32*)cc)[i]=0;
    hole=0; sprck(at,0,0,cc); bhole[e]=hole; u8*d=BOBP+e*512; c2p16(cc,d,2,16,mk); bempty[e]=!kindof(); cpyl(BOBC+e*256,cc,256);
    u32*m=(u32*)(d+256); for(u32 r=0;r<16;r++){ u32 v=mk[r]; v|=v<<16; *m++=v;*m++=v;*m++=v;*m++=v; }
    return bempty[e]?-1:(s32)e; }

/* ---- cola del blitter ---- */
static inline void bq(u32 con,u32 fl,const void*c,const void*b,const void*a,void*d,u32 mc,u32 mb,u32 ma,u32 md,u32 h,u32 w){
    struct bq*q=bq_wr; q->con=con;q->fl=fl;q->c=(u32)c;q->b=(u32)b;q->a=(u32)a;q->d=(u32)d;q->mc=mc;q->mb=mb;q->ma=ma;q->md=md;q->size=h<<9|w; bq_wr=q+1; e1blits++; }
/* copia desplazada: h filas de n celdas desde (X,Y) de un plano de bytes pb a d; libre: la palabra de la izquierda se puede ensuciar */
static void bshift(const u8*src,u32 pb,u32 X,u32 Y,u8*d,u32 h,u32 n,u32 libre){
    src+=Y*pb*8+(X>>4)*2; u32 s=X&15;
    if(!s)bq(0x09f00000,~0u,0,0,src,d,0,0,pb-2*n,80-2*n,h,n);
    else { u32 r=16-s,w=n+1; if(libre)bq(r<<28|0x09f00000,~0u,0,0,src,d-2,0,0,pb-2*w,80-2*w,h,w);
        else bq(0x07ca0000|r<<12,0x0000ffff,d-2,src,0,d-2,80-2*w,pb-2*w,0,80-2*w,h,w); } }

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
                for(u32 y=0;y<16;y++,Y1++,g+=512,o+=W){ for(u32 x=0;x<16;x++){ u32 v=g[x]&255; if(!v)continue;
                    if(!(v&1)){ u32 p=lg[v]; o[x]=p==255?getpen(v):p; continue; }
                    u32 a=v&~1u; a=a?pen[a]?pen[a]:getpen(a):p0; u32 b=o[x]; if(b1){ u32 w=b1[(Y1&511)*512+((X1+x)&511)]&255; if(w)b=pen[w]?pen[w]:getpen(w); } o[x]=getblend(a,b); } } } }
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
u32 e1tiles; static u32 tbon;                   /* el fondo de fichas 0 ocupa en chip el sitio de la segunda pagina grafica */
NOIN static void tileplanar(u32 t){
    const u32*o=(u32*)(BC(0)+(t>>6)*4096+(t&63)*8); u8*d=BGP+(t>>6)*8*528+(t&63); u32 dup=(t&63)<2?64:0;
    for(u32 j=0;j<8;j++,o+=128,d+=528){ u32 a=o[0],b=o[1],x;       /* transpuesta de 8x8 bits */
        if(a|b){ x=(a^a>>7)&0x00aa00aa; a^=x^x<<7; x=(b^b>>7)&0x00aa00aa; b^=x^x<<7;
            x=(a^a>>14)&0xcccc; a^=x^x<<14; x=(b^b>>14)&0xcccc; b^=x^x<<14;
            x=(a&0xf0f0f0f0)|(b>>4&0x0f0f0f0f); b=(a<<4&0xf0f0f0f0)|(b&0x0f0f0f0f); a=x; }
        u8*e=d; do{ e[0]=b; e[66]=b>>8; e[132]=b>>16; e[198]=b>>24; e[264]=a; e[330]=a>>8; e[396]=a>>16; e[462]=a>>24; if(e!=d)break; e+=dup; }while(dup); } }
NOIN static void tileconv(u32 l,u32 t,u32 c){        /* ficha de 8x8 a plumas */
    u32*g=P32(S_PCG+0x8000+(c&255)*32); u32*o=(u32*)(BC(l)+(t>>6)*4096+(t&63)*8); u8*L=ls1+(c>>4&0xf0); e1tiles++;
    s32 st=1; if(c&0x8000)g+=7,st=-1;
    { static u32 us[8]; u32 u=0; for(u32 j=0;j<8;j++)us[j]=g[(s32)j*st]; for(u32 j=0;j<8;j++)for(u32 v=us[j];v;v<<=4)u|=1u<<(v>>28);       /* plumas al dia antes de pintar */
      u&=~1u; for(u32 w=1;u>>w;w++)if(u>>w&1&&(L[w]==255||!L[w]))lspen(L-ls1+w); }
    u32 z=L[0]; L[0]=0;      /* el indice 0 siempre es transparente */
    for(u32 j=0;j<8;j++,o+=128,g+=st){ u32 v=*g; if(!v){ o[0]=o[1]=0; continue; }
        #define NB(s) L[v>>(s)&15]
        if(c&0x4000){ o[0]=NB(0)<<24|NB(4)<<16|NB(8)<<8|NB(12); o[1]=NB(16)<<24|NB(20)<<16|NB(24)<<8|NB(28); }
        else { o[0]=NB(28)<<24|NB(24)<<16|NB(20)<<8|NB(16); o[1]=NB(12)<<24|NB(8)<<16|NB(4)<<8|NB(0); } }
    L[0]=z; }

static u16 mapc[2][64][64]; static u8 nb[2][64][104],nf[64][104]; static u32 lv[2];     /* copia del mapa, fichas no vacias (con las primeras columnas repetidas), version */
static u8 tbk[16][PCOLS];                       /* fondo 0 en cada celda de pantalla: nada, algo, opaco */
NOIN static void bgtiles(u32 l,u32 map,u32 tx,u32 ty,u32 nt){        /* pone al dia las fichas visibles de la capa l en BC */
    static struct { u32 map,tx,ty; } st[2]; static u32 pss[2][64],pin[2][2]; u32 go=st[l].map!=map||st[l].tx!=tx||st[l].ty!=ty||!tkey[l][ty*64+tx]; u16*m=&SPR(map);
    st[l].map=map;st[l].tx=tx;st[l].ty=ty;
    for(u32 p=0;p<64;p++)if(pin[l][p>>5]>>(p&31)&1){ u32 z=patstamp(p); if(pss[l][p]!=z){ pss[l][p]=z; go=1; } }
    if(!go)for(u32 y=0;y<nt&&!go;y++){ u32 r=ty+y&63; u32*a=(u32*)(m+r*64),*b=(u32*)mapc[l][r]; for(u32 k=tx>>1,e=k+17;k<=e;k++)if(a[k&31]!=b[k&31]){ go=1; break; } }
    if(!go)return; pin[l][0]=pin[l][1]=0; u32 ch=0;
    static u32 bchk[256],bst[256]; static u32 tick; tick++;
    for(u32 y=0;y<nt;y++){ u32 r=ty+y&63; u16*t=m+r*64,*mc=mapc[l][r]; u32*K=tkey[l]+r*64; u8*N=nb[l][r];
        for(u32 x=0;x<36;x++){ u32 k=(tx&~1)+x&63,c=t[k],cd=c&255; mc[k]=c; if(bchk[cd]!=tick){ bchk[cd]=tick; u32 z=patstamp(cd>>2),*q=P32(S_PCG+0x8000+cd*32); pss[l][cd>>2]=z; bst[cd]=z<<1|((q[0]|q[1]|q[2]|q[3]|q[4]|q[5]|q[6]|q[7])!=0); }
            pin[l][cd>>7]|=1u<<(cd>>2&31); u32 z=(bst[cd]<<15^c)|0x80000000; if(K[k]!=z){ K[k]=z; ch=1; tileconv(l,r<<6|k,c); N[k]=bst[cd]&1; if(k<40)N[k+64]=N[k]; if(tbon&&!l){ u32 f=1; const u32*o=(u32*)(BC(0)+r*4096+k*8); for(u32 j=0;j<8&&f;j++,o+=128){ u32 a=o[0],b=o[1]; if(((a-0x01010101)&~a|(b-0x01010101)&~b)&0x80808080)f=0; } nf[r][k]=f; if(f)tileplanar(r<<6|k); if(k<40)nf[r][k+64]=f; } } } }
    if(ch)lv[l]++; }

/* ---- marcador: 4 tiras de 8 lineas, con el motor general ---- */
static void splane(u32 ymax); static void rowline(const struct seg*s,u32 y);
static void hud(u32 bk){
    u32 h=0,done=0; const struct seg*s=&sg[0];
    for(u32 n=0;n<128;n++){ u16*q=&SPR(n*8); if(!(q[3]&3)||(q[1]&1023)>=48||!(q[1]&1023)||(q[0]&1023)>=272)continue; h=(h<<5|h>>27)+*(u32*)q+(q[2]<<3)+(q[3]&3)+patstamp(q[2]&255); }
    h=h*31+s->r1+s->r2+s->bc*7;
    for(u32 k=0;k<4;k++){ u32 a=h|1; for(u32 p=0;p<4;p++){ u32*t=P32(S_TV+p*0x20000+((k*8+s->ty)&1023)*128+(s->tx>>3&127&~3)); for(u32 r=0;r<8;r++,t+=24)for(u32 i=0;i<8;i++)a=(a<<1|a>>31)+*t++; }
        if(hsig[bk][k]==a)continue; hsig[bk][k]=a; if(!done){ done=1; splane(32); }
        for(u32 y=k*8;y<k*8+8;y++)rowline(s,y);
        c2p_rows(ck,HUD(bk)+k*8*640+4,8); } }

/* ---- un cuadro de la fase; 0 si no puede ---- */
static u8 act[PROWS][PCOLS],frc[PROWS][PCOLS]; static u32 bfr[PROWS][PCOLS];
static void segcols(void);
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
    u32 front=pg[0],back_=n>1?pg[1]:9; if(fp1!=front){ fp1=front; markall(); e1ok=0; }
    ls1_zero(); if(remap&&frames-rmt>8){ remap=0; markall(); }
    if(lsver){ e1fl++; if(lsver&2)text_flush(); bob_flush(); e1_sigs(); lsver=0; }
    s32 gx=s->gx[front*4],gy=s->gx[front*4+1]+32;
    if(!e1ok){ wx=gx&511; wy=gy&511; e1ok=1; cx0=-1000; } else { wx+=((gx-lgx+256)&511)-256; wy+=((gy-lgy+256)&511)-256; } 
    s32 ox=wx>>4,oy=wy>>4; u32 fx=wx&15,fy=wy&15,nc=fx?17:16,nr=fy?15:14;
    if(ox-cx0<1||ox-cx0>22||oy-cy0<1||oy-cy0>4){ cx0=ox-(cx0==-1000?11:gx-lgx<0&&ox-cx0<1?22:ox-cx0>22?1:11); cy0=oy-(oy-cy0>4?1:oy-cy0<1&&cy0!=0?4:2); e1_sigs(); }
    lgx=gx; lgy=gy; u32 pc=ox-cx0,pr=oy-cy0;
    while(bq_run); bq_rd=bq_wr=bqbuf;
    u8*pic=PIC(back); vx=pc*16+fx; vy=pr*16+fy; u32(*sg_)[PCOLS]=sig[back];
    /* texto que se ve: comprueba por turnos si ha cambiado */
    u32 trh[16],tne[16]; for(u32 r=0;r<nr;r++)trh[r]=tne[r]=0;
    if(ton){ static u8 tall[16]; static u32 tver,tcnt; if(!tstamp[32]){ for(u32 r=0;r<16;r++)tall[r]=0; }
        for(u32 z=0;z<24;z++){ tcnt=tcnt>=1023?128:tcnt+1; if(tstamp[tcnt]&&tsum[tcnt]!=textsum(tcnt))textconv(tcnt),tver++; }     /* por turnos, por si el juego lo cambia */
        for(u32 r=0;r<nr;r++){ s32 y0=32+(s32)r*16-(s32)fy,y1=y0+16; if(y0<32)y0=32; if(y1>256)y1=256; u32 h=0; const struct seg*q=0;
            for(s32 y=y0;y<y1;y++){ if(segof[y]==q)continue; q=segof[y]; h=h*37+((q->tx-gx)&1023)+(y<<10); }
            for(u32 cy=y0>>4,ce=(y1-1)>>4;cy<=ce;cy++){
                if(!tall[cy]){ tall[cy]=1; for(u32 g=cy<<6,e=g+64;g<e;g++)if(!tstamp[g])textconv(g),tver++; }
                tne[r]|=tnz[cy]; }
            trh[r]=h+tver*0x1001; } }
    u32 tfront=ton&&pt<=pq;
    /* sprites y fondos de fichas */
    nspl=0; u32 bgon=son?s->bc&9:0,bgr=0; if(bgon&&SPR(0x810)&3)return 0;
    for(u32 r=0;r<PROWS;r++)for(u32 k=0;k<PCOLS/4;k++)((u32*)frc[r])[k]=0;
    /* un punto de sprite con indice pero de color 0 tapa los sprites y fichas de debajo y deja ver los graficos (los espejos de la 17):
     * eso lo hace la CPU, y con el todo sprite que quede debajo de uno hecho por la CPU, porque los del blitter van despues */
    u32 hk[4]={0,0,0,0}; holes=0;
    if(son)for(s32 k=127;k>=0;k--){ u16*q=&SPR(k*8); u32 p=q[3]&3; if(!p)continue; s32 x=(q[0]&1023)-16,y=(q[1]&1023)-16; if(x<=-16||x>=256||y<=16||y>=(s32)clip)continue;
        spl[nspl].x=x;spl[nspl].y=y;spl[nspl].at=q[2];spl[nspl].pr=p; u32 c=spl[nspl].cpu=ps||(bgon&&p<3)||tr||(tfront&&ps>=pt);
        bobget(q[2]); if(hole){ holes=1; hk[nspl>>5]|=1u<<(nspl&31); if(bgon&&!c)spl[nspl].cpu=1; } nspl++; }
    if(holes&&!ps&&!tr)for(u32 p=3;p;p--)for(s32 k=nspl-1;k>=0;k--){ if(spl[k].pr!=p)continue; u32 h=hk[k>>5]>>(k&31)&1; if(!h&&!spl[k].cpu)continue;
        for(s32 j=nspl-1;j>=0;j--){ if(j==k||spl[j].pr>p||(spl[j].pr==p&&j>k))continue; s32 a=spl[j].x-spl[k].x,b=spl[j].y-spl[k].y; if(a>-16&&a<16&&b>-16&&b<16)spl[j].cpu=spl[k].cpu=1; } }
    for(u32 k=0;k<nspl;k++){ s32 a=vx+spl[k].x,b=vy+spl[k].y-32; u32 v=spl[k].cpu?2:1; u8*f=&frc[b>>4][a>>4]; f[0]|=v; if(a&15)f[1]|=v; if(b&15){ f[PCOLS]|=v; if(a&15)f[PCOLS+1]|=v; } }
    u32 tb=n==1&&bgon&1&&ps>pq; if(tb!=tbon){ tbon=tb; bob_flush(); markall(); e1_sigs(); }
    if(bgon){ for(u32 r=0;r<nr;r++)for(u32 c=0;c<nc;c++)bfr[r][c]=0;
        for(u32 l=0;l<2;l++)if(bgon>>(l*3)&1){ u32 bc=s->bc>>(l*3); s32 X=((l?s->bx1:s->bx0)-fx)&511,Y=((l?s->by1:s->by0)+32-fy)&511; bgtiles(l,(bc>>1&3)==1?0xe000:0xc000,X>>3,Y>>3,nr*2+1);
            u32 rl=(((l?s->bx1:s->bx0)-gx)&511)<<9|(((l?s->by1:s->by0)-gy)&511); rl=rl*0x1003+lv[l]*0x10001+l+1; u32 mx=X&7,my=Y&7,tx=X>>3,ty=Y>>3;
            for(u32 r=0;r<nr;r++){ u32 t[9]; const u32*a=(u32*)&nb[l][ty+r*2&63][tx],*b=(u32*)&nb[l][ty+r*2+1&63][tx],*c=(u32*)&nb[l][ty+r*2+2&63][tx];
                if(my)for(u32 k=0;k<9;k++)t[k]=a[k]|b[k]|c[k]; else for(u32 k=0;k<9;k++)t[k]=a[k]|b[k];
                const u8*q=(u8*)t; u32*B=bfr[r]; for(u32 c=0;c<nc;c++,q+=2)if(q[0]|q[1]|(mx?q[2]:0)){ B[c]=B[c]*3+rl; bgr|=1u<<l; }
                if(tb&&!l){ a=(u32*)&nf[ty+r*2&63][tx],b=(u32*)&nf[ty+r*2+1&63][tx],c=(u32*)&nf[ty+r*2+2&63][tx]; if(my)for(u32 k=0;k<9;k++)t[k]=a[k]&b[k]&c[k]; else for(u32 k=0;k<9;k++)t[k]=a[k]&b[k];
                    q=(u8*)t; for(u32 c=0;c<nc;c++,q+=2)if(q[0]&q[1]&(mx?q[2]:1))tbk[r][c]=2; else tbk[r][c]=B[c]!=0; } } } }
    /* celdas: que hay que hacer con cada una */
    s32 gxb=n>1?s->gx[back_*4]:0,gyb=n>1?s->gx[back_*4+1]:0; if(tb)gxb=s->bx0,gyb=s->by0; u32 rel=((gxb-s->gx[front*4])&511)<<9|((gyb-s->gx[front*4+1])&511),ncpu=0;
    if(n>1){ u32 X=(gxb-fx)>>4,Y=(gyb+32-fy)>>4; for(u32 r=0;r<=nr;r++)for(u32 c=0;c<=nc;c++){ u32 g=((Y+r)&31)<<5|((X+c)&31); if(gdirty[back_<<10|g])conv(back_,g); } }
    for(u32 r=0;r<PROWS;r++)for(u32 c=0;c<PCOLS;c++)if(frc[r][c]&&(r<pr||r>=pr+nr||c<pc||c>=pc+nc))sg_[r][c]=0;
    for(u32 r=0;r<nr;r++){ u32*S=&sg_[pr+r][pc]; u8*F=&frc[pr+r][pc]; u32 by=(gyb+32+r*16-fy)&511,bx0=(gxb-fx)&511;
        for(u32 c=0;c<nc;c++){ u32 g=((oy+r)&31)<<5|((ox+c)&31),j=front<<10|g; if(gdirty[j])conv(front,g); u32 h=stamp[j],k=kind[j]&3,a=1,bk=0,bl=tr&&kind[j]&4;
            if(k!=2||bl){
                if(n>1){ u32 bx=bx0+c*16,q=back_<<10|(by>>4)<<5|(bx>>4&31),lo=kind[q],hi=lo; h+=stamp[q]*3+rel*0x2001;
                    #define ADD(q1) { u32 z=q1; h+=stamp[z]*5; z=kind[z]; if(z<lo)lo=z; if(z>hi)hi=z; }
                    if(bx&15)ADD(back_<<10|(by>>4)<<5|((bx>>4)+1&31)); if(by&15){ ADD(back_<<10|((by>>4)+1&31)<<5|(bx>>4&31)); if(bx&15)ADD(back_<<10|((by>>4)+1&31)<<5|((bx>>4)+1&31)); }
                    bk=lo==2?2:hi?1:0; }
                else if(tb){ bk=tbk[r][c]; h+=bfr[r][c]*3; }
                if(bl||tb&&bfr[r][c]&&bk!=2)a=4,h+=trh[r]*7; else if(bk==2)a=2; else if(ton&&!tfront&&tne[r]){ h+=trh[r]*7; a=bk?4:3; } else a=bk?2:1; }
            if(tfront&&tne[r]){ a=4; h+=trh[r]*7; }
            u32 f=F[c]; if(ps>pq&&k==2&&!bl)f=0; else if(bgon&&!tb&&bfr[r][c]){ h+=bfr[r][c]; a=4; } if(f&2)a=4; h|=1;
            if(f)h=0; else if(S[c]==h)a=0;
            S[c]=h; if(a==4)ncpu++; act[r][c]=a; } act[r][nc]=0; }
    /* capa de abajo y frente en una pasada: D = frente | (fondo desplazado & ~mascara). La palabra de mas que sale a la izquierda la tapa el
     * tramo siguiente (se va de derecha a izquierda), la columna de margen o un frente opaco; si no, dos pasadas conservando lo que hay */
    for(u32 r=0;r<nr;r++){ u8*A=act[r],*d=pic+(pr+r)*16*640+pc*2; s32 y=32+(s32)r*16-(s32)fy; const u8*kf=&kind[front<<10|(oy+r&31)<<5]; const u8*q0=FRP+(oy+r&31)*8192;
        for(s32 e=nc;e>0;){ u32 a=A[e-1]; if(a!=2&&a!=3){ e--; continue; }
            s32 c=e-1; u32 mx=(kf[ox+c&31]&3)!=0; u32 wm=a==2?511:1023;
            u32 X=(a==2?gxb:segof[y<32?32:y]->tx)-fx+c*16; X&=wm;
            while(c>0&&A[c-1]==a&&((kf[ox+c-1&31]&3)!=0)==mx&&(X>=16)&&(!mx||(ox+c&31)))c--,X-=16;
            u32 n_=e-c,libre=!c||A[c-1]==1||A[c-1]==2||A[c-1]==3; if(!c)sg_[pr+r][pc-1]=0;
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
    for(u32 r=0;r<nr;r++){ u8*A=act[r],*d=pic+(pr+r)*16*640+pc*2; u32 gr=((oy+r)&31);
        for(u32 c=0;c<nc;){ u32 gc=(ox+c)&31; if(A[c]!=1){ c++; continue; } u32 e=c+1,x=gc+1; while(e<nc&&x<32&&A[e]==1)e++,x++;
            u32 w=e-c; bq(0x09f00000,~0u,0,0,FRP+gr*8192+gc*2,d+c*2,0,0,64-2*w,80-2*w,16,w); c=e; } }
    if(bq_wr!=bq_rd)bq_kick();
    hud(back);
    static s16 bl[128]; for(u32 k=0;k<nspl;k++)bl[k]=spl[k].cpu?-1:bobget(spl[k].at);
    if(ncpu){ while(bq_run); e1cpu+=ncpu;
        for(u32 r=0;r<nr;r++)for(u32 c=0;c<nc;c++)if(act[r][c]==4){ u32 e=c+1; while(e<nc&&act[r][e]==4)e++;
            runcpu(s,(s32)c*16-(s32)fx,32+(s32)r*16-(s32)fy,e-c,&frc[pr+r][pc+c],bgr,ton&&tne[r],tr,oy+r,ox+c,pic+(pr+r)*16*640+(pc+c)*2); c=e; } }
    for(u32 p=1;p<4;p++)for(u32 k=0;k<nspl;k++)if(spl[k].pr==p&&bl[k]>=0){ u32 x=vx+spl[k].x,y=vy+spl[k].y-32,s_=x&15,w=s_?2:1,h=16; if(spl[k].y+16>(s32)clip)h=clip-spl[k].y;
        u8*d=pic+y*640+(x>>4)*2; const u8*q=BOBP+bl[k]*512; bq(s_<<28|0x0fca0000|s_<<12,s_?0xffff0000:~0u,d,q,q+256,d,80-2*w,2-2*w,2-2*w,80-2*w,h,w); }
    segcols(); 
    while(ready>=0);
    { struct bq*q=bq_wr; q->c=back<<16; q->size=0; bq_wr=q+1; }
    e1frames++; bq_kick(); return 1; }
