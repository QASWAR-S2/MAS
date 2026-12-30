# The home-screen icons in the other three colours, cut from the owner's lockup.svg as it is, the way make.py cuts the PC's. Run from mas2: python3 brand/webicons.py <out>
import re,io,json,sys,os
from PIL import Image
from playwright.sync_api import sync_playwright as P
O=sys.argv[1].rstrip('/')+'/';os.makedirs(O,exist_ok=True)
s=open('brand/lockup.svg',encoding='utf8').read();s=re.sub(r' color="#\w+"','',s);kn=re.search(r'<g transform="translate\(74\.5 -135\.5\)">(.*?)</g>',s,re.S)[1]
C={'black':('#050506','#F5F2EA'),'ivory':('#EAE9E5','#050506'),'ice':('#E1E8F3','#071A3D')}
M=json.load(open('../../phone/web/manifest.webmanifest',encoding='utf8'))
with P() as p:
    b=p.chromium.launch();g=b.new_page()
    def shot(k,n,w,r,ring):
        bg,fg=C[k];g.set_viewport_size({'width':n,'height':n});g.set_content(f'<body style="margin:0;background:transparent"><div style="width:{n}px;height:{n}px;border-radius:{n*r}px;background:{bg};color:{fg};display:grid;place-items:center{";box-shadow:inset 0 0 0 1px #8886" if ring else ""}"><svg style="width:{w}%;display:block" viewBox="0 -1 451 273">{kn}</svg></div>');return Image.open(io.BytesIO(g.screenshot(omit_background=True))).convert('RGBA')
    for k in C:
        shot(k,180,74,0,0).convert('RGB').save(O+k+'-180.png');shot(k,512,64.5,0,0).convert('RGB').save(O+k+'-mask.png')
        for n in(192,512):shot(k,n,74,.235,1).save(O+f'{k}-{n}.png')
        m={**M,'background_color':C[k][0],'theme_color':C[k][0],'icons':[{**i,'src':i['src'].replace('icon-',k+'-')} for i in M['icons']]};json.dump(m,open(O+k+'.webmanifest','w',encoding='utf8'),ensure_ascii=False,separators=(',',':'))
        shot(k,256,74,.235,1).save('/tmp/chk_'+k+'.png')
