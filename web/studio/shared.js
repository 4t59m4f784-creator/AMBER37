// SPDX-License-Identifier: GPL-3.0-only
'use strict'
const query=new URLSearchParams(location.search)
const lang=['pt','en','es'].includes(query.get('lang'))?query.get('lang'):'pt'
const tr=(pt,en,es)=>({pt,en,es})[lang]
document.documentElement.lang=tr('pt-BR','en','es')
const $=id=>document.getElementById(id)
function el(tag,text,cls){
 const e=document.createElement(tag)
 if(text!=null)e.textContent=text
 if(cls)e.className=cls
 return e
}
const home=tr('index','en','es')+'.html'
const tool=name=>'../'+name+'/index.html?lang='+lang
const bytes=s=>Uint8Array.from(atob(s),c=>c.charCodeAt(0))
const encoded=a=>btoa(String.fromCharCode(...a))
const clone=x=>JSON.parse(JSON.stringify(x))
const transport=wire()
const {hash}=transport
const binary=bytes(amberWasm)
const engine=new WebAssembly.Instance(new WebAssembly.Module(binary)).exports
engine._initialize?.()
engine.init()
const str=p=>{const b=new Uint8Array(engine.memory.buffer);return new TextDecoder().decode(b.subarray(p,b.indexOf(0,p)))}
const schema={init:{v:{130:48,131:38,132:64,133:3,134:51,135:70,136:57,137:64,138:57,139:18,140:38,141:0,142:0,143:64,144:36,145:28,146:0,147:0,148:0,149:0,150:120}},kind:[],max:[],names:[],choices:{}}
for(let i=0;i<engine.count();i++){
 schema.max[i]=engine.limit(i)
 schema.kind[i]=engine.kind(i)
 schema.names[i]=str(engine.label(i))
 if(schema.kind[i]===2)schema.choices[i]=Array.from({length:schema.max[i]+1},(_,n)=>str(engine.choice(i,n)))
}
const {label,decode,encode,short}=amberCodec(schema)
const rawBank=bytes(amberFactory)
const factory=Array.from({length:128},(_,i)=>Array.from(rawBank.slice(452*Math.min(i,64),452*(Math.min(i,64)+1))))
const patch=raw=>decode(Uint8Array.from(raw))
const nameOf=raw=>raw?String.fromCharCode(...raw.slice(250,266)).split('\0')[0].trimEnd():tr('Vazio','Empty','Vacío')
const invalid=()=>Error(tr('Arquivo ou timbre inválido.','Invalid file or preset.','Archivo o sonido no válido.'))
function checked(row){
 if(!row)throw invalid()
 if(!row.raw&&row.patch){
  const p=row.patch
  if(!Array.isArray(p.seq)||p.seq.length>64||p.seq.some(a=>!Array.isArray(a)||a.length!==5)||!short(p.name))throw invalid()
  return [...encode(p)]
 }
 const a=row.raw
 if(!Array.isArray(a)||a.length!==452||a.some(x=>!Number.isInteger(x)||x<0||x>255)||hash(a)!==row.crc32||a[266]||a[249]&56||a.slice(250,266).some(x=>x&&(x<32||x>126)))throw invalid()
 encode(patch(a))
 return a.slice()
}
function record(raw,i){
 return raw?{slot:label(i),raw,crc32:hash(raw),patch:patch(raw)}:{slot:label(i),empty:true}
}
function download(file,data){
 const a=el('a')
 a.href=URL.createObjectURL(new Blob([JSON.stringify(data)],{type:'application/json'}))
 a.download=file+'.json';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),5000)
}
function saveOne(raw,i){
 download(label(i)+'-'+nameOf(raw).replace(/[^A-Za-z0-9_-]/g,'_')+'.amber',{format:'amber37-web-1',engine:'R86',...record(raw,i)})
}
async function parseFile(f){
 if(!f||f.size>8000000)throw invalid()
 try{return JSON.parse(await f.text())}catch{throw invalid()}
}
function handoff(raw,i,target){
 const u=new URL(tool(target),location.href)
 u.searchParams.set('slot',i)
 u.hash='patch='+encoded(raw)+'&crc='+hash(raw)
 location.href=u.href
}
function incoming(){
 const match=location.hash.match(/^#patch=([A-Za-z0-9+/=]{604})&crc=([0-9a-f]{8})$/)
 if(!location.hash.startsWith('#patch='))return
 try{
  if(match)return checked({raw:[...bytes(match[1])],crc32:match[2]})
 }catch{}
 queueMicrotask(()=>say(invalid().message))
}
const startSlot=Math.min(127,Math.max(0,parseInt(query.get('slot'),10)||0))
const playTitle=tr('Toque o Amber 37','Play Amber 37','Toca Amber 37')
const isSim=document.body.dataset.page==='simulator'
function shell(){
 document.title='Amber 37 · '+(isSim?tr('Simulador','Simulator','Simulador'):'Librarian')
 $('top').innerHTML='<a href="../'+home+'"><img src="../assets/amber37.svg" alt="Amber 37"></a><nav><a class="switch" href="'+tool(isSim?'librarian':'simulator')+'">'+(isSim?'Librarian':playTitle)+' ↗</a><span id="langs"></span></nav>'
 for(const l of ['pt','en','es']){
  const a=el('a',l.toUpperCase()),u=new URL(location.href)
  u.hash='';u.searchParams.set('lang',l);a.href=u.href
  if(l===lang)a.setAttribute('aria-current','page')
  $('langs').append(a)
 }
 $('foot').innerHTML='<a href="../'+home+'">← Amber 37</a><a href="'+tool('manual')+'">Manual</a><a href="../credits/'+home+'">'+tr('Créditos e licenças','Credits and licenses','Créditos y licencias')+'</a>'
}
shell()
const say=s=>$('msg').textContent=s
const confirmAction=message=>new Promise(resolve=>{
 const d=$('confirm')
 $('question').textContent=message
 $('cancel').textContent=tr('Cancelar','Cancel','Cancelar')
 $('accept').textContent=tr('Confirmar','Confirm','Confirmar')
 d.returnValue='cancel'
 d.onclose=()=>resolve(d.returnValue==='yes')
 d.showModal()
})
