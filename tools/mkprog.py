"""Programa del juego (DRA.X) preparado para la Amiga: hardware del X68000 -> memoria sombra, ganchos del motor."""
import struct,sys,re,os,pickle
H=os.path.dirname(os.path.abspath(__file__))
M={k:int(v,16) for k,v in re.findall(r'#define (\w+)\s+0x([0-9a-f]+)',open(H+'/../src/mem.h').read())}
def hu(d):
    assert d[:2]==b'HU'
    base,entry,text,data,bss,rel=struct.unpack('>6I',d[4:28]); img=bytearray(d[64:64+text+data]); r=d[64+text+data:64+text+data+rel]; o=[];p=a=0
    while p<len(r):
        v=struct.unpack_from('>H',r,p)[0];p+=2
        if v==1: v=struct.unpack_from('>I',r,p)[0];p+=4
        a+=v;o.append(a)
    return img,o,text,data,bss
def hw(v):
    if 0xbf0000<=v<0xe00000: return M['S_GV']+v-0xc00000
    if v<0xe80000: return M['S_TV']+v-0xe00000
    if v<0xe80800: return M['S_CRTC']+v-0xe80000
    if 0xe82000<=v<0xe83000: return M['S_PAL']+v-0xe82000
    if 0xe88000<=v<0xe88800: return M['S_MFP']+v-0xe88000
    if 0xe8a000<=v<0xe8a020: return M['S_RTC']+v-0xe8a000
    if 0xeb0000<=v<0xec0000: return M['S_PCG']+v-0xeb0000
    return M['S_VEC']+0x800
def build(drax,hwlist,sym,hooks=True):
    img,rel,text,data,bss=hu(drax); rel=set(rel)
    P=lambda a:struct.unpack_from('>I',img,a)[0]
    def L(a,v): struct.pack_into('>I',img,a,v); rel.add(a)
    for a,v in hwlist:
        assert P(a)==v and a not in rel,(hex(a),hex(v),hex(P(a))); L(a,M['S_TV']+0x80000 if v==0xe80000 and a==0x23b86 else hw(v))   # ahi es el final de la VRAM de texto
    # tabla IOCS y vectores
    n=0
    for a in range(0,text-6,2):
        w=struct.unpack_from('>H',img,a)[0]
        if w==0x2079 and 0x400<=P(a+2)<0x800 and P(a+2)%4==0: L(a+2,M['S_IOCS']+P(a+2)-0x400); n+=1
    for a in(0x1966,0x1a8e,0x1b66,0x1ea6): assert P(a+6)==0x13c; L(a+6,M['S_VEC']+0x13c)
    def W(a,*w):
        struct.pack_into('>%dH'%len(w),img,a,*w)
        for k in range(a-2,a+2*len(w),2): rel.discard(k)
    def J(a,s,op=0x4eb9): W(a,op,0,0); L(a+2,sym[s])
    # esperas de sincronismo
    for a in range(0,text-10,2):
        if P(a)==0x08390004 and P(a+4)==hw(0xe88001) and a+4 in rel: rel.discard(a+4); J(a,'h_vwait'); struct.pack_into('>H',img,a+6,0x4e71)
        elif P(a)==0x08390007 and P(a+4)==hw(0xe88001) and a+4 in rel: assert img[a+8] in(0x66,0x67); struct.pack_into('>H',img,a+8,0x4e71)
        elif struct.unpack_from('>H',img,a)[0]==0x4a39 and P(a+2)==hw(0xe88001) and a+2 in rel: assert img[a+6] in(0x6a,0x6b),hex(a); struct.pack_into('>H',img,a+6,0x4e71)
    for a in(0x17a8,0x17d6,0x182c,0x1f78c,0x1f798): W(a,0x4e71,0x4e71)       # el tic del juego corre entero al nivel 1
    assert P(0x128)==0x30390004; J(0x128,'h_idle')
    for a,s in((0x43694,'h_txt0'),(0x436d8,'h_txt4'),(0x20c7a,'h_txtscr')): J(a,s,0x4ef9)
    assert P(0x42b40)==0x4a390004; J(0x42b40,'h_flash'); assert img[0x42b46:0x42b48]==b'\x66\xf8'     # destello: la logica espera a que el borrado vertical lo termine
    # escrituras en la VRAM grafica: apuntan las celdas cambiadas
    for a,s,w in((0x2860e,'g_cell',0x3200),(0x28af4,'g_cell8',0x0280),(0x1800e,'g_clr',0x7000),(0x3e86e,'g_rot',0x2800),(0x3ec88,'g_rot64',0x2800),(0x3eb88,'g_rotc',0x3805),(0x1a3a8,'g_col',0xec80),
        (0x38d2,'g_38d2',0x22c0),(0x4376a,'g_all0',0x41f9),(0x43788,'g_all0',0x41f9),(0x437a6,'g_all1',0x41f9),(0x60a0,'g_snow0',0x08b6),(0x60c0,'g_snow1',0x08f6)):
        assert struct.unpack_from('>H',img,a)[0]==w,(hex(a),hex(struct.unpack_from('>H',img,a)[0])); J(a,s)
    # lista de cargas: un codigo en el byte alto y 24 bits de direccion. La direccion queda relativa y el gancho suma la base (que puede pasar de 16 MB)
    q=[a for a in rel if P(a)>>24]; assert len(q)==20 and min(q)==0x37a8 and max(q)==0x3848; rel.difference_update(q)
    assert P(0x3100)==0x028100ff and P(0x3104)==0xffff2241; J(0x3100,'h_ptr24'); struct.pack_into('>H',img,0x3106,0x4e71)
    assert img[0x43e7e:0x43e80]==b'\x66\xf4'; img[0x43e7f]=0xf6        # fallo del original: si el bucle principal va retrasado sale por un 'move (a7)+' de mas y se estrella
    W(0x18112,0x4e45,0x4e71); W(0x1a8fe,0x4e46)
    for a in range(0x1a92e,0x1a96c,20): assert struct.unpack_from('>H',img,a)[0]==0x34b2; W(a,0x4e47,0x4e71)
    return img,sorted(rel)
def kmdrv(f,sym):
    """KMDRV.X: mismo codigo; las escrituras al YM2151 van al sintetizador y el resto del hardware a memoria sombra"""
    img,rel,text,data,bss=hu(f['KMDRV.X']); b=img[:0x58d6]+bytes(10); K=M['KMD']; S=M['S_SND']; o={}
    y=f['YUSEN_TB.DAT']; b[0x1c14:0x1c14+len(y)]=y
    P=lambda a:struct.unpack_from('>I',b,a)[0]
    for a in rel:
        if a+4<=0x58d6: o[a]=P(a)+K
    for a in range(0x1950,0x5702,2):
        v=P(a)
        if a in o: continue
        if v>>16 in(0xe8,0xe9,0xea,0xe0) and v>>8 in(0xe840,0xe920,0xe9a0,0xe880,0xe0ff,0xeafa,0xe900): o[a]=S+{0xe840:0,0xe920:1,0xe9a0:2,0xe880:3,0xe0ff:4,0xeafa:5,0xe900:6}[v>>8]*256+(v&255)
        elif struct.unpack_from('>H',b,a-2)[0]==0x4a39 and v==0xcbc: o[a]=K+0x58d8        # tipo de CPU que guarda el IOCS: 0
        elif v in(0xc32,0x9da): o[a]=S+0x700+(v&15)
    def W(a,*w):
        struct.pack_into('>%dH'%len(w),b,a,*w)
        for k in range(a-2,a+2*len(w),2): o.pop(k,None)
    def J(a,s): W(a,0x4ef9,0,0); o[a+2]=sym[s]
    for a in(0x5354,0x5376,0x53e0): assert P(a)>>16==0x4a14; J(a,'h_fm')
    for a in(0x539a,0x53bc): assert P(a)>>16==0x4a14; J(a,'h_fm2')
    W(0x2d46,0x4e75); W(0x240a,0x6000,0x25ec-0x240c); W(0x22d8,0x6000,0x22e2-0x22da)   # sin esperas, sin DMA de ADPCM (la muestra pedida queda en 1764), sin IOCS
    W(0x290c,0x23c9,0,0); o[0x290e]=K+0x1764; W(0x2912,0x13fc,1,0,0); o[0x2916]=K+0x16f6; W(0x291a,0x6000,0x29f8-0x291c)
    b[0x16f8]=1; b[0x16f9]=b[0x16fa]=0
    for a,v in o.items(): struct.pack_into('>I',b,a,v)
    return b,[K+a for a in o]
def lista():
    """genera src/hwlist.txt: posiciones de DRA.X con direcciones de hardware (solo para desarrollo; usa el analisis del port de Mega Drive)"""
    sys.path.insert(0,os.environ['DRA_ROOT']+'/tools'); import cand,dradis as D
    X=re.compile(r'\$(473f[48]\.l|47f96\.l|8\(a0\)|4\(a0\))$'); o=[]
    for i,v,ok,t in cand.cands():
        tab=(0xb60e<=i<0xb6a0 and 0xe38000<=v<0xe39800) or (0xb6c0<=i<0xb950 and 0xc00000<=v<0xc40000 and v&0x3f==1) or (0x4432a<=i<0x444b4 and (i-0x4432a)%12 in(0,4))
        if not tab:
            if not ok or t.startswith('??') and 'ori.' in t or i in(0xdec4,0xdf94,0x32eca,0x34434,0x696a): continue
            if '#$%x'%v in t and X.search(t): continue
        o.append((i,v))
    o.append((0x43dbc,0xe822b4))
    for i in(0x322,0x38c,0x17df6): v=struct.unpack_from('>I',D.img,i)[0]; assert v>>16==0xbf; o.append((i,v))
    o.sort(); open(H+'/../src/hwlist.txt','w').write('\n'.join('%x %x'%q for q in o)+'\n'); print(len(o),'posiciones')
if __name__=='__main__' and sys.argv[1:]==['lista']: lista()
