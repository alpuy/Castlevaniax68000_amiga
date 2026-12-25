import sys;sys.path.insert(0,'/home/user/castlevaniax68000_amiga/test')
from veloc import *
st=int(sys.argv[1]);sec=int(sys.argv[2]);sub=int(sys.argv[3]) if len(sys.argv)>3 else 0
a=arranca(sec);a.wr(a.A('nowait'),b'\0');G=lambda o:a.w(GVAR(o));sh=[]
a.ww(GVAR(0xca6),sub);a.ww(GVAR(0xca4),st);L=[];u=-1;q=0
for i in range(int(sys.argv[4]) if len(sys.argv)>4 else 20):
    a.want=False;a.step(90);a.step(5);a.want=True;a.run()
    a.wr(a.A('joyf'),b'\1\xff')
    if a.frame is not None:sh.append(np.array(a.frame))
    L.append((G(0xca4),G(0xca6)));c=G(0xcaa);q=q+1 if c==u else 0;u=c
    if a.crash() or q>4:break
print(st,sec,'choque' if a.crash() else 'parado' if q>4 else 'bien',a.crash() or '',L,hex(a.reg(16)-BASE))
if sh:
    h=min(s.shape[0] for s in sh);w=min(s.shape[1] for s in sh);sh=[s[:h,:w] for s in sh]
    while len(sh)%7:sh.append(sh[0]*0)
    m=np.vstack([np.hstack(sh[i:i+7]) for i in range(0,len(sh),7)]);Image.fromarray(m).resize((m.shape[1]*3//5,m.shape[0]*3//5)).save(B+'/e%02d_%d.png'%(st,sec))
