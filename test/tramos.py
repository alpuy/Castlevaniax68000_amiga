# tramos.py fase...: registros de video por tramos de lineas que ve el motor
from veloc import *
SG=struct.Struct('>6H8H5Hh')
def tramos(a):
    n=a.l_('nsg');b=a.rd(a.A('sg'),n*SG.size);return [SG.unpack_from(b,i*SG.size) for i in range(n)]
if __name__=='__main__':
    for sec in map(int,sys.argv[1:]):
        a=arranca(sec,dict(puae_cpu_model=b'68030',puae_cpu_multiplier=b'16'));a.wr(a.A('joyf'),b'\1\xf7')
        for i in range(60):a.ww(GVAR(0xcf8),0);a.step(1)
        T=tramos(a);print('fase',sec,'tramos',len(T))
        ant=None;k=0
        for t in T:
            c=t[1:4]+t[6:8]+t[10:12]+t[14:15]
            if c!=ant or len(T)<5:
                print('  y%3d r0 %x r1 %04x r2 %04x tx %d,%d g0 %d,%d g1 %d,%d bc %x b0 %d,%d b1 %d,%d'%(t[0],t[1],t[2],t[3],t[4],t[5],t[6],t[7],t[10],t[11],t[14],t[15],t[16],t[17],t[18]));k+=1
            ant=c
            if k>12:break
