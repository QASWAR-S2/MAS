/* MAS sync, the part without a network: keys, sealing, and merging. The same file runs in the page, in the service worker and in the tests.
   Wire formats are the ones share.cpp uses. PROTOCOL.md explains every rule here; vectors.json checks the C++ side against it. */
(function(G){'use strict';
const S=G.crypto.subtle,te=new TextEncoder,td=new TextDecoder,EMP=new Uint8Array;
const bytes=x=>typeof x=='string'?te.encode(x):x instanceof Uint8Array?x:new Uint8Array(x);
const cat=(...a)=>{a=a.map(bytes);const r=new Uint8Array(a.reduce((n,x)=>n+x.length,0));let i=0;for(const x of a){r.set(x,i);i+=x.length}return r};
// the browser's own base64 where it has one: ten times faster, and it is most of the work when a lot is read
const FB=typeof Uint8Array.fromBase64=='function',TB=typeof EMP.toBase64=='function';
const b64=b=>{b=bytes(b);if(TB)return b.toBase64({alphabet:'base64url',omitPadding:true});let s='';for(let i=0;i<b.length;i+=8192)s+=String.fromCharCode.apply(null,b.subarray(i,i+8192));return btoa(s).replace(/\+/g,'-').replace(/\//g,'_').replace(/=+$/,'')};
const un=s=>{try{return FB?(s=String(s),Uint8Array.fromBase64(s,/[+/]/.test(s)?undefined:{alphabet:'base64url'})):Uint8Array.from(atob(String(s).replace(/-/g,'+').replace(/_/g,'/')),c=>c.charCodeAt(0))}catch{return EMP}};
const hx=b=>[...b].map(x=>x.toString(16).padStart(2,'0')).join(''),rnd=n=>G.crypto.getRandomValues(new Uint8Array(n));
const sha=async(...a)=>new Uint8Array(await S.digest('SHA-256',cat(...a)));
const id32=async(tag,s)=>hx(await sha(tag,s)).slice(0,32);
const aes=(k,u)=>S.importKey('raw',k,'AES-GCM',false,[u]);
// sealed form: 12 bytes iv, text, 16 bytes tag, in base64url
async function seal(key,aad,text,iv=rnd(12)){return b64(cat(iv,new Uint8Array(await S.encrypt({name:'AES-GCM',iv,additionalData:te.encode(aad)},await aes(key,'encrypt'),bytes(text)))))}
async function open(key,aad,s){const b=un(s);if(b.length<28||key.length!=32)return null;try{return new Uint8Array(await S.decrypt({name:'AES-GCM',iv:b.subarray(0,12),additionalData:te.encode(aad)},await aes(key,'decrypt'),b.subarray(12)))}catch{return null}}
const openJ=async(k,a,s)=>{const b=await open(k,a,s);if(!b)return null;try{return JSON.parse(td.decode(b))}catch{return null}};
/* a key is X, Y and d (96 bytes) in base64url, as Windows keeps it; its public name is X and Y */
const EC={sig:{name:'ECDSA',namedCurve:'P-256'},dh:{name:'ECDH',namedCurve:'P-256'}};
async function genKey(t){const k=await S.generateKey(EC[t],true,t=='sig'?['sign','verify']:['deriveBits']),j=await S.exportKey('jwk',k.privateKey);return b64(cat(un(j.x),un(j.y),un(j.d)))}
const pubOf=k=>b64(un(k).subarray(0,64));
const priv=(t,k)=>{const b=un(k);return S.importKey('jwk',{kty:'EC',crv:'P-256',x:b64(b.subarray(0,32)),y:b64(b.subarray(32,64)),d:b64(b.subarray(64))},EC[t],false,t=='sig'?['sign']:['deriveBits'])};
const agree=async(k,peer)=>{const p=un(peer);if(p.length!=64)return null;try{return sha(new Uint8Array(await S.deriveBits({name:'ECDH',public:await S.importKey('raw',cat(new Uint8Array([4]),p),EC.dh,false,[])},await priv('dh',k),256)))}catch{return null}};
const sign=async(k,s)=>b64(new Uint8Array(await S.sign({name:'ECDSA',hash:'SHA-256'},await priv('sig',k),bytes(s))));
const idOf=async(pub,dh)=>hx(await sha(pub+'.'+dh)).slice(0,32);
async function ident(){const sig=await genKey('sig'),dh=await genKey('dh');return{sig,dh,pub:pubOf(sig),dpub:pubOf(dh),id:await idOf(pubOf(sig),pubOf(dh))}}
async function fromKeys(sig,dh){return{sig,dh,pub:pubOf(sig),dpub:pubOf(dh),id:await idOf(pubOf(sig),pubOf(dh))}}
// for one reader only: the sender's public key, a dot, then the text sealed with what both keys agree on
const sealTo=async(me,peer,tag,aad,text)=>{const z=await agree(me.dh,peer);return z?me.dpub+'.'+await seal(await sha(tag,z),aad,text):''};
const openFrom=async(dh,tag,aad,w)=>{const i=String(w).indexOf('.');if(i<0)return null;const z=await agree(dh,w.slice(0,i));return z?open(await sha(tag,z),aad,w.slice(i+1)):null};
const wrap=(me,peer,box,e,K)=>sealTo(me,peer,'mas-wrap',box+'|'+e,K);
const unwrap=async(dh,w,box,e)=>{const k=await openFrom(dh,'mas-wrap',box+'|'+e,w);return k&&k.length==32?k:null};
const itemKey=async(K1,t,id)=>hx(await sha('mas-item',K1,t+':'+id)).slice(0,32);
const codeNum=async(s,who)=>{const h=await sha('mas-num',s,who),v=((h[0]<<24|h[1]<<16|h[2]<<8|h[3])>>>0)%1000000;return String(Math.floor(v/1000)).padStart(3,'0')+' '+String(v%1000).padStart(3,'0')};
/* recovery code: 130 random bits as 26 letters and digits without I, L, O, U, then one check letter. Reading is forgiving */
const A32='0123456789ABCDEFGHJKMNPQRSTVWXYZ';
const recNorm=s=>String(s).toUpperCase().replace(/[٠-٩]/g,c=>c.charCodeAt(0)-1632).replace(/[^0-9A-Z]/g,'').replace(/O/g,'0').replace(/[IL]/g,'1');
const recSum=s=>{let n=0;for(const c of s)n=(n*32+A32.indexOf(c))%31;return A32[n]};
const recNew=()=>{const s=[...rnd(26)].map(x=>A32[x&31]).join(''),c=s+recSum(s);return c.replace(/(.{4})(?=.)/g,'$1-').replace(/-(.{1,3})$/,'-$1')};
const recOk=s=>{s=recNorm(s);return s.length==27&&[...s].every(c=>A32.includes(c))&&recSum(s.slice(0,26))==s[26]?s.slice(0,26):''};

/* ---- MAS items <-> flat fields */
const eq=(a,b)=>{if(a===b)return true;if(a==null||b==null)return a==b;if(typeof a!='object'||typeof b!='object'||Array.isArray(a)!=Array.isArray(b))return false;if(Array.isArray(a))return a.length==b.length&&a.every((x,i)=>eq(x,b[i]));const k=Object.keys(a).filter(x=>a[x]!==undefined),l=Object.keys(b).filter(x=>b[x]!==undefined);return k.length==l.length&&k.every(x=>eq(a[x],b[x]))};
const copy=x=>x===undefined?null:JSON.parse(JSON.stringify(x));
// type letter -> list in the data file, lists inside an item that merge entry by entry, and what a new one starts with
const T={t:['tasks',['att','out'],{status:'todo'}],p:['projects',['milestones','att','out'],{status:'active',milestones:[]}],o:['goals',[],{}],h:['habits',[],{log:{}}],g:['pages',['blocks'],{blocks:[]}],e:['events',[],{}],l:['terms',['subs','hol'],{subs:[],hol:[]}],x:['trash',[],{}]},ORD='poghlext';
// what stays the person's own about something that is also in a shared project; the rest travels in the project's box
const OWN={t:['project','today','habit','spent','wk','mv','fk'],p:['goal','log','spent'],g:['fav','open']};
// settings that follow the person. Everything not named here belongs to one device
const SET=['city','noCity','padj','weekStart','h24','focusMin','rounds','fmode','xpOn','sections','quotes','cals','calMin','dhikr.list'],START=['lang','theme','accent','ui'];
const cnt=(t,k,o)=>t=='t'&&k=='spent'||t=='h'&&(o.type=='num'||o.type=='time'); // amounts that add up over devices
function flat(t,o,own){const F={},L=T[t]?T[t][1]:[];for(const k in o){const v=o[k];if(k=='id'||k[0]=='_'||k=='sh'||v==null||own&&!OWN[t].includes(k))continue;
  if(L.includes(k)&&Array.isArray(v)&&v.every(x=>x&&typeof x=='object'&&typeof x.id=='string'&&x.id)){const ids=[];for(const x of v)if(!ids.includes(x.id)){F[k+'/'+x.id]=x;ids.push(x.id)}F[k+'#']=ids}
  else if(t=='h'&&k=='log'&&typeof v=='object'){for(const d in v)if(v[d]!=null&&v[d]!==0)F[(cnt(t,'log',o)?'@':'')+'log:'+d]=v[d]}
  else if(typeof v=='number'&&cnt(t,k,o)&&t=='t'){if(v)F['@'+k]=v}else F[k]=v}
 return F}
const focKey=l=>['s',l.date||'',l.at||'',l.min||0,l.task||'',l.habit||''].join('|');
const get=(o,p)=>p.split('.').reduce((x,k)=>x==null?x:x[k],o);
const put=(o,p,v)=>{const a=p.split('.'),l=a.pop();for(const k of a)o=o[k]=o[k]&&typeof o[k]=='object'?o[k]:{};if(v==null)delete o[l];else o[l]=v};

/* ---- one record: v the mailbox version, f {field:[value,time,device]}, n {field: time before my unsent change}, d has news, m it is in the data here */
const newer=(a,b)=>!b||a[1]>b[1]||a[1]==b[1]&&a[2]>b[2];
const dead=r=>{const x=r.f._del;if(!x)return false;for(const k in r.f)if(k!='_del'&&newer(r.f[k],x))return false;return true};
const touch=(r,k,v,c)=>{const o=r.f[k],x=r.f._del;if(!(k in r.n))r.n[k]=o?o[1]:0;r.f[k]=[copy(v),c.base?1:Math.max(c.now,o?o[1]+1:0,x?x[1]+1:0),c.dev];r.d=1};
const SHR=/^(spent|log:[^@]*)@/,mineK=(t,k)=>OWN[t].includes(/^[^/#:]*/.exec(k)[0]),only=(t,own,V)=>{if(own)for(const k in V)if(!mineK(t,k))delete V[k];return V};
// the values as MAS sees them: a plain field, or the devices' shares of an amount added up
function vals(r,any){const V={},s={};if(!any&&dead(r))return V;for(const k in r.f){if(k[0]=='_')continue;const v=r.f[k][0],i=SHR.test(k)?k.indexOf('@'):0;if(v==null)continue;if(i>0){const b=k.slice(0,i);s[b]=(s[b]||0)+v}else V[k]=v}for(const k in s)if(!(k in V)&&s[k])V[k]=s[k];return V}
// what changed here since the last look becomes stamped fields
function scan(r,F,c,t,own){const V=only(t,own,vals(r)),was=dead(r);const amount=(b,to)=>{let o=0;for(const k in r.f)if(k.startsWith(b+'@')&&k!=b+'@'+c.dev)o+=r.f[k][0]||0;if(r.f[b]&&r.f[b][0]!=null)touch(r,b,null,c);touch(r,b+'@'+c.dev,to-o,c)};
 for(const q in F){const am=q[0]=='@',k=am?q.slice(1):q;if(!was&&k in V&&eq(V[k],F[q]))continue;if(am)amount(k,F[q]);else touch(r,k,F[q],c)}
 const W=was?only(t,own,vals(r,1)):V;if(!was||Object.keys(F).length)for(const k in W)if(!(k in F)&&!('@'+k in F)){if(r.f[k]&&r.f[k][0]!=null)touch(r,k,null,c);else amount(k,0)}
 if(was&&!Object.keys(F).length)touch(r,'_new',1,c)}
function kill(r,c){let t=0;for(const k in r.f)t=Math.max(t,r.f[k][1]);const o=r.f._del;if(!('_del'in r.n))r.n._del=o?o[1]:0;r.f._del=[1,Math.max(c.now,t+1),c.dev];r.d=1;trim(r)}
// a deleted item keeps its fields, so an edit from a device that was away can bring it back whole; a very big one keeps only the mark
const trim=r=>{if(r.f._del&&JSON.stringify(r.f).length>8000&&dead(r)){r.f={_del:r.f._del};for(const k in r.n)if(k!='_del')delete r.n[k]}};
// lays an arriving record over ours. Order, repeats and gaps do not matter: the newest stamp of each field wins
function merge(r,f){let ahead=false;for(const k in f){const x=f[k];if(!Array.isArray(x)||x.length!=3||!Number.isFinite(x[1])||typeof x[2]!='string'||k=='__proto__')continue;if(newer(x,r.f[k])){r.f[k]=x;delete r.n[k]}else if(newer(r.f[k],x))ahead=true}
 trim(r);for(const k in r.n)if(!(k in r.f))delete r.n[k];if(!ahead)for(const k in r.f)if(!(k in f)){ahead=true;break}r.d=ahead?1:0;return ahead}
// the clock was found to be wrong: my unsent changes move with it, never to before what they replaced
function shift(r,by){for(const k in r.n)if(r.f[k]&&r.f[k][1]!=1)r.f[k][1]=Math.max(r.f[k][1]+by,r.n[k]+1)}

/* ---- putting values into MAS's own objects, in place, because an open editor may hold them */
function setField(t,o,k,v){const nil=v==null;let i;
 if(t=='h'&&k.startsWith('log:')){o.log=o.log||{};if(nil)delete o.log[k.slice(4)];else o.log[k.slice(4)]=v;return}
 if((i=k.indexOf('/'))>0&&T[t]&&T[t][1].includes(k.slice(0,i))){const a=k.slice(0,i),d=k.slice(i+1),l=o[a]=Array.isArray(o[a])?o[a]:[],n=l.findIndex(x=>x.id==d);if(n<0){if(!nil)l.push(copy(v))}else if(nil)l.splice(n,1);else{const x=l[n],c=copy(v);for(const q in x)if(!(q in c))delete x[q];Object.assign(x,c)}return}
 if(k.endsWith('#')){const a=k.slice(0,-1);if(nil){if(Array.isArray(o[a])&&!o[a].length&&!(a in(T[t][2]||{})))delete o[a];return}const l=o[a]=Array.isArray(o[a])?o[a]:[],r=[...l],n=[];for(const d of v){const j=r.findIndex(x=>x.id==d);if(j>=0)n.push(...r.splice(j,1))}l.splice(0,l.length,...n,...r);return}
 if(nil)delete o[k];else o[k]=copy(v)}
// a whole item from its values, as lay() in sync.js makes a new one
const make=(t,id,V)=>{const x={id,...copy(T[t][2])},l=[];for(const k in V)if(/[/#:]/.test(k))l.push([k,V[k]]);else x[k]=V[k];for(const[k,v]of l.sort((a,b)=>late(a[0])-late(b[0])))setField(t,x,k,v);return x};
// how long until something starts, or since it did, as a reminder says it. k: 't' a task and 'l' a lecture (feminine in Arabic), 'e' an event. The same as whenTx() in when.hpp, word for word
const spanTx=(m,en)=>{const h=Math.floor(m/60);m%=60;if(en)return[h&&h+(h==1?' hour':' hours'),(m||!h)&&m+' min'].filter(Boolean).join(' ');return[h&&(h==1?'ساعة':h==2?'ساعتين':h+(h<11?' ساعات':' ساعة')),m&&(m==1?'دقيقة':m==2?'دقيقتين':m+(m<11?' دقايق':' دقيقة'))].filter(Boolean).join(' و')};
const whenTx=(k,m,en)=>{const f=k!='e';if(m>0)return en?'Starts in '+spanTx(m,1):(f?'تبدأ بعد ':'يبدأ بعد ')+spanTx(m);if(m>-2)return en?'Started just now':f?'بدأت الحين':'بدأ الحين';return en?'Started '+spanTx(-m,1)+' ago':(f?'بدأت قبل ':'بدأ قبل ')+spanTx(-m)};
const minTo=(s,n)=>s>n?Math.round((s-n)/6e4):-Math.floor((n-s)/6e4)||0;
const late=k=>k.endsWith('#')?1:0;
function diff(A,B){const l=[];for(const k in A)if(!(k in B))l.push([k,null]);for(const k in B)if(!(k in A)||!eq(A[k],B[k]))l.push([k,B[k]]);return l.sort((a,b)=>late(a[0])-late(b[0]))}
G.MasCore={te,td,bytes,cat,b64,un,hx,rnd,sha,id32,seal,open,openJ,genKey,pubOf,sign,agree,idOf,ident,fromKeys,sealTo,openFrom,wrap,unwrap,itemKey,codeNum,recNew,recOk,recNorm,eq,copy,T,ORD,OWN,SET,START,flat,focKey,get,put,newer,dead,vals,scan,kill,merge,shift,setField,make,diff,touch,only,whenTx,minTo};
})(typeof self!='undefined'?self:globalThis);
