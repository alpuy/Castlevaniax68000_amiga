# verif.py fase [comprobaciones] [semilla]: juego al azar; compara la imagen del motor nativo con la del general en el mismo estado
from veloc import *
sec=int(sys.argv[1]);n=int(sys.argv[2]) if len(sys.argv)>2 else 25;rnd=np.random.RandomState(int(sys.argv[3]) if len(sys.argv)>3 else 1)
a=Amiga(**FASTCPU);a.boot();a.wr(a.A('joyf'),b'\1\xff');a.wr(a.A('nowait'),b'\1');G=lambda o:a.w(GVAR(o))
while G(0xcaa)<8:a.step(5)
for o,v in((0xd06,sec),(0xca6,0),(0xca4,6)):a.ww(GVAR(o),v)
for i in range(1500):
    if G(0xca4)==9:break
    a.step(2)
def foto():
    a.want=True;a.run();return a.frame[OY:OY+256,52:308].copy().astype(int)
# estado que se dibuja (paleta y sprites): si cambia entre las dos fotos la diferencia es del momento, no del motor
def estado():return a.rd(BASE+0x92000,1024)
def espera(k):
    s=a.l_('shownn')
    for i in range(60):
        a.want=False;a.run()
        if a.l_('shownn')>=s+k:return
    return 1
r=[];nat=mv=0;dr=8;peor=None;esp=[];j=0xff;zona=set()
for k in range(n):
    for t in range(rnd.randint(10,30)):
        if rnd.rand()<.06:dr=8 if rnd.rand()<.75 else 4
        j=dr
        if rnd.rand()<.3:j|=0x20
        if rnd.rand()<.25:j|=0x40
        if rnd.rand()<.2:j|=1+rnd.randint(2)
        a.wr(a.A('joyf'),bytes([1,0xff&~j]));a.ww(GVAR(0xcf8),0);a.step(3)
        if a.crash():print('fase',sec,a.crash());sys.exit()
    a.ww('lock',-1);espera(0);a.step(60)
    if G(0xca4)!=9:a.ww('lock',0);continue
    a.wr(a.A('force'),b'\0\0\0\1');espera(3);a.wr(a.A('force'),bytes(4));a.step(12)      # el juego pudo escribir algo tras empezar la ultima imagen
    e=a.l_('e1frames');u=foto();q0=estado();zona.add(G(0xaa4)>>8)
    c=a.l_('e1ok');a.wr(a.A('e1on'),bytes(4));a.wr(a.A('force'),b'\0\0\0\1');p=espera(2);v=foto();q1=estado()
    a.wr(a.A('force'),bytes(4));a.step(12);a.wr(a.A('e1on'),b'\0\0\0\1');a.ww('lock',0)
    if p:esp.append(hex(a.reg(16)-BASE));continue
    d=np.abs(u-v).max(2)>14;m=int(d.sum());mv+=m>0 and q0!=q1;r.append(m if q0==q1 else 0);m=r[-1];nat+=c
    if peor is None or m>peor[0]:peor=(m,u,v,d,k,G(0xaa4),G(0xaa8))
if not r:print('fase',sec,'nada comprobado',esp,'estado',G(0xca4));sys.exit()
print('fase',sec,'comprobadas',len(r),'nativas',nat,'con diferencias',sum(x>0 for x in r),'(paleta en marcha: %d)'%mv,'peores',sorted(r)[::-1][:6],'camara',sorted(zona),'peor en',peor[4:],'en esperas',len(esp),'estado',G(0xca4),G(0xd06),'tics',a.l_('frames'),'plumas',a.l_('npen'),'vaciados',a.l_('e1fl'),'cpu',a.l_('e1cpu')//max(1,a.l_('e1frames')))
Image.fromarray(np.hstack([peor[1],peor[2],np.repeat(peor[3][:,:,None]*255,3,2)]).astype(np.uint8)).save(B+'/w%02d.png'%sec)
