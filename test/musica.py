# musica.py orden[,orden] [segundos]: toca canciones (b0..c6) o efectos en la Amiga -> build/m_xx.wav; mide voces y coste
from veloc import *
import wave
def nueva(o=None):
    a=Amiga(**(o or dict(puae_cpu_model=b'68030',puae_cpu_multiplier=b'8')));a.boot()
    while a.w(GVAR(0xcaa))<8:a.step(5)
    return a
def orden(a,c):
    n=a.l_('cqw');a.wr(a.A('cq')+(n&31),bytes([c]));a.wr(a.A('cqw'),struct.pack('>I',n+1))
def graba(a,seg,f=None):
    a.keep=True;a.audio.clear();a.step(int(seg*50));a.keep=False;x=np.frombuffer(b''.join(a.audio),'<i2').reshape(-1,2)
    if f:
        w=wave.open(f,'wb');w.setnchannels(2);w.setsampwidth(2);w.setframerate(44100);w.writeframes(x.tobytes());w.close()
    return x
if __name__=='__main__':
    seg=float(sys.argv[2]) if len(sys.argv)>2 else 10;a=nueva();print('muestras',a.l_('nsm'),'crash',a.crash())
    for c in [int(v,16) for v in sys.argv[1].split(',')]:
        orden(a,0xf0);a.step(20);t0=a.l_('sndt');c0=a.l_('sndclip');p0=a.l_('pcmcount');orden(a,c);x=graba(a,seg,B+'/m_%02x.wav'%c)
        n=a.l_('sndt')-t0;print('%02x'%c,'pasos/s %.1f'%(n/seg),'saturadas',a.l_('sndclip')-c0,'percusion',a.l_('pcmcount')-p0,'rms %d pico %d'%(np.sqrt((x.astype(float)**2).mean()),abs(x.astype(int)).max()),a.crash())
