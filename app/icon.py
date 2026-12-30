import cairocffi as c,io
from PIL import Image
ims=[]
for s in (16,20,24,32,48,64,128,256):
    f=c.ImageSurface(c.FORMAT_ARGB32,s,s);x=c.Context(f);x.scale(s/64,s/64)
    def rr(a,b,w,h,r):
        x.new_sub_path();x.arc(a+w-r,b+r,r,-1.5708,0);x.arc(a+w-r,b+h-r,r,0,1.5708);x.arc(a+r,b+h-r,r,1.5708,3.1416);x.arc(a+r,b+r,r,3.1416,4.7124);x.close_path()
    x.set_source_rgb(.95,.955,.965);rr(2,4,60,56,14);x.fill()
    x.set_source_rgb(.03,.03,.04)  # the notch itself is the mark: no letter, no diamond
    x.new_path();x.move_to(12,4);x.curve_to(15,4,17,6,17,9);x.line_to(17,16);x.curve_to(17,21,20,24,25,24);x.line_to(39,24);x.curve_to(44,24,47,21,47,16);x.line_to(47,9);x.curve_to(47,6,49,4,52,4);x.close_path();x.fill()
    x.set_source_rgb(.55,.48,1);rr(14,36,36,7,3.5);x.fill();x.set_source_rgba(.03,.03,.04,.28);rr(14,48,24,6,3);x.fill()
    b=io.BytesIO();f.write_to_png(b);ims.append(Image.open(b).convert('RGBA'))
ims[-1].save('app.ico',sizes=[i.size for i in ims],append_images=ims[:-1]);ims[-1].save('icon.png')
