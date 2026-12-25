# censo.py fase...: capas que usa cada fase y por que rehace celdas la CPU (motor compilado con EXTRA=-DCENSO)
from veloc import *;import tramos
for sec in map(int,sys.argv[1:]):
    a=arranca(sec,C_ if 'CPU' in os.environ else dict(puae_cpu_model=b'68030',puae_cpu_multiplier=b'16'));a.wr(a.A('joyf'),b'\1\xf7');L=lambda:struct.unpack('>8I',a.rd(a.A('censo'),32))
    a.step(30);u=L();e=a.l_('e1frames');t0=a.l_('e1tiles');t=[]
    for i in range(80):a.ww(GVAR(0xcf8),0);a.step(1);i%40 or t.extend(tramos.tramos(a)[-1:])
    v=L();f=max(1,a.l_('e1frames')-e);d=[(y-x)//f for x,y in zip(u,v)]
    t=t[-1];print('fase %2d r1 %04x r2 %04x bc %03x n %d bg %x tr %x huecos %x texto %04x bgvis %x | img %d celdas cpu %d: mezcla %d texto %d sprite %d fichas %d; conv %d'%(sec,t[2],t[3],t[14],v[5]&15,v[5]>>4&15,v[5]>>8&15,v[5]>>12,v[6],v[7],f,*d[:5],(a.l_('e1tiles')-t0)//f),flush=True)
