#!/usr/bin/env python3
"""build.py <disco1.dim|zip> <disco2.dim|zip>: extrae los ficheros del juego, compila el motor y genera build/"""
import sys,os,struct,subprocess,zipfile,io
R=os.path.dirname(os.path.abspath(__file__)); B=R+'/build'; os.makedirs(B,exist_ok=True); sys.path.insert(0,R+'/tools')
import mkprog
def dim(b):
    if b[:2]==b'PK': z=zipfile.ZipFile(io.BytesIO(b)); b=z.read(z.namelist()[0])
    d=b[256:];S=1024;fat=d[S:3*S];o={}
    def nxt(c): v=fat[c*3//2]|fat[c*3//2+1]<<8; return v>>4 if c&1 else v&0xfff
    for i in range(5*S,11*S,32):
        e=d[i:i+32]
        if e[0]==0: break
        if e[0]==0xe5 or e[11]&0x18: continue
        n=(e[:8].rstrip()+b'.'+e[8:11].rstrip()).decode('latin1').upper(); c,s=struct.unpack('<HI',e[26:32]); q=b''
        while 2<=c<0xff0: a=(11+c-2)*S;q+=d[a:a+S];c=nxt(c)
        o[n]=q[:s]
    return o
def sh(c):
    r=subprocess.run(c,shell=True,cwd=R,capture_output=True,text=True)
    if r.returncode: print(r.stderr[-4000:])
    if r.returncode: sys.exit(1)
    return r.stdout
SRC=['start.S','c2p.S','ganchos.S','blit.S','sys.c','video.c','opm.c','snd.S']
def engine(srcs=SRC,extra=''):
    import mksint; mksint.gen(B+'/sinttab.h')
    P='m68k-linux-gnu-'; os.makedirs(B+'/o',exist_ok=True); ps=[]
    for s in srcs:
        ps.append(subprocess.Popen(f'{P}gcc -g -m68030 -mtune=68030 -O2 -ffreestanding -fno-pic -fno-builtin -fomit-frame-pointer -fno-tree-loop-distribute-patterns -Wall -Wno-parentheses -Wno-array-bounds -Wno-unused-function -Wno-misleading-indentation -DFB=FBASE {extra} -Isrc -Ibuild -c src/{s} -o build/o/{s}.o',shell=True,cwd=R))
    if any([p.wait() for p in ps]): sys.exit(1)
    out=[]
    for k,b in ((0,0x10000000),(1,0x20000000)):
        sh(f'{P}ld --no-warn-rwx-segments -z noexecstack --defsym=FBASE={b} -T src/port.ld -o build/eng{k}.elf '+' '.join(f'build/o/{s}.o' for s in srcs)+f' `{P}gcc -m68020 -print-libgcc-file-name`'); sh(f'{P}objcopy -O binary build/eng{k}.elf build/eng{k}.bin'); out.append(open(f'{B}/eng{k}.bin','rb').read())
    a,b=out; assert len(a)==len(b); rel=[]; a=bytearray(a); i=0
    while i<len(a)-3:
        if a[i]!=b[i]:
            assert b[i]-a[i]==0x10 and not i&1,hex(i); v=struct.unpack_from('>I',a,i)[0]-0x10000000; struct.pack_into('>I',a,i,v&0xffffffff); rel.append(i); i+=4
        else: i+=1
    sym={}
    for l in sh(f'{P}nm build/eng0.elf').splitlines():
        p=l.split()
        if len(p)==3: v=int(p[0],16); sym[p[2]]=v-0x10000000 if v>=0x10000000-0x100 else v
    return bytes(a),rel,sym
KEEP=['SAVEDATA.DRA','CI_0.FON','MAP.DAT','ENDING.DAT','TITLE_S.DAT','TITLE_V.DAT']+['BLK%d_%s.DAT'%(i,c) for i in range(9) for c in 'SV']
KEEP+=['SOUND_BG.DAT','SOUND_SE.DAT','TABLE_BG.DAT','VOICE_SE.DAT','VOICE_BG.DAT']+['ADPCM_%s.DAT'%x for x in('BG','SE','01','04','05','06','08')]
def main():
    if len(sys.argv)>2:
        f={}
        for a in sys.argv[1:3]: f.update(dim(open(a,'rb').read()))
        import pickle; pickle.dump(f,open(B+'/files.pkl','wb'))
    import pickle; f=pickle.load(open(B+'/files.pkl','rb'))
    hl=[tuple(int(x,16) for x in l.split()) for l in open(R+'/src/hwlist.txt')]
    e,er,sym=engine(); p,pr=mkprog.build(f['DRA.X'],hl,sym); k,kr=mkprog.kmdrv(f,sym)
    d=b'';o=(len(KEEP)+3)*24;body=b''
    for n in ['DRA.X']+KEEP:
        q=b'' if n=='DRA.X' else f[n]; d+=n.encode().ljust(16,b'\0')+struct.pack('>II',o+len(body),len(q)); body+=q+bytes(-len(q)%4)
    fl=(d+bytes(24)).ljust(o,b'\0')+body; M=mkprog.M
    assert M['FILES']+len(fl)<=M['CAPAS']; im=bytearray(M['FILES'])+fl; im[0:len(p)]=p; im[M['ENG']:M['ENG']+len(e)]=e; im[M['KMD']:M['KMD']+len(k)]=k
    rel=sorted(pr+kr+[M['ENG']+x for x in er])
    pickle.dump(dict(im=bytes(im),rel=rel,sym=sym),open(B+'/port.pkl','wb')); print('programa %d, motor %d, ficheros %d KB, %d reubicaciones'%(len(p),len(e),len(fl)>>10,len(rel)))
if __name__=='__main__': main()
