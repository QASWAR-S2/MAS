import base64,json,re
b=lambda f:base64.b64encode(open(f,'rb').read()).decode()
R='../v2/ibm-plex-sans-arabic/package/files/ibm-plex-sans-arabic-%s-%d-normal.woff2'
import os
if not os.path.exists('fonts-web'): 
    os.mkdir('fonts-web')
    import shutil
    for s in('arabic','latin'):
        for w in(400,500,600,700): shutil.copy(R%(s,w),f'fonts-web/{s}-{w}.woff2')
fonts=''.join('@font-face{font-family:Plex;font-weight:%d;src:url(data:font/woff2;base64,%s) format("woff2");unicode-range:%s}'%(w,b(f'fonts-web/{s}-{w}.woff2'),r) for w in(400,500,600,700) for s,r in(('arabic','U+0600-06FF,U+200C-200E,U+FB50-FDFF,U+FE70-FEFC'),('latin','U+0000-00FF,U+2000-206F,U+2212')))
fw=re.sub(r'url\(data:font/woff2;base64,[^)]*\)',lambda m,n=iter([f'{s}-{w}' for w in(400,500,600,700) for s in('arabic','latin')]):'url(f/%s.woff2)'%next(n),fonts).replace('}','font-display:swap}')+'@font-face{font-family:Ruqaa;font-weight:700;src:url(f/ruqaa.woff2) format("woff2");font-display:swap}'
d={}
for l in open('en.txt',encoding='utf8'):
    l=l.rstrip('\n')
    if '=' in l:
        a,e=l.split('=',1); a=re.sub(r'\d+(?:[.:]\d+)*','#',a) if re.search(r'\d',a) and re.sub(r'\D','',a)==re.sub(r'\D','',e) else a
        e=re.sub(r'\d+(?:[.:]\d+)*','#',e) if '#' in a else e
        d.setdefault(a,e)
if os.path.exists('../phone/web/core.js'):
    import shutil;shutil.copy('../phone/web/core.js','core.js') # one file for this page, the phone and the tests
js=''.join(open(f,encoding='utf8').read() for f in('a1.js','qd.js','qrmake.min.js','core.js','pk.js','w.js','sh.js','sy.js','fl.js','fv.js','st.js','cl.js','ev.js','tt.js','dv.js','qt.js','me.js','br.js','up.js','ms.js','act.js','ail.js','mf.js','ai.js','a2.js','a3.js'))
import zlib
QT=[];who='';qs=set()
for l in open('quotes.txt',encoding='utf8'):
    l=l.strip()
    if not l or l[0]=='#': continue
    if '|' not in l: who=l;continue
    qt_,qa,*qb=l.split('|');qb=qb[0] if qb else '';qk='%08x'%zlib.crc32(re.sub('[^\u0621-\u064a]','',qa+qb).encode());assert qk not in qs,l;qs.add(qk);QT.append([qk,qt_,qa,qb,who])
qi='// made by bundle.py from quotes.txt\n'+'\n'.join('{"%s",\'%s\',L"%s",L"%s",L"%s"},'%tuple(q) for q in QT)+'\n'
if not os.path.exists('quotes.inc') or open('quotes.inc',encoding='utf8').read()!=qi: open('quotes.inc','w',encoding='utf8').write(qi)
CT={};rg=['','']
for l in open('cities.txt',encoding='utf8'):
    l=l.strip()
    if l.startswith('#'): rg=l[1:].split('|')
    elif l: a,e,la,lo=l.split('|');CT[a]=[float(la),float(lo),e,*rg]
open('cities.inc','w',encoding='utf8').write(',\n'.join('{"%s","%s",%r,%r}'%(a,v[2],v[0],v[1]) for a,v in CT.items()))
lk=open('brand/lockup.svg',encoding='utf8').read();lk=re.sub(r' color="#\w+"','',lk).replace('<title>ماس</title>','')
kn=re.search(r'<g transform="translate\(74\.5 -135\.5\)">(.*?)</g>',lk,re.S)[1]
hj=open('hijri.h').read();hjt='{y:%s,m:%s,d:[%s]}'%(re.search(r'HJ_Y=(\d+)',hj)[1],re.search(r'HJ_M=(\d+)',hj)[1],re.search(r'HJ\[\]=\{([^}]*)\}',hj)[1])
pre=lambda q:"const DICT="+json.dumps(d,ensure_ascii=False)+";\nconst CITY="+json.dumps(CT,ensure_ascii=False)+";\nconst QT="+json.dumps(q,ensure_ascii=False,separators=(',',':'))+";\nconst VER="+json.dumps(re.search(r'MAS_VER "([^"]*)"',open("ver.h").read())[1])+";\nconst LOCK="+json.dumps(lk)+",KNOT="+json.dumps(kn)+";\nconst HJT="+hjt+";\n"
js=js.replace("'use strict';","'use strict';\nconst WEB=false;\n"+pre(QT),1)
body='<div id="app"><div id="dg"></div><div id="rz"></div><aside></aside><main></main><dialog id="dlg"></dialog><dialog id="pal"></dialog><div id="toast" role="status"></div></div>'
css=open('app.css',encoding='utf8').read()+open('w.css',encoding='utf8').read()+open('sh.css',encoding='utf8').read()+open('ui.css',encoding='utf8').read()+open('th.css',encoding='utf8').read()
fonts+='@font-face{font-family:Ruqaa;font-weight:700;src:url(data:font/woff2;base64,'+b('fonts-web/ruqaa.woff2')+') format("woff2")}'
open('app.built.html','w',encoding='utf8').write('<!DOCTYPE html><html lang="ar"><head><meta charset="utf-8"><title>MAS</title><style>html,body{height:100%;margin:0;overflow:hidden}'+css+fonts+'</style></head><body>'+body+'<script>'+js+'</script></body></html>')
json.dump({'dict':json.dumps(d,ensure_ascii=False),'css':css,'fonts':fonts,'js':js,'body':body,'web':pre([]),'fontsw':fw},open('parts.json','w'))
print(len(d),os.path.getsize('app.built.html'))
