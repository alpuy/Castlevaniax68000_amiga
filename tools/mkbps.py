"""parche/dracula_amiga.bps: de los ficheros del juego seguidos (orden de dim.LISTA) a dracula.dat"""
import struct,zlib
def num(n):
    o=bytearray()
    while 1:
        x=n&127;n>>=7
        if not n:o.append(x|128);return bytes(o)
        o.append(x);n-=1
def crea(src,dst,tramos):
    """tramos: (destino, origen, longitud) que se corresponden byte a byte salvo retoques"""
    out=bytearray(b'BPS1'+num(len(src))+num(len(dst))+num(0)); sp=i=raw=0; lit=bytearray(); tr=sorted(tramos)
    def flush():
        nonlocal raw,lit
        if lit: out.extend(num((len(lit)-1)<<2|1)+lit); raw+=len(lit); lit=bytearray()
    while i<len(dst):
        t=next((t for t in tr if t[0]<=i<t[0]+t[2]),None); n=0
        if t:
            j=i-t[0]+t[1]; m=t[0]+t[2]-i
            if dst[i:i+m]==src[j:j+m]: n=m
            else:
                while n<m and dst[i+n]==src[j+n]: n+=1
        if n>=5 or t and n==t[2]: flush(); out+=num((n-1)<<2|2)+num(abs(j-sp)<<1|(j<sp)); sp=j+n; i+=n; continue
        lit.append(dst[i]); i+=1
    flush(); out+=struct.pack('<II',zlib.crc32(src),zlib.crc32(dst)); out+=struct.pack('<I',zlib.crc32(out)); print('parche',len(out),'literales',raw); return bytes(out)
