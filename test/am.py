# arnes de la A1200 (PUAE): arranca, inyecta el programa en RAM, lee memoria, perfila
import sys,struct,os,pickle,ctypes as C,numpy as np
T=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,T); from lr import *
B=os.path.abspath(T+'/../build'); UAE=os.environ.get('PUAE','/home/user/work/emu/libretro-uae/puae_libretro.so'); BASE=int(os.environ.get('BASE','0x200000'),16)
OPT={'puae_model':b'A1200','puae_video_standard':b'PAL','puae_cpu_compatibility':b'exact','puae_video_resolution':b'lores','puae_video_vresolution':b'single','puae_crop':b'disabled','puae_floppy_speed':b'0','puae_floppy_sound':b'100','puae_immediate_blits':b'false','puae_kickstart':b'auto','puae_sound_filter':b'off','puae_vkbd_transparency':b'0%','puae_statusbar':b'bottom','puae_use_whdload':b'disabled','puae_gfx_framerate':b'disabled'}
class Amiga(Core):
    def __init__(s,adf=None,**o):
        op=dict(OPT);op.update({k:v.encode() for k,v in (x.split('=') for x in os.environ.get('UAE','').split(',') if x)});op.update(o)   # UAE=opcion=valor,...
        super().__init__(UAE,B+'/sys',op)
        s.l.retro_get_memory_data.restype=C.c_void_p
        assert s.load(adf or B+'/dev.adf')
        F=lambda n,r,*a:C.CFUNCTYPE(r,*a)(s.base+s.sy[n])
        u=C.c_uint32;s.rl=F('dbg_rl',u,u);s.wl_=F('dbg_wl',None,u,u);s.wb=F('dbg_wb',None,u,u);s.rb=F('dbg_rb',u,u);s.reg=F('dbg_reg',u,C.c_int)
        v=lambda n:u.from_address(s.base+s.sy[n]);s.prof_on=v('dbg_prof_on');s.histn=v('dbg_histn');s.brk=v('dbg_brk');s.brkhit=v('dbg_brkhit')
        s.prof=np.ctypeslib.as_array((u*(1<<23)).from_address(s.base+s.sy['dbg_prof']));s.hist=np.ctypeslib.as_array((u*65536).from_address(s.base+s.sy['dbg_hist']))
        s.P=pickle.load(open(B+'/port.pkl','rb')); s.syms={k:v+BASE for k,v in s.P['sym'].items()}; s.fm=None
    def chip(s):return s.l.retro_get_memory_data(2)
    def fast(s):
        """puntero directo a la memoria fast: se busca una marca"""
        return s.fm
    def rd(s,a,n):
        if a+n<=0x200000:return C.string_at(s.chip()+a,n)
        if s.fm:return C.string_at(s.fm+a-BASE,n)
        return b''.join(struct.pack('>I',s.rl(a+i)) for i in range(0,n,4))[:n]
    def wr(s,a,b):
        if a+len(b)<=0x200000:C.memmove(s.chip()+a,bytes(b),len(b))
        elif s.fm:C.memmove(s.fm+a-BASE,bytes(b),len(b))
        else:
            for i,x in enumerate(b):s.wb(a+i,x)
    def A(s,a):return a if isinstance(a,int) else s.syms[a]
    def w(s,a):return struct.unpack('>H',s.rd(s.A(a),2))[0]
    def l_(s,a):return struct.unpack('>I',s.rd(s.A(a),4))[0]
    def ww(s,a,v):s.wr(s.A(a),struct.pack('>H',v&0xffff))
    def save(s):
        n=s.l.retro_serialize_size();b=C.create_string_buffer(n);assert s.l.retro_serialize(b,n);return b,n
    def restore(s,x):assert s.l.retro_unserialize(*x)
    def boot(s):
        for f in range(4000):
            s.want=False;s.run()
            if s.l_(0x1ffff4)==0x52454459:break
        else:sys.stderr.write('no arranca');os._exit(1)
        C.CDLL(None).fflush(None);os.dup2(s.o1,1);os.close(s.o1)
        fm=[k for k in s.sy if 'fastmem' in k.lower()]
        for k in('fastmem_bank','fastmem_nojit_bank','z3fastmem_bank'):
            if k in s.sy: 
                p=C.string_at(s.base+s.sy[k],0x80)
                q=np.frombuffer(p,np.uint64)
                for off in range(16):
                    v=int(q[off])
                    if 0x10000<v<1<<47:
                        s.wl_(BASE+0x7f0000,0x5aa51234)
                        try:
                            if s.sane(v) and C.string_at(v+0x7f0000,4)==b'\x5a\xa5\x12\x34': s.fm=v
                        except Exception: pass
        im=bytearray(s.P['im'])
        for r in s.P['rel']: struct.pack_into('>I',im,r,struct.unpack_from('>I',im,r)[0]+BASE&0xffffffff)
        struct.pack_into('>I',im,0x380004,int(os.environ.get('CHIP','0x20000'),16))
        s.wr(BASE,im); s.wr(0x1ffffc,struct.pack('>I',s.syms['_start']));s.wr(0x1ffff8,bytes(4));s.wr(0x1ffff0,b'GOGO');return f
    def sane(s,v):
        for l in open('/proc/self/maps'):
            a,b=(int(x,16) for x in l.split()[0].split('-'))
            if a<=v and v+0x800000<=b: return True
        return False
    def step(s,n=1,pic=None,k=2):
        for i in range(n):
            s.want=(i==n-1) and pic is not None;s.run()
        if pic:s.shot(pic,k)
    def crash(s):
        v=s.l_('crashpc')
        return v and 'CRASH pc %x vec %x regs %s'%(v,s.w('crashvec'),s.rd(s.A('crashregs'),64).hex(' ',4))
