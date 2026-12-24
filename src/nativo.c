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
static u32 stamp[2048],tstamp[1024],tsum[1024]; static u8 kind[2048],tkind[1024]; static u32 scnt;
static u32 sig[3][PROWS][PCOLS]; static u32 hsig[3][4];
static s32 wx,wy,lgx,lgy,cx0,cy0; static u32 fp1=9; static s32 e1ok;
u32 e1on=1,e1frames,e1cpu,e1blits;              /* para las pruebas */
static u8 ls1[256],zseen[256]; static u32 lsver;
static u16 bobk[16384]; static u16 bkey[256]; static u32 bpst[256],bused[256]; static u8 bempty[256]; static u32 bnext;
static u32 psnap[256][32],pst[256],pchk[256];
static u8 cc[256] __attribute__((aligned(4))); static u16 mk[16];

static void e1_sigs(void){ for(u32 i=0;i<3*PROWS*PCOLS;i++)((u32*)sig)[i]=0; }
static void bob_flush(void){ for(u32 i=0;i<16384;i++)bobk[i]=0; for(u32 i=0;i<256;i++)bkey[i]=0,bused[i]=0; }
static void text_flush(void){ for(u32 i=0;i<1024;i++)tstamp[i]=0; }
void e1_flush(void){ markall(); text_flush(); bob_flush(); e1_sigs(); e1ok=0; for(u32 i=0;i<12;i++)((u32*)hsig)[i]=0;
    for(u32 i=0;i<256;i++){ ls1[i]=palc[256+i]?255:0; zseen[i]=0; } ls1[0]=palc[256]?255:0; }
static void ls1_change(u32 k,u16 c){            /* cambia el color k de sprites o texto */
    if(c&&!ls1[k]){ ls1[k]=255; if(zseen[k]){ zseen[k]=0; lsver|=1; if(k<16)lsver|=2; } } }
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
    if(pg==fp1){ c2p16(cc,FRP+cy*8192+cx*2,64,512,mk); u32 k=kind[i]=kindof();
        if(k==1){ u16*d=(u16*)(FMP+cy*8192+cx*2); for(u32 r=0;r<16;r++){ u32 v=mk[r]; for(u32 p=0;p<8;p++){ *d=v; d+=32; } } } }
    else { u8*d=BGP+cy*8448+cx*2; c2p16(cc,d,66,528,mk); if(!cx)c2p16(cc,d+64,66,528,mk); kind[i]=kindof(); } }
static u32 textsum(u32 g){ u32 s=1; for(u32 p=0;p<4;p++){ u16*t=P16(S_TV+p*0x20000+(g>>6)*2048+(g&63)*2); for(u32 r=0;r<16;r++,t+=64)s=(s<<1|s>>31)+*t; } return s; }
static void textconv(u32 g){
    u32 cy=g>>6,cx=g&63; u8*t=P8(S_TV+cy*2048+cx*2); u32*d=(u32*)cc; tsum[g]=textsum(g); tstamp[g]=++scnt;
    for(u32 r=0;r<16;r++,t+=128)for(u32 k=0;k<2;k++){ u32 a=t[k],b=t[0x20000+k],c=t[0x40000+k],e=t[0x60000+k];
        d[0]=xp[a][0]|xp[b][0]<<1|xp[c][0]<<2|xp[e][0]<<3; d[1]=xp[a][1]|xp[b][1]<<1|xp[c][1]<<2|xp[e][1]<<3; d+=2; }
    for(u32 i=0;i<256;i++)cc[i]=lspen(cc[i]);
    u8*q=TXP+cy*16640+cx*2; c2p16(cc,q,130,1040,mk); if(!cx)c2p16(cc,q+128,130,1040,mk); tkind[g]=kindof(); }
static u32 patstamp(u32 c){                     /* sello del dibujo c: cambia con su contenido */
    if(pchk[c]!=frames+1){ pchk[c]=frames+1; u32*a=P32(S_PCG+0x8000+c*128),*b=psnap[c],i=0; while(i<32&&a[i]==b[i])i++; if(i<32||!pst[c]){ for(i=0;i<32;i++)b[i]=a[i]; pst[c]=++scnt; } }
    return pst[c]; }
static void sprck(u32 at,s32 dx,s32 dy,u8*o){    /* pinta el sprite con atributo at en la celda o (16x16) desplazado */
    const u32*g=P32(S_PCG+0x8000+(at&255)*128); u32 hi=at>>4&0xf0;
    for(s32 j=0;j<16;j++){ s32 y=dy+j; if(y<0||y>15)continue; const u32*q=g+(at&0x8000?15-j:j);
        for(u32 k=0;k<2;k++){ u32 v=q[k*16]; if(!v)continue; s32 x=dx+((at&0x4000?1-k:k)<<3); if(x<=-8||x>=16)continue;
            for(s32 i=0;i<8;i++,v<<=4){ u32 w=v>>28; if(!w)continue; s32 xx=x+(at&0x4000?7-i:i); if((u32)xx<16){ u32 p=ls1[hi|w]; if(p==255||!p)p=lspen(hi|w); if(p)o[y*16+xx]=p; } } } } }
static s32 bobget(u32 at){                      /* BOB del sprite; -1 si no pinta nada */
    u32 c=at&255,key=c|(at>>8&15)<<8|(at>>14&3)<<12,st=patstamp(c),e=bobk[key];
    if(e){ e--; if(bpst[e]==st){ bused[e]=frames; return bempty[e]?-1:(s32)e; } }
    else { u32 n=0; do{ bnext=(bnext+1)&255; }while(bused[bnext]==frames&&++n<256); e=bnext; if(bpst[e]&&bobk[bkey[e]]==e+1)bobk[bkey[e]]=0; bobk[key]=e+1; bkey[e]=key; }
    bpst[e]=st; bused[e]=frames; for(u32 i=0;i<64;i++)((u32*)cc)[i]=0;
    sprck(at,0,0,cc); u8*d=BOBP+e*512; c2p16(cc,d,2,16,mk); bempty[e]=!kindof();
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
static void bg16(u32 n,const struct seg*s,s32 sx,s32 sy,u8*o){   /* fondo n sobre la celda */
    u32 h16=SPR(0x810)&3,bc=s->bc>>(n*3); u16*m=&SPR((bc>>1&3)==1?0xe000:0xc000); u8*pc=P8(S_PCG+0x8000);
    for(s32 y=0;y<16;y++){ u32 Y=y+sy+(n?s->by1:s->by0); for(s32 x=0;x<16;x++){ u32 X=x+sx+(n?s->bx1:s->bx0),c,v;
        if(!h16){ c=m[(Y>>3&63)*64+(X>>3&63)]; u32 px=X&7,py=Y&7; if(c&0x4000)px=7-px; if(c&0x8000)py=7-py; if(!*(u32*)(pc+(c&255)*32+py*4)){ x+=7-(X&7); continue; } v=pc[(c&255)*32+py*4+(px>>1)]; v=px&1?v&15:v>>4; }
        else { c=m[(Y>>4&63)*64+(X>>4&63)]; u32 px=X&15,py=Y&15; if(c&0x4000)px=15-px; if(c&0x8000)py=15-py; v=pc[(c&255)*128+(px>>3)*64+py*4+(px>>1&3)]; v=px&1?v&15:v>>4; }
        if(v){ v|=c>>4&0xf0; u32 p=ls1[v]; if(p==255||!p)p=lspen(v); if(p)o[y*16+x]=p; } } } }
static void cellspr(const struct seg*s,s32 sx,s32 sy,u8*o){
    for(u32 pr=1;pr<4;pr++){ for(u32 i=0;i<nspl;i++)if(spl[i].pr==pr){ s32 dx=spl[i].x-sx,dy=spl[i].y-sy; if(dx>-16&&dx<16&&dy>-16&&dy<16)sprck(spl[i].at,dx,dy,o); }
        if(pr==1&&s->bc&8)bg16(1,s,sx,sy,o); if(pr==2&&s->bc&1)bg16(0,s,sx,sy,o); } }
static void celltext(s32 sx,s32 sy,u8*o){
    for(s32 y=0;y<16;y++){ s32 yy=sy+y; if(yy<0)yy=0; if(yy>255)yy=255; const struct seg*s=segof[yy]; u32 X=(s->tx+sx)&1023; u8*t=P8(S_TV+((yy+s->ty)&1023)*128); u32 c=X>>3,sh=8-(X&7);
        u32 v[4],any=0; for(u32 p=0;p<4;p++,t+=0x20000){ v[p]=(t[c]<<16|t[(c+1)&127]<<8|t[(c+2)&127])>>sh&0xffff; any|=v[p]; }
        if(!any)continue;
        for(u32 k=0;k<2;k++){ u32 h=8-k*8; for(u32 j=0;j<2;j++){ u32 w=xp[v[0]>>h&255][j]|xp[v[1]>>h&255][j]<<1|xp[v[2]>>h&255][j]<<2|xp[v[3]>>h&255][j]<<3; if(!w)continue;
            u8*d=o+y*16+k*8+j*4; for(u32 i=0;i<4;i++,w<<=8){ u32 q=w>>24; if(q){ u32 r=ls1[q]; if(r==255||!r)r=lspen(q); if(r)d[i]=r; } } } } } }
static void cellg(const struct seg*s,u32 pg,s32 sx,s32 sy,u8*o){
    u32 X=(s->gx[pg*4]+sx)&511,Y=s->gx[pg*4+1]+sy; const u16*b=P16(S_GV+pg*0x80000);
    for(u32 y=0;y<16;y++,Y++){ const u16*g=b+(Y&511)*512; for(u32 x=0;x<16;x++,o++){ u32 v=g[(X+x)&511]&255; if(v){ u32 p=lg[v]; *o=p==255?getpen(v):p; } } } }
static void cellcpu(const struct seg*s,s32 sx,s32 sy,u32 spr,u32 text,u32 tr,u8*dst){
    u32 pg[4],n=gorder(s,pg),ps=s->r1>>12&3,pt=s->r1>>10&3,pq=s->r1>>8&3; for(u32 i=0;i<64;i++)((u32*)cc)[i]=0;
    for(s32 k=2;k>=0;k--){
        if(pq==(u32)k&&n){
            for(s32 i=n-1;i>=(tr?1:0);i--)cellg(s,pg[i],sx,sy,cc);
            if(tr){ u32 X=(s->gx[pg[0]*4]+sx)&511,Y=s->gx[pg[0]*4+1]+sy; const u16*b=P16(S_GV+pg[0]*0x80000); u8*o=cc; u32 p0=pen[0]?pen[0]:getpen(0);
                const u16*b1=0; u32 X1=0,Y1=0; if(n>1){ b1=P16(S_GV+pg[1]*0x80000); X1=s->gx[pg[1]*4]+sx; Y1=s->gx[pg[1]*4+1]+sy; }
                for(u32 y=0;y<16;y++,Y++,Y1++){ const u16*g=b+(Y&511)*512; for(u32 x=0;x<16;x++,o++){ u32 v=g[(X+x)&511]&255; if(!v)continue;
                    u32 a=v&~1u; a=a?pen[a]?pen[a]:getpen(a):p0; if(!(v&1)){ *o=a; continue; }
                    u32 b=*o; if(b1){ u32 w=b1[(Y1&511)*512+((X1+x)&511)]&255; if(w)b=pen[w]?pen[w]:getpen(w); } *o=getblend(a,b); } } } }
        if(pt==(u32)k&&text)celltext(sx,sy,cc);
        if(ps==(u32)k&&spr)cellspr(s,sx,sy,cc); }
    c2p16(cc,dst,80,640,mk); }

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
static u8 act[PROWS][PCOLS],frc[PROWS][PCOLS],bfr[PROWS][PCOLS];
static void segcols(void);
static s32 native(void){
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
    if(lsver){ if(lsver&2)text_flush(); bob_flush(); e1_sigs(); lsver=0; }
    s32 gx=s->gx[front*4],gy=s->gx[front*4+1]+32;
    if(!e1ok){ wx=gx&511; wy=gy&511; e1ok=1; cx0=-1000; } else { wx+=((gx-lgx+256)&511)-256; wy+=((gy-lgy+256)&511)-256; } 
    s32 ox=wx>>4,oy=wy>>4; u32 fx=wx&15,fy=wy&15,nc=fx?17:16,nr=fy?15:14;
    if(ox-cx0<1||ox-cx0>22||oy-cy0<1||oy-cy0>4){ cx0=ox-(cx0==-1000?11:gx-lgx<0&&ox-cx0<1?22:ox-cx0>22?1:11); cy0=oy-(oy-cy0>4?1:oy-cy0<1&&cy0!=0?4:2); e1_sigs(); }
    lgx=gx; lgy=gy; u32 pc=ox-cx0,pr=oy-cy0;
    while(bq_run); bq_rd=bq_wr=bqbuf;
    u8*pic=PIC(back); vx=pc*16+fx; vy=pr*16+fy; u32(*sg_)[PCOLS]=sig[back];
    /* texto que se ve: comprueba por turnos si ha cambiado */
    u32 trh[16],tne[16]; for(u32 r=0;r<nr;r++)trh[r]=tne[r]=0;
    if(ton)for(u32 r=0;r<nr;r++){ s32 y0=32+(s32)r*16-(s32)fy,y1=y0+16; if(y0<32)y0=32; if(y1>256)y1=256; u32 h=0,lt=~0u; const struct seg*q=0;
        for(s32 y=y0;y<y1;y++){ if(segof[y]==q)continue; q=segof[y]; u32 T=q->tx&1023; h=h*37+((T-gx)&1023)+(y<<10); if(T==lt)continue; lt=T;
            for(u32 cy=y>>4,ce=(y1-1)>>4;cy<=ce;cy++)for(u32 k=0,cx=T>>4;k<17;k++,cx=(cx+1)&63){ u32 g=cy<<6|cx; if(!tstamp[g]||(((g+frames)&15)==0&&tsum[g]!=textsum(g)))textconv(g); h+=tstamp[g]; tne[r]|=tkind[g]; } }
        trh[r]=h; }
    u32 tfront=ton&&pt<=pq;
    /* sprites y fondos de fichas */
    nspl=0; u32 bgon=son?s->bc&9:0;
    for(u32 r=0;r<PROWS;r++)for(u32 k=0;k<PCOLS/4;k++)((u32*)frc[r])[k]=0;
    if(son)for(s32 k=127;k>=0;k--){ u16*q=&SPR(k*8); u32 p=q[3]&3; if(!p)continue; s32 x=(q[0]&1023)-16,y=(q[1]&1023)-16; if(x<=-16||x>=256||y<=16||y>=(s32)clip)continue;
        spl[nspl].x=x;spl[nspl].y=y;spl[nspl].at=q[2];spl[nspl].pr=p; u32 c=spl[nspl].cpu=ps||(bgon&&p<3)||tr||(tfront&&ps>=pt); nspl++;
        s32 a=vx+x,b=vy+y-32; u32 v=c?2:1; u8*f=&frc[b>>4][a>>4]; f[0]|=v; if(a&15)f[1]|=v; if(b&15){ f[PCOLS]|=v; if(a&15)f[PCOLS+1]|=v; } }
    if(bgon){ for(u32 r=0;r<nr;r++)for(u32 c=0;c<nc;c++)bfr[r][c]=0;
        for(u32 l=0;l<2;l++)if(bgon>>(l*3)&1){ u32 h16=SPR(0x810)&3?4:3,bc=s->bc>>(l*3); s32 X=l?s->bx1:s->bx0,Y=(l?s->by1:s->by0)+32; u16*m=&SPR((bc>>1&3)==1?0xe000:0xc000); s32 sz=1<<h16;
            for(s32 y=-(Y&(sz-1)),ty=Y>>h16;y<224;y+=sz,ty++){ u16*t=m+(ty&63)*64; for(s32 x=-(X&(sz-1)),tx=X>>h16;x<256;x+=sz,tx++){ u32 c=t[tx&63]; u32 pt_=h16==4?c&255:(c&255)>>2; 
                static u32 bchk[256]; static u8 bne[256]; u32 cd=c&255; if(bchk[cd]!=frames+1){ bchk[cd]=frames+1; patstamp(pt_); u32*q=P32(S_PCG+0x8000+(h16==4?cd*128:cd*32)),o=0; for(u32 z=0;z<(h16==4?32:8);z++)o|=q[z]; bne[cd]=o!=0; }
                if(!bne[cd])continue; s32 a=x+fx,b=y+fy,a1=a+sz-1,b1=b+sz-1; for(s32 yy=b<0?0:b>>4;yy<=b1>>4&&yy<(s32)nr;yy++)for(s32 xx=a<0?0:a>>4;xx<=a1>>4&&xx<(s32)nc;xx++)bfr[yy][xx]=1; } } } }
    /* celdas: que hay que hacer con cada una */
    s32 gxb=n>1?s->gx[back_*4]:0,gyb=n>1?s->gx[back_*4+1]:0; u32 rel=((gxb-s->gx[front*4])&511)<<9|((gyb-s->gx[front*4+1])&511),ncpu=0;
    if(n>1){ u32 X=(gxb-fx)>>4,Y=(gyb+32-fy)>>4; for(u32 r=0;r<=nr;r++)for(u32 c=0;c<=nc;c++){ u32 g=((Y+r)&31)<<5|((X+c)&31); if(gdirty[back_<<10|g])conv(back_,g); } }
    for(u32 r=0;r<PROWS;r++)for(u32 c=0;c<PCOLS;c++)if(frc[r][c]&&(r<pr||r>=pr+nr||c<pc||c>=pc+nc))sg_[r][c]=0;
    for(u32 r=0;r<nr;r++){ u32*S=&sg_[pr+r][pc]; u8*F=&frc[pr+r][pc]; u32 by=(gyb+32+r*16-fy)&511,bx0=(gxb-fx)&511;
        for(u32 c=0;c<nc;c++){ u32 g=((oy+r)&31)<<5|((ox+c)&31),j=front<<10|g; if(gdirty[j])conv(front,g); u32 h=stamp[j],k=kind[j],a=1,bk=0;
            if(k!=2||tr){
                if(n>1){ u32 bx=bx0+c*16,q=back_<<10|(by>>4)<<5|(bx>>4&31),lo=kind[q],hi=lo; h+=stamp[q]*3+rel*0x2001;
                    #define ADD(q1) { u32 z=q1; h+=stamp[z]*5; z=kind[z]; if(z<lo)lo=z; if(z>hi)hi=z; }
                    if(bx&15)ADD(back_<<10|(by>>4)<<5|((bx>>4)+1&31)); if(by&15){ ADD(back_<<10|((by>>4)+1&31)<<5|(bx>>4&31)); if(bx&15)ADD(back_<<10|((by>>4)+1&31)<<5|((bx>>4)+1&31)); }
                    bk=lo==2?2:hi?1:0; }
                if(tr)a=4,h+=trh[r]*7; else if(bk==2)a=2; else if(ton&&!tfront&&tne[r]){ h+=trh[r]*7; a=bk?4:3; } else a=bk?2:1; }
            if(tfront&&tne[r]){ a=4; h+=trh[r]*7; }
            h|=1; u32 f=F[c]; if(bgon&&bfr[r][c])f|=2; if(f&2)a=4;
            if(f)h=0; else if(S[c]==h)a=0;
            S[c]=h; if(a==4)ncpu++; act[r][c]=a; } act[r][nc]=0; }
    /* capas de abajo */
    for(u32 r=0;r<nr;r++){ u8*A=act[r],*d=pic+(pr+r)*16*640+pc*2; s32 y=32+(s32)r*16-(s32)fy;
        for(u32 c=0;c<nc;){ u32 a=A[c]; if(a!=2&&a!=3){ c++; continue; } u32 e=c+1; while(e<nc&&A[e]==a)e++;
            u32 libre=!c||A[c-1]==1; if(!c)sg_[pr+r][pc-1]=0;
            if(a==2){ u32 X=(gxb-fx+c*16)&511,Y=(gyb+y)&511,m=e-c; u8*q=d+c*2; u32 h0=512-Y<16?512-Y:16;
                while(m){ u32 t=((511-X)>>4)+1; if(t>m)t=m; bshift(BGP,66,X,Y,q,h0,t,libre); if(h0<16)bshift(BGP,66,X,0,q+h0*640,16-h0,t,libre); m-=t; X=(X+t*16)&511; q+=t*2; libre=0; } }
            else for(s32 y0=y<32?32:y,y1=y+16>256?256:y+16;y0<y1;){ const struct seg*q=segof[y0]; s32 z=y0+1; while(z<y1&&segof[z]->tx==q->tx)z++;
                u32 X=(q->tx-fx+c*16)&1023,m=e-c,lb=libre; u8*o=d+c*2+(y0-y)*640;
                while(m){ u32 t=((1023-X)>>4)+1; if(t>m)t=m; bshift(TXP,130,X,y0,o,z-y0,t,lb); m-=t; X=(X+t*16)&1023; o+=t*2; lb=0; }
                y0=z; }
            c=e; } }
    /* frente */
    for(u32 r=0;r<nr;r++){ u8*A=act[r],*d=pic+(pr+r)*16*640+pc*2; u32 gr=((oy+r)&31);
        for(u32 c=0;c<nc;){ u32 a=A[c],gc=(ox+c)&31,k=kind[front<<10|gr<<5|gc]; if(!a||a==4||(a!=1&&!k)){ c++; continue; }
            u32 m=a!=1,e=c+1,x=gc+1; while(e<nc&&x<32&&A[e]&&A[e]!=4&&(A[e]!=1)==m&&(!m||kind[front<<10|gr<<5|x]))e++,x++;
            u32 w=e-c; const u8*q=FRP+gr*8192+gc*2;
            if(!m)bq(0x09f00000,~0u,0,0,q,d+c*2,0,0,64-2*w,80-2*w,16,w);
            else bq(0x0fca0000,~0u,d+c*2,q,q+(FMP-FRP),d+c*2,80-2*w,64-2*w,64-2*w,80-2*w,16,w);
            c=e; } }
    if(bq_wr!=bq_rd)bq_kick();
    hud(back);
    static s16 bl[128]; for(u32 k=0;k<nspl;k++)bl[k]=spl[k].cpu?-1:bobget(spl[k].at);
    if(ncpu){ while(bq_run); e1cpu+=ncpu;
        for(u32 r=0;r<nr;r++)for(u32 c=0;c<nc;c++)if(act[r][c]==4)
            cellcpu(s,(s32)c*16-(s32)fx,32+(s32)r*16-(s32)fy,(frc[pr+r][pc+c])||(bgon&&bfr[r][c]),ton&&tne[r],tr,pic+(pr+r)*16*640+(pc+c)*2); }
    for(u32 p=1;p<4;p++)for(u32 k=0;k<nspl;k++)if(spl[k].pr==p&&bl[k]>=0){ u32 x=vx+spl[k].x,y=vy+spl[k].y-32,s_=x&15,w=s_?2:1,h=16; if(spl[k].y+16>(s32)clip)h=clip-spl[k].y;
        u8*d=pic+y*640+(x>>4)*2; const u8*q=BOBP+bl[k]*512; bq(s_<<28|0x0fca0000|s_<<12,s_?0xffff0000:~0u,d,q,q+256,d,80-2*w,2-2*w,2-2*w,80-2*w,h,w); }
    segcols(); 
    while(ready>=0);
    { struct bq*q=bq_wr; q->c=back<<16; q->size=0; bq_wr=q+1; }
    e1frames++; bq_kick(); return 1; }
