# marcha acompasada: el emulador del X68000 (referencia) y el port, tic a tic, comparando imagen y memorias
import os,sys;R=os.environ.setdefault('DRA_ROOT','/home/user/work/md');sys.path.append(R+'/tools')
import numpy as np;from am import *;import x68;from PIL import Image
FASTCPU=dict(puae_cpu_model=b'68030',puae_cpu_compatibility=b'normal',puae_cpu_throttle=b'10000.0')
GVAR=lambda a:BASE+0x4664a+a
class Par:
    def __init__(s,cpu=FASTCPU): s.a=Amiga(**cpu);s.a.boot();s.x=x68.X(0);s.x.l.x68_frame
    def lockon(s): s.a.ww('lock',-1)
    def tick(s,joy=0xff,pic=False,mx=60):
        """un tic en los dos; el port, hasta que muestre su imagen"""
        a=s.a;f=a.l_('frames');sh=a.l_('shownn');s.x.run(1,joy);a.wr(a.A('joyf'),struct.pack('>H',0x100|joy));a.ww('lock',1)
        for i in range(mx):
            a.want=False;a.run()
            if a.l_('frames')>f and a.l_('shownn')>sh:break
        else: raise SystemExit('el port no avanza: pc %x %s'%(a.reg(16),a.crash()))
        if pic: a.want=True;a.run()
    def img(s): return s.a.frame[13+4:13+4+256,84+0:84+256]
    def join(s):
        """arranca los dos y los deja en el mismo tic"""
        a,x=s.a,s.x;a.wr(a.A('joyf'),b'\1\xff')
        while a.l_('frames')<1:a.want=False;a.run()
        a.ww('lock',-1);a.run();a.run()
        x.run(300)
        while x.w(0xcaa)==0:x.run(1)
        while x.w(0xcaa)<a.w(GVAR(0xcaa)):x.run(1)
        print('unidos: port',a.w(GVAR(0xcaa)),'x68',x.w(0xcaa))
    def cmpimg(s):
        """imagen del port (ya mostrada) contra la del X68000, que hay que pedir tras el run() siguiente"""
        d=np.abs(s.pi.astype(int)-s.x.img().astype(int)).max(2)>12;return int(d.sum()),d
    def go(s,n,joy=0xff,every=1,tag=None):
        """n tics; devuelve lista (tic, puntos distintos)"""
        r=[]
        for i in range(n):
            pic=(i%every)==every-1
            a=s.a;f=a.l_('frames');sh=a.l_('shownn');a.wr(a.A('joyf'),struct.pack('>H',0x100|joy));a.ww('lock',1)
            for k in range(10):
                a.want=False;a.run()
                if a.w('lock')==0xffff and a.l_('shownn')>sh:break
            if a.crash(): raise SystemExit(a.crash())
            if pic:
                a.want=True;a.run();s.pi=a.frame[OY:OY+256,52:308].copy()
            s.x.run(1,joy)
            if pic:
                # la del X68000 sale en el cuadro siguiente: se guarda el estado del port y se compara luego
                n_,d=0,None
                sv=s.x.img(); s.prev=sv
                r.append((s.x.n,s.pi,sv))
        return r
OY=18
