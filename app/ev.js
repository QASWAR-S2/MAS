/* ---- the user's own events (D.events). No state: an event is not work, so it never counts, never lands in "left over", and just dims when it is over.
   id, title, date (first day), end (last day, when longer than one), from, to ('HH:MM'; no from = all day), place, color, note,
   rep ('day'|'week'|'month'), wd (weekdays for 'week', 0 Sunday), until (last day it may start on), skip (days taken out of the series).
   Keep in step with ownDay() in cal.cpp */
const isD=s=>typeof s=='string'&&/^\d{4}-\d\d-\d\d$/.test(s),isoN=n=>new Date(n*864e5).toISOString().slice(0,10),wdN=n=>((n+4)%7+7)%7;
const spanE=e=>isD(e.end)?Math.max(0,Math.min(400,dNo(e.end)-dNo(e.date))):0;
// does it start on this day? monthly on the 29th to 31st falls on the last day of a shorter month
function startsE(e,k){const a=dNo(e.date);if(k<a||isD(e.until)&&k>dNo(e.until)||(e.skip||[]).includes(isoN(k)))return false;if(!e.rep)return k==a;if(e.rep=='day')return true;if(e.rep=='week')return((e.wd||[]).length?e.wd:[wdN(a)]).includes(wdN(k));if(e.rep!='month')return k==a;const[y,m,d]=isoN(k).split('-').map(Number);return d==Math.min(+e.date.slice(8),new Date(Date.UTC(y,m,0)).getUTCDate())}
function occE(e,k){const L=spanE(e),z=k*1440;if(!e.from)return['',z,z+(L+1)*1440,1];const s=toM(e.from);let q=e.to?L*1440+toM(e.to):L?L*1440+1440:s;if(q<s)q+=1440;return['',z+s,z+q,0]}
function ownOn(d){const n=dNo(d),a=n*1440,b=a+1440,r=[];for(const e of D.events)for(let k=n-spanE(e)-(e.from?1:0);k<=n;k++)if(startsE(e,k)){const o=occE(e,k);if(o[1]<b&&(o[1]>=a||o[2]>a))r.push([...o,e.title||'',e.place||'',e,isoN(k)])}return r}
// the next time it happens (or the last one, when it is all over)
function nextE(e){const n=dNo(iso()),a=dNo(e.date);if(!e.rep)return e.date;for(let k=Math.max(a,n);k<n+800;k++)if(startsE(e,k))return isoN(k);for(let k=n;k>=Math.max(a,n-800);k--)if(startsE(e,k))return isoN(k);return e.date}
const openEv=e=>{const d=nextE(e);view.day=view.cb=d;go('calendar');editEv(e,d)};
const calMinR=(row,up)=>row('التنبيه قبل الوقت','للمواعيد والمهام اللي لها وقت، وبعده تنبيه ثاني إذا بدأت. المحاضرات قبلها بس.',sel([[0,'بدون'],[5,'5 دقايق'],[10,'10 دقايق'],[15,'15 دقيقة'],[30,'30 دقيقة'],[60,'ساعة']],D.settings.calMin==null?10:D.settings.calMin,v=>{D.settings.calMin=+v;up()}));
/* adding: a task or an event */
const addB=d=>h('button',{type:'button',class:'btn p nwt',onclick:e=>addPop(e.currentTarget,d())},ico('plus'),'إضافة');
function addPop(a,d){if(!on('calendar'))return editTask(null,{due:d});const l=h('div',{class:'pkl'},[['calendar','موعد','له وقت ويعدّي',()=>editEv(null,d)],['tasks','مهمة','شغل تنجزه',()=>editTask(null,{due:d})]].map(([i,x,s,f])=>h('button',{type:'button',onclick:()=>{pkClose();f()}},ico(i),h('span',null,x),h('small',null,s)))),p=pkOpen(a,l,230);if(p)popKeys(p,l)}
// "موعد أسنان بكرة 4 العصر", same rule as parseEv() in common.cpp
function parseEv(q){const w=q.trim().split(/\s+/),z=nz(w[0]||'');if(w.length<2||!['موعد','event','appointment'].includes(z))return null;const t=parse(z=='event'?w.slice(1).join(' '):q,{},1),e={id:uid(),title:t.title,date:t.due||iso(),color:PC[4]};if(t.time){e.from=t.time;e.to=addM(t.time,60)}return e}
const addM=(t,n)=>{const m=(toM(t)+n+1440)%1440;return pad(Math.floor(m/60))+':'+pad(m%60)};
/* which one: this time only, or all of them */
function evAsk(t,sub,l1,l2,one,all,back){const go_=f=>()=>{dlg.close();f()},f=h('form',{class:'dg',onsubmit:e=>e.preventDefault()},h('h2',null,t),h('p',{class:'sub'},sub),h('div',{class:'evk'},btn(l1,go_(one),'p'),btn(l2,go_(all))),h('div',{class:'ft'},h('span'),btn('إلغاء',go_(back||(()=>{})))));dlg.replaceChildren(f);if(!dlg.open)dlg.showModal();f.querySelector('.evk .btn').focus()}
const evDay=d=>T(fd(d,{weekday:'long',day:'numeric',month:'long'})+'. ');
// occ: the day this one starts on, for an event that repeats. dr: what was typed, when coming back from the question
function editEv(ev,occ,dr){const nw=!ev,h0=pad(Math.min(22,new Date().getHours()+1))+':00',L=nw?0:spanE(ev),base=nw?{title:'',date:occ||iso(),end:occ||iso(),from:h0,to:addM(h0,60),color:PC[4]}:{...ev,date:occ||ev.date,end:day(L,occ||ev.date)},v=dr||{...base,wd:[...(base.wd||[])]};let c=v.color||PC[4],dn=v.date;
 const a=inp(v.title,'وش الموعد؟',{required:true}),pl=inp(v.place,'مثال: عيادة الابتسامة'),no=h('textarea',{class:'in',style:'min-height:56px',placeholder:'ملاحظات','aria-label':'ملاحظات',value:v.note||''}),d1=dt(v.date),d2=dt(v.end||v.date),f1=inp(v.from||h0,'',{type:'time'}),f2=inp(v.to||addM(v.from||h0,60),'',{type:'time'}),un=dt(v.until),rp=sel([['','ما يتكرر'],['day','كل يوم'],['week','كل أسبوع'],['month','كل شهر']],v.rep||'');let all=!v.from,wd=new Set((v.wd||[]).length?v.wd:[pd(v.date).getDay()]);
 const tb=h('div',{class:'g2'}),ub=h('div',{class:'f'}),wb=h('div',{class:'f'}),tg=h('span'),hint=h('p',{class:'sub'},'إذا كان الشهر أقصر، يطلع في آخر يوم فيه.');
 const draw=()=>{tg.replaceChildren(tog(all,'طول اليوم',x=>{all=x;draw()}));tb.replaceChildren(fld('من',f1),fld('إلى',f2));tb.style.display=all?'none':'';
  const r=rp.value;wb.style.display=r=='week'?'':'none';wb.replaceChildren(h('span',null,'الأيام'),h('div',{class:'sw'},[...Array(7)].map((_,i)=>{const k=(i+D.settings.weekStart)%7;return h('button',{type:'button',class:'chp'+(wd.has(k)?' on':''),'aria-pressed':String(wd.has(k)),onclick:()=>{wd.has(k)?wd.delete(k):wd.add(k);draw()}},T(fd(day(k-new Date().getDay()),{weekday:'short'})))})));
  ub.style.display=r?'':'none';const x=+(d1.value||'').slice(8);hint.style.display=r=='month'&&x>28?'':'none'};
 ub.append(h('span',null,'يتكرر إلى يوم، إذا له نهاية'),un);rp.onchange=draw;
 // the last day and the weekdays move along with the first day
 d1.onchange=()=>{const n=d1.value;if(!n){d1.value=dn;return}const k=dNo(n)-dNo(dn);d2.value=day(k,d2.value||dn);wd=new Set([...wd].map(w=>((w+k)%7+7)%7));dn=n;draw()};draw();
 const read=()=>({title:a.value.trim(),date:d1.value,end:d2.value,from:all?'':f1.value,to:all?'':f2.value,place:pl.value.trim(),color:c,note:no.value,rep:rp.value,wd:rp.value=='week'?[...wd].sort():[],until:rp.value?un.value:''});
 const clean=o=>{const e={...o};if(!e.end||e.end<=e.date)delete e.end;for(const k of['from','to','place','note','rep','until'])if(!e[k])delete e[k];if(!e.wd||!e.wd.length)delete e.wd;if(!e.skip||!e.skip.length||!e.rep)delete e.skip;return e};
 const put=n=>{for(const k in ev)delete ev[k];Object.assign(ev,n)},done=()=>{save();render()};
 modal(nw?'موعد جديد':'تعديل الموعد',[a,h('div',{class:'g2'},fld('أول يوم',d1),fld('آخر يوم',d2)),h('div',{class:'evt'},h('span',null,'طول اليوم'),tg),tb,fld('المكان',pl),h('div',{class:'g2'},fld('التكرار',rp),ub),wb,hint,h('div',{class:'f'},h('span',null,'اللون'),colors(c,x=>c=x)),no],()=>{const n=read();if(!n.title)return false;
  if(n.end&&n.end<n.date){toast('آخر يوم لازم يكون بعد أول يوم.');return false}if(!all&&!n.from){toast('اختر وقت البداية، أو خله طول اليوم.');return false}if(n.rep=='week'&&!n.wd.length){toast('اختر يوم واحد على الأقل.');return false}
  const k=nw||!ev.rep?0:dNo(n.date)-dNo(occ),d0=nw||!ev.rep||!n.rep?n.date:isoN(dNo(ev.date)+k);if(n.until&&n.until<d0){toast('نهاية التكرار لازم تكون بعد أول موعد.');return false}
  if(nw){D.events.push(clean({id:uid(),...n}));toast('انضاف الموعد');return}
  const whole=()=>{const s=dNo(n.end||n.date)-dNo(n.date);put(clean({...ev,...n,date:d0,end:isoN(dNo(d0)+s),skip:(ev.skip||[]).map(x=>isoN(dNo(x)+k))}))};if(!ev.rep)return whole();
  const old=clean({...base}),nn=clean({...ev,...n,skip:ev.skip}),J=o=>JSON.stringify(Object.keys(o).sort().map(q=>[q,o[q]]));if(J(old)==J(nn))return;
  // a change to the repeating itself can only be for all of them
  if(['rep','until'].some(q=>(old[q]||'')!=(nn[q]||''))||String((old.wd||[]).length?old.wd:[pd(base.date).getDay()])!=String((nn.wd||[]).map(w=>((w-k)%7+7)%7).sort()))return whole();
  setTimeout(()=>evAsk('موعد يتكرر',[evDay(occ),'تعدّل هذا الموعد بس، أو السلسلة كلها؟'],'هذا الموعد بس','السلسلة كلها',()=>{(ev.skip=ev.skip||[]).push(occ);D.events.push(clean({...n,id:uid(),rep:'',wd:[],until:''}));done()},()=>{whole();done()},()=>editEv(ev,occ,n)),0)},
 nw?null:()=>{if(!ev.rep)return del('events',ev,'انتقل الموعد للمحذوفات');
  setTimeout(()=>evAsk('موعد يتكرر',[evDay(occ),'تحذف هذا الموعد بس، أو السلسلة كلها؟'],'هذا الموعد بس','السلسلة كلها',()=>{const s=JSON.stringify(ev.skip||[]);(ev.skip=ev.skip||[]).push(occ);done();toast('انحذف هذا الموعد',()=>{ev.skip=JSON.parse(s);if(!ev.skip.length)delete ev.skip;done()})},()=>del('events',ev,'انتقل الموعد للمحذوفات'),()=>editEv(ev,occ)),0)})}
