/* ---- reading a day and a time out of what is typed, for tasks and events: the page, Ctrl+K and the phone. qdate.hpp is the same thing, line by line, for the notch.
   Change both or neither: test/phrases.txt runs through the two of them and compares. HJT: the first day of every Hijri month, cut from hijri.h (Umm al-Qura) by bundle.py */
const qz=s=>nz(s.replace(/[\u064B-\u065F\u0670\u0640]/g,'')).replace(/[،,.؛؟?]+$/,''),qW=s=>new Set(s.split(' '));
const Q_WD=['الاحد sunday','الاثنين الاتنين monday','الثلاثاء الثلاثا الثلوث tuesday','الاربعاء الاربعا الربوع wednesday','الخميس thursday','الجمعه friday','السبت saturday'].map(qW),Q_TOM=qW('بكره بكرا باكر غدا tomorrow'),Q_TOD=qW('اليوم الليله today tonight'),Q_NX=qW('الجاي الجايه القادم القادمه المقبل'),
 Q_GM=['يناير january jan','فبراير february feb','مارس march mar','ابريل april apr','مايو may','يونيو يونيه june jun','يوليو يوليه july jul','اغسطس august aug','سبتمبر september sep sept','اكتوبر october oct','نوفمبر november nov','ديسمبر december dec'].map(qW),
 Q_HM=['محرم المحرم muharram','صفر safar','','','','','رجب rajab','شعبان shaaban shaban','رمضان ramadan','شوال shawwal','ذوالقعده ذيالقعده القعده','ذوالحجه ذيالحجه الحجه'].map(qW),Q_UN=qW('دقيقه دقايق دقائق ساعه ساعات ثانيه مره مرات صفحه صفحات'),
 Q_AM=qW('ص صباحا الصبح الصباح الفجر فجرا am'),Q_PM=qW('م مساء العصر عصرا المغرب العشاء العشا الليل ليلا الليله الظهر ظهرا pm tonight'),Q_PR=qW('يوم في بتاريخ تاريخ on');
const qDn=(y,m,d)=>Date.UTC(y,m-1,d)/864e5,qCv=n=>{const d=new Date(n*864e5);return[d.getUTCFullYear(),d.getUTCMonth()+1,d.getUTCDate()]},qML=(y,m)=>new Date(Date.UTC(y,m,0)).getUTCDate(),qOk=(y,m,d)=>m>=1&&m<=12&&d>=1&&d<=qML(y,m);
const qHs=(y,m)=>{const i=(y-HJT.y)*12+m-HJT.m;return i>=0&&i+1<HJT.d.length?[HJT.d[i],HJT.d[i+1]-HJT.d[i]]:null}; // first day and length of a Hijri month
const qHof=n=>{let i=HJT.d.findIndex(x=>x>n)-1;if(i<0)return null;const k=i+HJT.m-1;return[HJT.y+Math.floor(k/12),k%12+1,n-HJT.d[i]+1]};
const qNum=(z,a,b)=>{const m=/^(\d{1,3})(st|nd|rd|th)?$/.exec(z||'');return m&&+m[1]>=a&&+m[1]<=b?+m[1]:0};
function qG(today,y,m,d){if(y)return qOk(y,m,d)?qDn(y,m,d):null;const c=qCv(today)[0];for(let k=c;k<c+9;k++)if(qOk(k,m,d)&&qDn(k,m,d)>=today)return qDn(k,m,d);return null}
function qH(today,y,m,d){if(d<1||d>30||m<1||m>12)return null;if(y){const s=qHs(y,m);return s&&d<=s[1]?s[0]+d-1:null}const h=qHof(today);if(!h)return null;for(let k=h[0];k<h[0]+3;k++){const s=qHs(k,m);if(!s)return null;if(s[0]+Math.min(d,s[1])-1>=today)return d<=s[1]?s[0]+d-1:null}return null}
// z: the words, already through qz. today: the day's number since 1970. ev: an event, where 15/1 alone is a date
function qdate(z,today,ev){const n=z.length,drop=z.map(()=>false),Z=i=>z[i]||'',wd=((today+4)%7+7)%7,isWd=s=>Q_WD.findIndex(x=>x.has(s)),gm=s=>Q_GM.findIndex(x=>x.has(s))+1;let day=null,hij=null,night=false;
 const hm=i=>{const a=Z(i),b=Z(i+1);if(!a)return[0,0];const k=Q_HM.findIndex(x=>x.has(a))+1;if(k)return[k,1];if(a=='ربيع')return b=='الاول'?[3,2]:b=='الثاني'||b=='الاخر'?[4,2]:[0,0];if(a=='جمادي'||a=='جماد'||a=='جمادا')return b=='الاولي'||b=='الاول'?[5,2]:['الثانيه','الاخره','الثاني','الاخر'].includes(b)?[6,2]:[0,0];if(a=='ذو'||a=='ذي'||a=='ذا')return b=='القعده'?[11,2]:b=='الحجه'?[12,2]:[0,0];return[0,0]};
 const take=(a,b,wk)=>{for(let i=a;i<b;i++)drop[i]=true;for(let i=a-1;i>=0&&(Q_PR.has(z[i])||wk&&isWd(z[i])>=0);i--)drop[i]=true};
 // a written date
 for(let i=0;i<n&&day==null;i++){const s=z[i],p=Z(i-1);if(p=='الساعه'||p=='at')continue;let m;
  if(m=/^(\d{4})[\/-](\d{1,2})[\/-](\d{1,2})$/.exec(s)){if(+m[1]>=2000&&+m[1]<=2100)day=qG(today,+m[1],+m[2],+m[3]);if(day!=null)take(i,i+1,1);continue}
  if((m=/^(\d{1,2})\/(\d{1,2})(?:\/(\d{4}|\d{2}))?$/.exec(s))||(m=/^(\d{1,2})-(\d{1,2})-(\d{4})$/.exec(s))){const y=!m[3]?0:m[3].length==2?2000+ +m[3]:+m[3];if(!y&&!ev&&!['يوم','تاريخ','بتاريخ'].includes(p))continue;if(y>=1400&&y<=1500){day=qH(today,y,+m[2],+m[1]);if(day!=null)hij=[y,+m[2],+m[1]]}else if(!y||y>=2000&&y<=2100)day=qG(today,y,+m[2],+m[1]);if(day!=null)take(i,i+1+(hij&&Z(i+1)=='ه'?1:0),1);continue}
  const d=qNum(s,1,31);
  if(d){const g=gm(Z(i+1));if(g){const y=/^(20\d\d|2100)م?$/.exec(Z(i+2));day=qG(today,y?+y[1]:0,g,d);if(day!=null)take(i,i+2+(y?1:0),1);continue}
   const[k,l]=hm(i+1);if(k){let e=i+1+l;const y=/^(14\d\d|1500)ه?$/.exec(Z(e));day=qH(today,y?+y[1]:0,k,d);if(day!=null){hij=qHof(day);if(y)e++;if(Z(e)=='ه')e++;take(i,e,1)}continue}}
  const g=gm(s),e=g&&/^[a-z]/.test(s)&&(s!='may'||p=='on')?qNum(Z(i+1),1,31):0;if(e&&!gm(Z(i+2))){const y=/^(20\d\d|2100)$/.exec(Z(i+2));day=qG(today,y?+y[1]:0,g,e);if(day!=null)take(i,i+2+(y?1:0),1);continue}
  if((s=='يوم'||s=='بتاريخ')&&p!='كل'){const d1=qNum(Z(i+1),1,31);if(!d1||gm(Z(i+2))||hm(i+2)[0]||Q_UN.has(Z(i+2)))continue;let[y,mo]=qCv(today);for(let k=0;k<14&&day==null;k++){if(qOk(y,mo,d1)&&qDn(y,mo,d1)>=today)day=qDn(y,mo,d1);if(++mo>12){mo=1;y++}}if(day!=null)take(i,i+2,1)}}
 // a word for a day
 for(let i=0;i<n&&day==null;i++){const s=z[i],p=Z(i-1),b=Z(i+1);let o=-1,e=i+1,a=i;
  if(s=='بعد'){if(Q_TOM.has(b)||b=='غد'||b=='يومين')o=2;else if(b=='اسبوع')o=7;else if(b=='اسبوعين')o=14;if(o>=0)e=i+2;else{const k=qNum(b,1,999),u=Z(i+2);if(k&&(u=='يوم'||u=='ايام'))o=k;else if(k&&(u=='اسبوع'||u=='اسابيع'))o=k*7;if(o>=0)e=i+3}}
  else if(s=='in'){const k=qNum(b,1,999)||(b=='a'?1:0),u=Z(i+2);if(k&&(u=='day'||u=='days'))o=k;else if(k&&(u=='week'||u=='weeks'))o=k*7;if(o>=0)e=i+3}
  else if(Q_TOM.has(s)&&!(s=='باكر'&&(p=='صباح'||p=='الصباح')))o=1;else if(s=='غد'&&p=='يوم'){o=1;a=i-1}
  else if(Q_TOD.has(s)){o=0;night=s=='الليله'||s=='tonight'}
  else{const k=isWd(s);if(k>=0){o=(k-wd+7)%7||7;if(Q_NX.has(b))e=i+2;if(p=='next')drop[i-1]=true;else for(let j=i-1;j>=0&&['يوم','on','في'].includes(z[j]);j--)drop[j]=true}}
  if(o>=0){day=today+o;for(let j=a;j<e;j++)drop[j]=true}}
 // the time
 let time='';for(let i=0;i<n&&!time;i++){if(drop[i])continue;const m=/^(\d{1,2})(?::(\d\d))?([a-z\u0600-\u06ff]*)$/.exec(z[i]);if(!m||+m[1]>23||m[2]&&+m[2]>59)continue;let H=+m[1];const kw=['الساعه','at'].includes(Z(i-1)),ap=m[3]||Z(i+1),am=Q_AM.has(ap),pm=Q_PM.has(ap);if(m[3]&&!am&&!pm)continue;if(!(kw||m[2]||am||pm||day!=null&&i==n-1&&H>0&&H<=12))continue;
  drop[i]=true;if(kw)drop[i-1]=true;if(!m[3]&&(am||pm))drop[i+1]=true;if(pm){if(H<12&&!((ap=='الظهر'||ap=='ظهرا')&&H>9))H+=12}else if(am){if(H==12)H=0}else if(H>0&&(H<7||night&&H<12))H+=12;time=pad(H)+':'+(m[2]||'00')}
 let pr=0;z.forEach((x,i)=>{if(['عاجل','!عاجل','urgent'].includes(x))pr=2,drop[i]=true;else if(['!مهم','مهم!'].includes(x))pr=1,drop[i]=true});return{day,hij,drop,time,pr}}
const HMN=EN_=>EN_?['Muharram','Safar','Rabi I','Rabi II','Jumada I','Jumada II','Rajab','Shaaban','Ramadan','Shawwal','Dhu al-Qadah','Dhu al-Hijjah']:['محرم','صفر','ربيع الأول','ربيع الآخر','جمادى الأولى','جمادى الآخرة','رجب','شعبان','رمضان','شوال','ذو القعدة','ذو الحجة'];
// the line before Enter: the day in full unless it is today or tomorrow, both calendars when it was written in Hijri
function qSay(d,t,hj){const n=d?dif(d):0,y=d&&d.slice(0,4)!=iso().slice(0,4),full=()=>fd(d,{weekday:'long'})+' '+fd(d,{day:'numeric',month:'long'})+(y?' '+d.slice(0,4):'');return(hj?hj[2]+' '+HMN(EN)[hj[1]-1]+CM()+full():n==0?tr('اليوم'):n==1?tr('بكرة'):full())+(t?(hj||n>1||n<0?CM():' ')+tm(t):'')}
