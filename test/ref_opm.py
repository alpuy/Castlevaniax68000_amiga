# ref_opm.py canciones [segundos]: referencia con un YM2151 exacto (ymfm-py) y KMDRV en Musashi (herramientas del port de Mega Drive) -> build/r_xx.wav; compara con build/m_xx.wav
import sys,os,wave,numpy as np
T=os.path.dirname(os.path.abspath(__file__));B=T+'/../build'
def ref(c,seg):
    sys.path.insert(0,os.environ['DRA_ROOT']+'/tools'); import ksim,ymfm
    import adp,struct;f=open(adp.R+'ADPCM_BG.DAT','rb').read();k=ksim.K();pcm=np.zeros(int(62500*(seg+6)));k.call(0x1976,0xf0);k.call(0x23ec);k.call(0x1976,c);y=ymfm.YM2151(clock=4000000);o=[];ac=0
    for t in range(int(seg*244.14)):
        for a,v in k.call(0x23ec):
            y.write_address(a);y.write_data(v)
        ac+=62500/244.14;n=int(ac);ac-=n;o.append(np.array(y.generate(n)).reshape(n,-1))
        q=k.r[ksim.BASE+0x1764:ksim.BASE+0x1768]
        if q.any():
            v=int.from_bytes(bytes(q),'big')-ksim.SND;fast=k.r[ksim.BASE+0x16f6];q[:]=0;ln=min(struct.unpack_from('>I',f,v)[0],65535,len(f)-v-4)
            x=np.repeat(adp.dec(f[v+4:v+4+ln])*16.,4 if fast else 8);p0=int(t*62500/244.14);pcm[p0:]=0;n=min(len(x),len(pcm)-p0);pcm[p0:p0+n]=x[:n]
    o=np.concatenate(o).astype(float);return o+pcm[:len(o),None],62500
def carga(f):
    w=wave.open(f);return np.frombuffer(w.readframes(w.getnframes()),'<i2').reshape(-1,2).astype(float),w.getframerate()
def bandas(x,sr,hop=.02,n=48):
    x=x.mean(1);N=int(sr*.08);H=int(sr*hop);f=np.fft.rfftfreq(N,1/sr);e=np.geomspace(60,5000,n+1);W=np.hanning(N)
    M=np.array([(f>=a)&(f<b) if ((f>=a)&(f<b)).any() else np.abs(f-(a*b)**.5)==np.abs(f-(a*b)**.5).min() for a,b in zip(e,e[1:])],float)
    return np.array([M@(np.abs(np.fft.rfft(W*x[i:i+N]))**2) for i in range(0,len(x)-N,H)])
if __name__=='__main__':
    seg=float(sys.argv[2]) if len(sys.argv)>2 else 6
    for c in [int(v,16) for v in sys.argv[1].split(',')]:
        r,sr=ref(c,seg);w=wave.open(B+'/r_%02x.wav'%c,'wb');w.setnchannels(2);w.setsampwidth(2);w.setframerate(sr);w.writeframes(np.clip(r,-32768,32767).astype('<i2').tobytes());w.close()
        m,ms=carga(B+'/m_%02x.wav'%c);A=bandas(r,sr);D=bandas(m,ms);best=None
        for d in range(-5,60):
            a=A[max(0,-d):];b=D[max(0,d):];n=min(len(a),len(b));a=np.sqrt(a[:n]);b=np.sqrt(b[:n])
            q=(a*b).sum()/np.sqrt((a*a).sum()*(b*b).sum())
            if best is None or q>best[0]:best=(q,d,a,b)
        q,d,a,b=best;lev=20*np.log10(np.maximum(b.mean(0),1e-3)/np.maximum(a.mean(0),1e-3));lev-=np.median(lev)
        print('%02x parecido %.3f desfase %d rms ref %d amiga %d'%(c,q,d,np.sqrt((r**2).mean()),np.sqrt((m**2).mean())),'dB por octava',[round(float(v)) for v in lev.reshape(-1,8).mean(1)])
