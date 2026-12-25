"""Imagenes de disquete del X68000 (.DIM, 1232 KB, o el .zip que las contiene): lee sus ficheros"""
import struct,zipfile,io
# lo que hace falta del juego, en el orden en que el parche lo espera
LISTA=['DRA.X','KMDRV.X','YUSEN_TB.DAT','SAVEDATA.DRA','CI_0.FON','MAP.DAT','ENDING.DAT','TITLE_S.DAT','TITLE_V.DAT']+['BLK%d_%s.DAT'%(i,c) for i in range(9) for c in 'SV']
LISTA+=['SOUND_BG.DAT','SOUND_SE.DAT','TABLE_BG.DAT','VOICE_SE.DAT','VOICE_BG.DAT']+['ADPCM_%s.DAT'%x for x in('BG','SE','01','04','05','06','08')]
def imagenes(b):
    if b[:2]!=b'PK': return [b]
    z=zipfile.ZipFile(io.BytesIO(b)); return [z.read(i) for i in z.infolist() if 1<<20<i.file_size<2<<20]
def dim(d):
    o={};S=1024
    if len(d)%S==256: d=d[256:]
    fat=d[S:3*S]
    def nxt(c): v=fat[c*3//2]|fat[c*3//2+1]<<8; return v>>4 if c&1 else v&0xfff
    for i in range(5*S,11*S,32):
        e=d[i:i+32]
        if len(e)<32 or e[0]==0: break
        if e[0]==0xe5 or e[11]&0x18: continue
        n=(e[:8].rstrip()+b'.'+e[8:11].rstrip()).decode('latin1').upper(); c,s=struct.unpack('<HI',e[26:32]); q=bytearray()
        while 2<=c<0xff0 and len(q)<s: a=(11+c-2)*S;q+=d[a:a+S];c=nxt(c)
        o[n]=bytes(q[:s])
    return o
def ficheros(rutas):
    f={}
    for r in rutas:
        for d in imagenes(open(r,'rb').read()): f.update(dim(d))
    return f
