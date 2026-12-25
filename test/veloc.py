# veloc.py fase [segundos] [perfil]: andando a la derecha, imagenes y tics por segundo (CPU=020|030|0350)
from lock import *
C_={'020':{},'030':dict(puae_cpu_model=b'68030',puae_cpu_multiplier=b'8'),'0350':dict(puae_cpu_model=b'68030',puae_cpu_multiplier=b'16')}[os.environ.get('CPU','030')]
def arranca(sec,cpu=C_):
    a=Amiga(**cpu);a.boot();a.wr(a.A('joyf'),b'\1\xff');G=lambda o:a.w(GVAR(o))
    a.wr(a.A('nowait'),b'\1')
    while a.w(GVAR(0xcaa))<8:a.step(5)
    for o,v in((0xd06,sec),(0xca6,0),(0xca4,6)):a.ww(GVAR(o),v)
    for i in range(1500):
        if G(0xca4)==9:break
        a.step(2)
    a.step(20);return a
def perfil(a,n=45):
    S=sorted((v-BASE,k) for k,v in a.syms.items() if BASE+0x380000<=v<BASE+0x480000);import bisect,collections
    K=[v for v,_ in S];c=collections.Counter();t=0
    for i in np.nonzero(a.prof)[0]:
        p=int(i)*2-BASE;q=int(a.prof[i]);t+=q
        c[S[bisect.bisect_right(K,p)-1][1] if p>=0x380000 and p<0x480000 else 'juego %05x'%(p&~0x7ff) if 0<=p<0x90000 else 'otro']+=q
    ad=[int(i)*2-BASE for i in np.nonzero(a.prof)[0] if 0x380000<=int(i)*2-BASE<0x480000]
    import subprocess;o=subprocess.run(['m68k-linux-gnu-addr2line','-e',B+'/eng0.elf']+[hex(0x10000000+x) for x in ad],capture_output=True,text=True).stdout.splitlines()
    L=collections.Counter()
    for x,l in zip(ad,o):L[l.split(' ')[0].split('/')[-1]]+=int(a.prof[(x+BASE)//2])
    print('   ',' '.join('%s=%.1f'%(l,100*v/t) for l,v in L.most_common(40)))
    top=np.argsort(a.prof)[::-1][:12];print('   ',[(hex(int(i)*2-BASE),round(100*int(a.prof[i])/t,1)) for i in top])
    J=sum(v for k,v in c.items() if k.startswith('juego'));print('    juego %.1f%% motor %.1f%% otro %.1f%%'%(100*J/t,100*(t-J-c['otro'])/t,100*c['otro']/t))
    for k,v in c.most_common(n):print('   %5.1f%% %s'%(100*v/t,k))
if __name__=='__main__':
    sec=int(sys.argv[1]);n=int(sys.argv[2]) if len(sys.argv)>2 else 4
    a=arranca(sec);a.wr(a.A('joyf'),b'\1\xf7')
    a.step(100)
    et=a.l_('e1tiles');e,ec,eb=(a.l_(k) for k in('e1frames','e1cpu','e1blits'));t,s,b,f=(a.l_(k) for k in('ticks','shownn','behind','frames'));a.prof[:]=0;a.prof_on.value=1 if len(sys.argv)>3 else 0
    for i in range(50*n):
        a.ww(GVAR(0xcf8),0);a.step(1,B+'/v%02d.png'%sec if i==50*n-1 else None,1)
    a.prof_on.value=0;a.prof[0]=0
    print('fase',sec,'imagenes/s %.1f'%((a.l_('shownn')-s)/n),'tics/s %.1f'%((a.l_('frames')-f)/n),'nativas',a.l_('e1frames')-e,'cpu',a.l_('e1cpu')-ec,'blits',a.l_('e1blits')-eb,'fichas',a.l_('e1tiles')-et,'cam',a.w(GVAR(0xaa4)),a.crash() or '')
    if len(sys.argv)>3:perfil(a)
