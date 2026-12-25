# titulo.py sonido|demo|partida: pantallas a las que se llega desde el titulo; build/t_X.png
from veloc import *
q=sys.argv[1];a=Amiga(**C_);a.boot();G=lambda o:a.w(GVAR(o));sh=[];a.l.retro_set_controller_port_device(0,1)
def foto(n=1,d=90):
    for i in range(n):a.want=False;a.step(d);a.want=True;a.run();sh.append(a.frame.copy());print(G(0xca4),G(0xca6),end=' ',flush=True)
def pul(k,d=30):a.keys={k};a.step(8);a.keys=set();a.step(d)
while G(0xca4)<1:a.step(10)
if q=='demo':
    while G(0xca4)<2:pul(0)
    for i in range(24):foto(1,200)
else:
    while G(0xca4)<2:pul(0)
    while G(0xca4)==2 and G(0xca6)<2:pul(0)
    a.step(60);foto()
    if q=='sonido':
        pul(5);foto();pul(0);foto(3)
        for k in(0,7,0,7,7,0):pul(k);foto()
    else:
        for i in range(40):
            if G(0xca4)==9:break
            pul(0,60)
        a.step(300);foto();a.ww(GVAR(0xd06),3);a.ww(GVAR(0xca6),0);a.ww(GVAR(0xca4),12);foto(3);pul(5);foto();pul(0);foto(4)
        u=a.rd(0x1e8000,56);print('\nchip',u.hex(' ',4))
print(a.crash() or 'bien')
while len(sh)%5:sh.append(sh[0]*0)
h,w=sh[0].shape[:2];sh=[s[:h,:w] for s in sh];m=np.vstack([np.hstack(sh[i:i+5]) for i in range(0,len(sh),5)]);Image.fromarray(m).resize((m.shape[1]*3//5,m.shape[0]*3//5)).save(B+'/t_%s.png'%q)
