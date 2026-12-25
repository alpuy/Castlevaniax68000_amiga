# azar.py segundos fase...: mandos al azar; avisa de choques y de paradas. INV=1: invulnerable
from veloc import *
import random
n=int(sys.argv[1])
for sec in map(int,sys.argv[2:]):
    a=arranca(sec);a.wr(a.A('nowait'),b'\0');a.want=False;R=random.Random(sec);G=lambda o:a.w(GVAR(o));q=0;u=-1;ok='bien';est=set();j=0xff
    for t in range(n*50//5):
        if R.random()<.3 or not t:
            j=0xff;d=R.random()
            j&=~(8 if d<.6 else 4 if d<.8 else 0);j&=~R.choice([0,0,0,1,2]);j&=~R.choice([0,0x20,0x40,0x40,0x60])
        elif R.random()<.4:j|=0x60
        a.wr(a.A('joyf'),bytes([1,j]))
        if os.environ.get('INV'):a.ww(GVAR(0xcf8),0x40)
        a.step(5);c=G(0xcaa);est.add((G(0xca4),G(0xd06)));q=q+1 if c==u else 0;u=c
        if a.crash():ok='CHOQUE '+a.crash();break
        if q>60:ok='PARADO pc %x sr %x'%(a.reg(16)-BASE,a.reg(17));break
    if os.environ.get('VER') and ok=='bien':      # al final, la misma imagen con el motor general
        def espera(k):
            z=a.l_('shownn')
            for i in range(400):
                a.want=False;a.run()
                if a.l_('shownn')>=z+k:return
        def foto():a.want=True;a.run();return a.frame.copy()
        a.ww('lock',-1);a.step(60);a.wr(a.A('force'),b'\0\0\0\1');espera(3);u=foto();a.wr(a.A('e1on'),bytes(4));espera(3);v=foto();a.wr(a.A('e1on'),b'\0\0\0\1')
        d=np.abs(u[OY:OY+255,52:308].astype(int)-v[OY:OY+255,52:308]).max(2)>14;ok+=' distintos %d'%d.sum();Image.fromarray(np.vstack([u,v])).save(B+'/c%02d.png'%sec)
    a.want=True;a.run()
    if a.frame is not None:Image.fromarray(a.frame).save(B+'/a%02d.png'%sec)
    print('fase',sec,ok,'t',t*5//50,'estados',sorted(est),'cam',G(0xaa4),G(0xaa8),'perdidos',a.l_('behind'),flush=True)
    a.l.retro_unload_game() if 0 else None
    break
