#!/usr/bin/env python3
"""Crea Akumajou Dracula para Amiga 1200 a partir de tus dos disquetes de X68000 (.dim, o .zip con ellos dentro).
Uso: python3 aplicar_parche.py disco1 disco2 [carpeta de salida]
Deja en la carpeta Dracula, Dracula.info, dracula.dat y LEEME.txt: copiala entera al disco duro de la Amiga."""
import sys,os,struct,zlib
H=os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0,H); P=os.path.join(H,'..','parche')
from dim import ficheros,LISTA
def bps(p,s):
    if p[:4]!=b'BPS1' or zlib.crc32(p[:-4])!=struct.unpack('<I',p[-4:])[0]: sys.exit('Parche dañado.')
    if zlib.crc32(s)!=struct.unpack('<I',p[-12:-8])[0]: sys.exit('Los ficheros del juego no son los de la versión esperada (Konami, 1993).')
    i=4
    def num():
        nonlocal i
        d=0;k=1
        while 1:
            x=p[i];i+=1;d+=(x&127)*k
            if x&128: return d
            k<<=7;d+=k
    num();num();m=num();i+=m;o=bytearray();a=0
    while i<len(p)-12:
        v=num();n=(v>>2)+1
        if v&3==1: o+=p[i:i+n];i+=n
        else: d=num();a+=-(d>>1) if d&1 else d>>1;o+=s[a:a+n];a+=n        # el parche solo usa literales y copias del origen
    if zlib.crc32(o)!=struct.unpack('<I',p[-8:-4])[0]: sys.exit('Error al aplicar el parche.')
    return bytes(o)
if __name__=='__main__':
    if len(sys.argv)<3: sys.exit(__doc__)
    f=ficheros(sys.argv[1:3]); falta=[n for n in LISTA if n not in f]
    if falta: sys.exit('Faltan ficheros del juego (¿están los dos discos?): '+', '.join(falta[:6]))
    r=bps(open(P+'/dracula_amiga.bps','rb').read(),b''.join(f[n] for n in LISTA)); out=sys.argv[3] if len(sys.argv)>3 else 'Dracula'
    os.makedirs(out,exist_ok=True); G=lambda n:open(os.path.join(P,n),'rb').read()
    for n,d in(('dracula.dat',r),('Dracula',G('Dracula')),('Dracula.info',G('Dracula.info')),('LEEME.txt',G('LEEME.txt'))):
        open(os.path.join(out,n),'wb').write(d); print('Creado',os.path.join(out,n))
