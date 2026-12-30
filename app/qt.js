/* ---- quotes: verses and sayings of real people, shown by the notch. QT rows: id, tag, first half, second half, author */
const qOf=()=>D.settings.quotes,qFocus=()=>qOf().focus===undefined?!EN:!!qOf().focus,QV={a:'',b:'',w:''},qN=s=>s.replace(/[\u064b-\u0652\u0670\u0640]/g,'').replace(/[أإآ]/g,'ا').replace(/ى/g,'ي').replace(/ة/g,'ه').toLowerCase();
function qSet(row,grp,up){const q=qOf(),off=new Set(q.off),say=(a,b,w,...c)=>h('div',{class:'rw qr','data-q':qN(a+' '+(b||'')+' '+(w||''))},h('div',{dir:'auto'},h('div',{class:'qv'},T(a)),b&&h('div',{class:'qv'},T(b)),w&&h('p',null,T(w))),h('span',{class:'rowx'},c)),
 add=()=>{const a=QV.a.trim(),b=QV.b.trim(),w=QV.w.trim();if(!a)return;q.mine.unshift({id:uid(),a:a.slice(0,160),b:b.slice(0,90),w:w.slice(0,50)});QV.a=QV.b=QV.w='';up();toast('انضافت لعباراتك')},
 f=(k,l,n)=>h('input',{class:'in',value:QV[k],placeholder:l,'aria-label':l,dir:'auto',maxlength:n,oninput:e=>{QV[k]=e.target.value},onkeydown:e=>{if(e.key=='Enter'&&!e.isComposing)add()}});
 return[grp(null,
  row('تطلع وأنت مركّز','بدون صوت، والوقت يبقى ظاهر.',tog(qFocus(),'تطلع وأنت مركّز',v=>{q.focus=v;up()})),
  qFocus()&&row('متى تطلع',null,seg([[0,'أوله ونصه وآخره'],[1,'كل مدة أحددها']],q.fe>0?1:0,v=>{q.fe=+v?5:0;up()})),
  qFocus()&&q.fe>0&&row('كل كم في التركيز',null,stepr(+q.fe,EN?'min':'د','كل كم في التركيز',1,120,v=>{q.fe=v;up()})),
  row('تطلع طول اليوم','وأنت تشتغل بدون تركيز.',tog(q.day,'تطلع طول اليوم',v=>{q.day=v;up()})),
  q.day&&row('كل كم في اليوم',null,stepr(+q.every,EN?'min':'د','كل كم في اليوم',1,240,v=>{q.every=v;up()})),
  row('جرّبها',null,btn('اعرض عبارة',()=>isl({cmd:'quote'}),'s','play'))),
 grp('عباراتي',h('div',{class:'rw',style:'display:block'},h('div',{class:'qa'},f('a','العبارة أو الشطر الأول',160),f('b','الشطر الثاني، إذا كانت بيت',90),f('w','القائل، اختياري',50),btn('أضف',add,'p'))),
  q.mine.map(m=>say(m.a,m.b,m.w,btn('اعرضها',()=>isl({cmd:'quote',id:m.id}),'s'),btn('شيلها',()=>{const o=q.mine;q.mine=o.filter(x=>x!==m);up();toast('انحذفت',()=>{q.mine=o;up()})},'s d')))),
 grp('الموجودة في ماس',row(EN?T(QT.length+' verses and sayings, in Arabic'):T(QT.length+' بيت وقول'),'من الدواوين وكتب التراث، وكل وحدة تحتها قائلها. ما تتكرر لين تخلص كلها.',btn(view.qt?'إخفاء القائمة':'عرض القائمة',()=>{view.qt=!view.qt;render()},'s')),
  view.qt&&h('div',{class:'rw',style:'display:block'},h('input',{class:'in',placeholder:'ابحث بكلمة أو باسم القائل','aria-label':'ابحث بكلمة أو باسم القائل',dir:'auto',style:'width:100%',oninput:e=>{const k=qN(e.target.value.trim());e.target.closest('.grp').querySelectorAll('.qr').forEach(r=>{r.style.display=r.dataset.q.includes(k)?'':'none'})}})),
  view.qt&&QT.map(([i,,a,b,w])=>say(a,b,w,btn('اعرضها',()=>isl({cmd:'quote',id:i}),'s'),tog(!off.has(i),'تظهر',v=>{q.off=v?q.off.filter(x=>x!=i):[...q.off,i];save()}))))]}
