# the page for the browser and the phone, from the same parts as the PC's (mas2). Usage: build.py [version]
#   public/      what goes up: minified, no names left to reach from outside
#   public-dev/  the same page readable, for the interface tests on this machine only. Never upload it
import json,re,os,sys,shutil,subprocess,hashlib
R=os.path.dirname(os.path.abspath(__file__))+'/';M=os.path.abspath(R+'../app')+'/';sys.path.insert(0,M);os.chdir(M);subprocess.run(['python3','bundle.py'],check=True,stdout=subprocess.DEVNULL)
P=json.load(open('parts.json'));rd=lambda f:open(f,encoding='utf8').read();ES=R+'tools/node_modules/.bin/esbuild'
FILES=['web.js','a1.js','qd.js','qrmake.min.js','pk.js','w.js','sh.js','sy.js','fl.js','fv.js','st.js','cl.js','ev.js','tt.js','dv.js','qt.js','me.js','br.js','up.js','ms.js','act.js','ail.js','ai.js','a2.js','a3.js','ph.js']
js="'use strict';\nconst WEB=true;\n"+P['web']+''.join(rd(f).replace("'use strict';",'',1) if f=='a1.js' else rd(f) for f in FILES)
fn=json.load(open('parts.json'))['fontsw'];css='html,body{height:100%;margin:0;overflow:hidden}'+P['css']+rd('web.css')+fn
html='''<!DOCTYPE html><html lang="ar" dir="rtl" style="background:#071A3D"><head><meta charset="utf-8"><title>MAS</title><meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover,interactive-widget=resizes-content"><meta name="theme-color" content="#071A3D"><meta name="robots" content="noindex"><meta name="description" content="مهامك ومشاريعك وجدولك، بدون حساب"><meta name="mobile-web-app-capable" content="yes"><meta name="apple-mobile-web-app-title" content="ماس"><meta name="apple-mobile-web-app-status-bar-style" content="black-translucent"><meta name="format-detection" content="telephone=no"><link rel="manifest" href="manifest.webmanifest"><link rel="icon" href="icon-192.png"><link rel="apple-touch-icon" href="icon-180.png"><link rel="stylesheet" href="app.css"><style>html.stand_{min-height:min(100lvh,calc(100% + env(safe-area-inset-top)))!important}</style><script src="fit.js"></script></head><body>'''+P['body']+'''<noscript>MAS needs JavaScript</noscript>'''+''.join(f'<script src="{x}.js"></script>' for x in('core','store','sync','app'))+'</body></html>'
def out(d,mini):
    shutil.rmtree(d,ignore_errors=True);a=d+'app/';os.makedirs(a+'f');w=lambda n,x:open(a+n,'w',encoding='utf8').write(x)
    for f in os.listdir('fonts-web'):shutil.copy('fonts-web/'+f,a+'f/'+f)
    for f in('icon-192.png','icon-512.png','icon-180.png','icon-mask.png','manifest.webmanifest'):shutil.copy(R+'web/'+f,a+f)
    shutil.copy(R+'tools/qrread.min.js',a+'qrread.js');w('licenses.txt','\ufeff'+'\n\n'.join(rd(M+f).strip() for f in('THIRD-PARTY.txt','OFL.txt','OFL-ArefRuqaa.txt'))+'\n');shutil.copy(R+'web/_headers',d+'_headers');w('index.html',html)
    def m(x,l='js',iife=False):
        if not mini:return x
        r=subprocess.run([ES,'--minify','--charset=utf8','--loader='+l,'--target=safari16,chrome109','--legal-comments=none']+(['--format=iife'] if iife else []),input=x,capture_output=True,text=True);assert not r.returncode,r.stderr[:2000];return r.stdout
    w('app.js',m(js,iife=True));w('app.css',m(css,'css'))
    for f in('fit.js','core.js','store.js','sync.js'):w(f,m(rd(R+'web/'+f)))
    files=['./']+sorted(f for f in(os.path.relpath(os.path.join(p,x),a) for p,_,l in os.walk(a) for x in l) if f not in('index.html','sw.js'))
    shutil.copytree(R+'web/ic',a+'ic')  # the icon in the other colours, only looked at while MAS is being added
    # the page that links ChatGPT and Claude (/authorize): served beside MAS, not part of what MAS keeps for offline
    k=d+'link/';os.makedirs(k);open(k+'link.js','w',encoding='utf8').write(m(rd(R+'web/core.js')+'\n'+rd(R+'web/link.js')));open(k+'link.css','w',encoding='utf8').write(m(rd(R+'web/link.css'),'css'))
    os.makedirs(a+'film')  # the owner's films, byte for byte. Not in the list the page keeps for offline: it takes the two it needs by itself
    for k in('navy','black','ivory','ice'):
        for x in('in','back'):shutil.copy(M+f'brand/{k}-{x}.mp4',a+'film/')
    sw=rd(R+'web/sw.js');v='mas-'+hashlib.sha256(b''.join(open(a+f,'rb').read() for f in files[1:])+html.encode()+sw.encode()).hexdigest()[:12]
    sw=re.sub(r"const V='mas-1',FILES=\[.*?\];.*","const V='%s',FILES=%s;"%(v,json.dumps(files)),sw,count=1);assert v in sw;w('sw.js',m(sw));return v,sum(os.path.getsize(os.path.join(p,x)) for p,_,l in os.walk(d) for x in l)
print(out(R+'public/',True),out(R+'public-dev/',False))
