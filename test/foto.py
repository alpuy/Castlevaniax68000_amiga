# foto.py fase e1on cuadros: una captura del port en la fase (depuracion)
from veloc import *
sec,on,n=map(int,sys.argv[1:4]);a=Amiga(**FASTCPU);a.boot();a.wr(a.A('joyf'),b'\1\xff');a.wr(a.A('nowait'),b'\1');a.wr(a.A('e1on'),struct.pack('>I',on))
while a.w(GVAR(0xcaa))<8:a.step(5)
a.step(100,B+'/foto_i%d.png'%on)
for o,v in((0xd06,sec),(0xca6,0),(0xca4,6)):a.ww(GVAR(o),v)
for i in range(1500):
    if a.w(GVAR(0xca4))==9:break
    a.step(2)
a.step(n,B+'/foto%d.png'%on)
print(on,'e1frames',a.l_('e1frames'),'shown',a.l_('shownn'),'blits',a.l_('e1blits'),'cpu',a.l_('e1cpu'),'front',a.l_('front'),'v',a.l_('vx'),a.l_('vy'),a.crash())
c=0x20000+0xa5000+a.l_('front')*0x1000;print(a.rd(c,260).hex(' ',4))
