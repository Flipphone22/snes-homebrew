import glob,os,sys
from PIL import Image
f=sorted(glob.glob(os.path.expanduser('~/sm64sa1/head/pics/*.ppm')))[:int(sys.argv[2])]
s=Image.new('RGB',(320*4,240*((len(f)+3)//4)))
for i,q in enumerate(f): s.paste(Image.open(q),(i%4*320,i//4*240))
s.save(sys.argv[1])
