import sys;from PIL import Image
f=sys.argv[2:];c=int(sys.argv[1].split(':')[0]);ims=[Image.open(x) for x in f];w,h=ims[0].size;o=Image.new('RGB',(c*w,(len(f)+c-1)//c*h))
for i,m in enumerate(ims):o.paste(m,(i%c*w,i//c*h))
o.save(sys.argv[1].split(':')[1])
