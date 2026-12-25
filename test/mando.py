# mando.py [cd32]: juega desde el arranque solo con los mandos de verdad; una captura por paso en build/man.png
from veloc import *
UP,DN,LF,RT,B1,B2,ST=4,5,6,7,0,8,3
cd=len(sys.argv)>1
a=Amiga(**C_);a.boot()
a.l.retro_set_controller_port_device(0,517 if cd else 1)
G=lambda o:a.w(GVAR(o)); sh=[]
def foto(t):
    a.want=True;a.run();sh.append(a.frame.copy());print(t,'estado',G(0xca4),G(0xca6),'fase',G(0xd06),'contador',G(0xcaa),'mando %02x'%a.rd(BASE+0x481e2,1)[0],a.crash() or '')
def pul(k,n=8,d=20):a.keys|={k};a.step(n);a.keys-={k};a.step(d)
def tec(k,n=8,d=20):a.kb|={k};a.step(n);a.kb-={k};a.step(d)
for i in range(4):a.step(250);foto('espera')
for i in range(20):
    pul(B1);a.step(60)
    if i%3==0:foto('b1')
    if G(0xca4)==9:break
for i in range(12):
    if G(0xca4)==9 and G(0xca6)>0:break
    a.step(50)
a.step(300);foto('juego')
a.keys|={RT};a.step(60);foto('derecha');a.keys-={RT};a.step(30)
a.keys|={B1};a.step(10);foto('boton 1');a.keys-={B1};a.step(40)
a.keys|={B2};a.step(12);foto('boton 2');a.keys-={B2};a.step(50)
if cd:pul(ST)
else:a.wr(a.A('pausa'),b'\1');a.step(8);a.wr(a.A('pausa'),b'\0');a.step(20)
c=G(0xcaa);foto('pausa');a.step(60);foto('sigue en pausa');
if cd:pul(ST)
else:a.wr(a.A('pausa'),b'\1');a.step(8);a.wr(a.A('pausa'),b'\0');a.step(20)
a.step(60);foto('sin pausa')
h,w=sh[0].shape[:2];sh=[s[:h,:w] for s in sh]
while len(sh)%5:sh.append(sh[0]*0)
Image.fromarray(np.vstack([np.hstack(sh[i:i+5]) for i in range(0,len(sh),5)])).resize((w*5*2//3,h*len(sh)//5*2//3)).save(B+'/man.png')
