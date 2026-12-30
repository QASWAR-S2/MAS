/* Keeps the data and the sync state together in the browser. One transaction holds both, so neither can be newer than the other */
(function(G){'use strict';
const db=()=>new Promise((ok,no)=>{const q=indexedDB.open('mas',1);q.onupgradeneeded=()=>q.result.createObjectStore('kv');q.onsuccess=()=>ok(q.result);q.onerror=()=>no(q.error)});
const run=async(m,f)=>{const d=await db();try{return await new Promise((ok,no)=>{const t=d.transaction('kv',m),s=t.objectStore('kv');let r;t.oncomplete=()=>ok(r&&r.result);t.onerror=t.onabort=()=>no(t.error);r=f(s)})}finally{d.close()}};
G.MasStore=sync=>({async load(){const x=await run('readonly',s=>s.get('main'));if(G.navigator&&navigator.storage&&navigator.storage.persist)navigator.storage.persist().catch(()=>{});return x||null},
 async save(x){const w=sync&&sync()&&sync().st&&sync().forWorker()||null;await run('readwrite',s=>{s.put(w,'sw');return s.put(x,'main')})},
 async before(x){await run('readwrite',s=>s.put({at:Date.now(),D:x},'before'))}, // the copy kept from before the first pairing
 async restore(){return run('readonly',s=>s.get('before'))},
 // files of shared projects that this device sent or opened. Apart from the data, so opening MAS never loads them
 files:{keys:async()=>(await run('readonly',s=>s.getAllKeys(IDBKeyRange.bound('f/','f0'))))?.map(k=>k.slice(2))||[],get:id=>run('readonly',s=>s.get('f/'+id)),put:(id,x)=>run('readwrite',s=>s.put(x,'f/'+id)),del:id=>run('readwrite',s=>s.delete('f/'+id))},async wipe(){await run('readwrite',s=>s.clear())}});
// two open tabs must not both sync: the first one does, the next takes over when it closes
G.masLead=f=>G.navigator&&navigator.locks?navigator.locks.request('mas-sync',async()=>{await f();return new Promise(()=>{})}):f();
})(self);
