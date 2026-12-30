# Icons and installer art, cut from the owner's lockup.svg as it is. Run from mas2: python3 brand/make.py
import re,io,struct
from PIL import Image
from playwright.sync_api import sync_playwright as P
s=open('brand/lockup.svg',encoding='utf8').read();s=re.sub(r' color="#\w+"','',s).replace('<title>ماس</title>','');kn=re.search(r'<g transform="translate\(74\.5 -135\.5\)">(.*?)</g>',s,re.S)[1]
C={'navy':('#071A3D','#FFFFFF'),'black':('#050506','#F5F2EA'),'ivory':('#EAE9E5','#050506'),'ice':('#E1E8F3','#071A3D')};S=(16,20,24,32,40,48,64,128,256)
def ico(name,ims): # every size drawn on its own, never scaled from another
    d=[];o=6+16*len(ims);h=struct.pack('<HHH',0,1,len(ims));b=b''
    for im in ims:
        f=io.BytesIO();im.save(f,'PNG');x=f.getvalue();h+=struct.pack('<BBBBHHII',im.width%256,im.height%256,0,0,1,32,len(x),o+len(b));b+=x
    open(name,'wb').write(h+b)
with P() as p:
    b=p.chromium.launch();g=b.new_page()
    def shot(html,w,h=None):
        g.set_viewport_size({'width':w,'height':h or w});g.set_content('<body style="margin:0;background:transparent">'+html);return Image.open(io.BytesIO(g.screenshot(omit_background=True))).convert('RGBA')
    def tile(k,n):
        bg,fg=C[k];ring=';box-shadow:inset 0 0 0 1px #8886' if n>=24 else ''
        return shot(f'<div style="width:{n}px;height:{n}px;border-radius:{n*.235}px;background:{bg};color:{fg};display:grid;place-items:center{ring}"><svg style="width:{74 if n>24 else 86}%;display:block" viewBox="0 -1 451 273">{kn}</svg></div>',n)
    for k in C: ico('app.ico' if k=='navy' else f'brand/{k}.ico',[tile(k,n) for n in S])
    tile('navy',256).save('icon.png')
    bell='<svg width="{0}" height="{0}" viewBox="0 0 24 24" fill="none" stroke="{1}" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round"><path d="M6 16.500V11a6 6 0 0 1 12 0v5.500l1.500 2h-15zM10 21h4"/></svg>'
    for n,c in(('w','#ffffff'),('d','#1b1b1b')): ico(f'brand/bell-{n}.ico',[shot(bell.format(z,c),z) for z in(16,20,24,32,48)])
    im=shot(f'<div style="width:328px;height:628px;background:#071A3D;color:#fff;display:grid;place-items:center"><div style="width:230px">{s}</div></div>',328,628).convert('RGB');im.save('side.bmp')
