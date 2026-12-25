#!/usr/bin/env python3
"""build.py [disco1.dim|zip disco2.dim|zip] [--parche]: extrae los ficheros del juego (la primera vez), compila el motor y genera build/;
con --parche rehace tambien parche/ y html/"""
import sys,os,struct,subprocess
R=os.path.dirname(os.path.abspath(__file__)); B=R+'/build'; os.makedirs(B,exist_ok=True); sys.path.insert(0,R+'/tools')
import mkprog,dim,mkbps
def sh(c):
    r=subprocess.run(c,shell=True,cwd=R,capture_output=True,text=True)
    if r.returncode: print(r.stderr[-4000:])
    if r.returncode: sys.exit(1)
    return r.stdout
SRC=['start.S','c2p.S','ganchos.S','blit.S','sys.c','video.c','opm.c','snd.S']
def engine(srcs=SRC,extra=os.environ.get('EXTRA','')):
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
KEEP=dim.LISTA[3:]
def loader():
    P='m68k-linux-gnu-'; sh(f'{P}gcc -c -Isrc src/loader.S -o build/o/loader.o && {P}ld -Ttext=0 --no-warn-rwx-segments -o build/loader.elf build/o/loader.o && {P}objcopy -O binary build/loader.elf build/loader.bin')
    c=open(B+'/loader.bin','rb').read(); c+=bytes(-len(c)%4); w=len(c)//4; open(B+'/Dracula','wb').write(struct.pack('>8I',0x3f3,0,1,0,0,w,0x3e9,w)+c+struct.pack('>I',0x3f2))
def dat(p,e,k,fl,rel,save):
    """dracula.dat: cabecera, programa, motor, KMDRV, ficheros y tabla de reubicacion"""
    r=bytearray();a=0
    for x in rel: d=x-a; assert d>0 and not d&1; a=x; r+=bytes([d>>1]) if d<512 else b'\0'+struct.pack('>I',d>>1)
    r+=bytes(5); assert len(p)<=0x408000-0x3b0000 and mkprog.M['FILES']+len(fl)<=0x5a0000 and 0x5a0000+len(r)<=mkprog.M['CAPAS']
    return b'DRA1'+struct.pack('>7I',len(p),len(e),len(k),len(fl),len(r),mkprog.M['FILES']+save,0)+bytes(p)+e+bytes(k)+fl+r
def parche(D,f,p,e,k,cab):
    """parche/ y html/: lo que se distribuye, sin material del juego"""
    src=b''; at={}
    for n in dim.LISTA: at[n]=len(src); src+=f[n]
    q=32+p+e; T=[(32,at['DRA.X']+64,p),(q,at['KMDRV.X']+64,0x1c14),(q+0x1c14,at['YUSEN_TB.DAT'],len(f['YUSEN_TB.DAT']))]; z=0x1c14+len(f['YUSEN_TB.DAT']); T.append((q+z,at['KMDRV.X']+64+z,0x58d6-z)); q+=k+cab
    for n in KEEP: T.append((q,at[n],len(f[n]))); q+=len(f[n])+3&~3
    open(R+'/parche/dracula_amiga.bps','wb').write(mkbps.crea(src,D,T)); open(R+'/parche/Dracula','wb').write(open(B+'/Dracula','rb').read())
    sh('python3 tools/icon.py parche/Dracula.info --png build/icono.png && python3 tools/mkhtml.py')
def main():
    if len(sys.argv)>2 and sys.argv[2][0]!='-':
        f=dim.ficheros(sys.argv[1:3])
        import pickle; pickle.dump(f,open(B+'/files.pkl','wb'))
    import pickle; f=pickle.load(open(B+'/files.pkl','rb'))
    hl=[tuple(int(x,16) for x in l.split()) for l in open(R+'/src/hwlist.txt')]
    e,er,sym=engine(); p,pr=mkprog.build(f['DRA.X'],hl,sym); k,kr=mkprog.kmdrv(f,sym)
    d=b'';o=(len(KEEP)+3)*24;body=b'';save=o
    for n in ['DRA.X']+KEEP:
        q=b'' if n=='DRA.X' else f[n]; d+=n.encode().ljust(16,b'\0')+struct.pack('>II',o+len(body),len(q)); body+=q+bytes(-len(q)%4)
    fl=(d+bytes(24)).ljust(o,b'\0')+body; M=mkprog.M
    assert M['FILES']+len(fl)<=M['CAPAS']; im=bytearray(M['FILES'])+fl; im[0:len(p)]=p; im[M['ENG']:M['ENG']+len(e)]=e; im[M['KMD']:M['KMD']+len(k)]=k
    rel=sorted(pr+kr+[M['ENG']+x for x in er])
    loader(); assert KEEP[0]=='SAVEDATA.DRA'; D=dat(p,e,k,fl,rel,save); open(B+'/dracula.dat','wb').write(D)
    if '--parche' in sys.argv: parche(D,f,len(p),len(e),len(k),o)
    pickle.dump(dict(im=bytes(im),rel=rel,sym=sym),open(B+'/port.pkl','wb')); print('programa %d, motor %d, ficheros %d KB, %d reubicaciones'%(len(p),len(e),len(fl)>>10,len(rel)))
if __name__=='__main__': main()
