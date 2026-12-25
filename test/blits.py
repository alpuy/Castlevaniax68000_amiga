# blits.py fase [veces]: que hace el blitter en cada imagen, en ms (a 7,09 MHz, sin contar la espera por el DMA de video)
from veloc import *;import collections
sec=int(sys.argv[1]);n=int(sys.argv[2]) if len(sys.argv)>2 else 100
a=arranca(sec);a.wr(a.A('joyf'),b'\1\xf7');a.step(100);e=a.l_('e1frames');CH=a.l_('chipbase');Z=a.A('bqbuf')
for i in range(n):
    a.ww(GVAR(0xcf8),0);a.step(1);v=a.l_('e1frames')
    if v==e:continue
    e=v;C=collections.Counter();N=collections.Counter()
    for h in(0,1):
        b=a.rd(Z+h*1500*36,1500*36);R=[]
        for k in range(1500):
            q=struct.unpack_from('>6I6H',b,k*36);con=q[0]>>16
            if q[10]==0:
                if q[2]>>16==a.l_('ultima'):break
                R=None;break
            R.append(q)
        else:R=None
        if R is None:continue
        for q in R:
            con=q[0]>>16;ch=con>>8&15;c={9:4,7:8,13:8,15:8,5:4}.get(ch,8);w=(q[10]&63 or 64)*(q[10]>>6 or 1024);d=q[5]-CH;s=(q[3] if ch&4 else q[4])-CH
            t=('hud' if 0x96000<=d<0xa5000 else 'bob' if s>=0x1b3000 else 'funde' if d>=0xe8000 else 'frente' if 0xa8000<=s<0xe8000 else 'f%x'%((s-0xe8000)//0x21000))+' %x'%ch
            C[t]+=w*c/7090;N[t]+=1
    print(a.l_('frames'),'total %.0f ms'%sum(C.values()),' '.join('%s:%.1f(%d)'%(k,x,N[k]) for k,x in C.most_common()))
