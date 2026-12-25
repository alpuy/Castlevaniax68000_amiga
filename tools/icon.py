#!/usr/bin/env python3
"""icon.py SALIDA.info: icono de Workbench del cargador (Tool), dibujado aqui con los cuatro colores normales. --png FICHERO: tambien su imagen."""
import sys,struct
W,H=64,40
P=[[0]*W for _ in range(H)]                                             # 0 grey, 1 black, 2 white, 3 blue
def box(x0,y0,x1,y1,c):
    for y in range(max(0,y0),min(H,y1)):
        for x in range(max(0,x0),min(W,x1)):P[y][x]=c
box(0,0,W,H,1);box(1,1,W-1,H-1,3)
L=['..............XX..............','.............XXXX.............','.X...........XXXX...........X.','.XX..........XXXX..........XX.','.XXX........XXXXXX........XXX.','.XXXXX.....XXXXXXXX.....XXXXX.','.XXXXXXXXXXXXXXXXXXXXXXXXXXXX.','XXXXXXXXXXXXXXXXXXXXXXXXXXXXXX','XXXXXXXXXXXXXXXXXXXXXXXXXXXXXX','XXXXXXXXXXXXXXXXXXXXXXXXXXXXXX','XX.XXXX.XXXXXXXXXXXXXX.XXXX.XX','X...XX...XXXXXXXXXXXX...XX...X','.....X....X..XXXX..X....X.....','..............XX..............']
box(20,3,44,27,2)                                                       # luna y murcielago
for y in range(3,27):
    for x in range(20,44):
        if (x-31.5)**2+(y-14.5)**2>140:P[y][x]=3
for j,r in enumerate(L):
    for i,c in enumerate(r):
        if c=='X':box(2+i*2,11+j*2,4+i*2,13+j*2,1)
def info():
    g=struct.pack('>I4h3H5IHI',0,0,0,W,H+1,4|1,3,1,1,0,0,0,0,0,1)       # Gadget; the image is all of it, complement when chosen
    d=struct.pack('>HH',0xe310,1)+g+struct.pack('>BBIIIIIII',3,0,0,0,0x80000000,0x80000000,0,0,8192)
    assert len(d)==78
    rw=(W+15)//16;im=struct.pack('>5hIBBI',0,0,W,H,2,1,3,0,0)
    for p in(0,1):
        for r in P:
            for w in range(rw):im+=struct.pack('>H',sum((r[w*16+b]>>p&1)<<15-b for b in range(16)))
    return d+im
open(sys.argv[1],'wb').write(info())
if '--png' in sys.argv:
    from PIL import Image
    I=Image.new('RGB',(W,H));I.putdata([[(149,149,149),(0,0,0),(255,255,255),(59,103,162)][c] for r in P for c in r]);I.resize((W*6,H*6),0).save(sys.argv[sys.argv.index('--png')+1])
