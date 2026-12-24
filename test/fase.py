# fase.py fase tics [guion]: arranca la fase en los dos emuladores a la vez y compara la imagen cada 4 tics
from lock import *
sec=int(sys.argv[1]);n=int(sys.argv[2])
def df(u,v):return int((np.abs(u.astype(int)-v.astype(int)).max(2)>14)[32:].sum())
p=Par();a=p.a;x=p.x;a.wr(a.A('joyf'),b'\1\xff')
G=lambda o:a.w(GVAR(o))
def pa(o,v):a.ww(GVAR(o),v)
while G(0xcaa)<20:a.step(5)
x.run(560)
for w in(pa,x.pw):w(0xd06,sec);w(0xca6,0);w(0xca4,6)
for i in range(400):
    if G(0xca4)==9:break
    a.step(4)
for i in range(600):
    if x.w(0xca4)==9:break
    x.run(1)
# las dos en juego: el contador de cuadros se iguala con esperas
print('estado',G(0xca4),x.w(0xca4),'sub',G(0xca6),x.w(0xca6),a.crash() or '')
a.ww('lock',-1);a.run();a.run()
pa(0xcaa,0);x.pw(0xcaa,0);
for w in(pa,x.pw):w(0xcf8,0)
S=1234
R=p.go(n,joy=0xff,every=4)
S=[]
for i in range(1,len(R)-1):
    S.append(min((df(R[i][1],R[j][2]),j-i) for j in range(max(0,i-6),min(len(R),i+7))))
print('fase',sec,'iguales',sum(q[0]<50 for q in S),'de',len(S),'peores',sorted(S,reverse=True)[:5],'plumas',a.l_('npen'),a.crash() or '','cam',G(0xaa4),x.w(0xaa4))
w=[np.hstack([R[i][1],R[i][2]]) for i in range(0,len(R),max(1,len(R)//6))][:6]
Image.fromarray(np.vstack([np.hstack(w[i:i+3]) for i in(0,3)])).save(B+'/f%02d.png'%sec)
