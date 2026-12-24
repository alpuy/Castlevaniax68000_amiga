import sys;from am import *
a=Amiga(); print('boot',a.boot(),'fast',a.fm)
for i in range(int(sys.argv[1])):
    a.step(50,B+'/s%02d.png'%i,1)
    print(i,'ticks',a.l_('ticks'),'frames',a.l_('frames'),'shown',a.l_('shownn'),'behind',a.l_('behind'),'pc %x'%a.reg(16),'npen',a.l_('npen'),a.crash() or '')
    if a.crash():break
