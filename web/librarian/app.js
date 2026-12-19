// SPDX-License-Identifier: GPL-3.0-only
'use strict'
const buttons={
 connect:tr('Conectar via USB','Connect via USB','Conectar por USB'),
 read:tr('Ler 128','Read 128','Leer 128'),
 live:tr('Capturar edição','Capture edit','Capturar edición'),
 send:tr('Enviar alterações','Send changes','Enviar cambios'),
 import:tr('Importar','Import','Importar'),
 export:tr('Exportar 128','Export 128','Exportar 128'),
 restore:tr('Restaurar A–D','Restore A–D','Restaurar A–D'),
 undo:tr('Desfazer','Undo','Deshacer'),
 rename:tr('Renomear','Rename','Renombrar'),
 one:tr('Exportar timbre','Export preset','Exportar sonido'),
 copy:tr('Copiar','Copy','Copiar'),
 swap:tr('Trocar','Swap','Intercambiar'),
 fetch:tr('Ler posição','Read slot','Leer posición'),
 write:tr('Enviar posição','Send slot','Enviar posición'),
 init:tr('Preparar INIT','Prepare INIT','Preparar INIT'),
 wheel:tr('Conferir roda','Check wheel','Verificar rueda'),
 play:tr('Tocar no simulador','Play in simulator','Tocar en el simulador')+' ↗'
}
function btn(id,cls=''){return '<button id="'+id+'" class="'+cls+'">'+(buttons[id]||'')+'</button>'}
const local=tr('Lista local','Local list','Lista local')
const stored=tr('No instrumento','On device','En el instrumento')
const bankText=tr('Banco','Bank','Banco')
$('app').innerHTML='<div class="title"><div><div class="cap">Amber 37 / Beta 1</div><h1>Librarian</h1></div><div class="row"><span class="connection" id="connection"></span>'+btn('connect','primary')+'</div></div>'+
 '<p class="intro">'+tr('Ao conectar, a Librarian lê as 128 posições do instrumento. Sem conexão, explore os 64 timbres de fábrica e 64 posições INIT. O asterisco indica uma alteração local.','Connecting reads all 128 slots from the instrument. Offline, explore 64 factory presets and 64 INIT slots. An asterisk marks a local change.','Al conectar, Librarian lee las 128 posiciones del instrumento. Sin conexión, explora 64 sonidos de fábrica y 64 posiciones INIT. El asterisco indica un cambio local.')+'</p>'+
 '<div id="views" class="row" hidden><button id="saved">'+stored+'</button><button id="draft">'+local+'</button></div><div class="bar row">'+btn('import')+'<input type="file" accept=".json" hidden id="file">'+btn('group')+btn('export')+btn('restore')+btn('undo')+'</div>'+
 '<div class="row info"><p role="status" id="msg"></p><strong id="count"></strong></div>'+
 '<section class="layout"><div class="list"><nav id="banks" aria-label="'+bankText+'"></nav><div id="slots"></div></div>'+
 '<aside><div id="screen"><span id="where"></span><h2 id="current"></h2><small id="meta"></small><div id="comparison"></div></div>'+btn('play','hot')+
 '<label for="renameTo">'+tr('Nome','Name','Nombre')+' · 16 ASCII</label><div class="row"><input id="renameTo" maxlength="16">'+btn('rename')+'</div>'+
 '<label for="dest">'+tr('Destino','Destination','Destino')+'</label><div class="row"><select id="dest"></select>'+btn('copy')+btn('swap')+'</div>'+
 '<div class="row bottom">'+btn('one')+btn('init')+'</div></aside></section>'+
 '<section class="hardware"><h2>USB MIDI · SMK-37 / FM-1</h2><p>'+tr('Conecte o FM-1 ou o SMK em modo synth por USB e leia as 128 posições antes de organizar os sons do instrumento. Exporte uma cópia de segurança. Os favoritos são independentes e ficam intactos.','Connect your FM-1 or your SMK in synth mode via USB and read all 128 slots before organizing the sounds on your instrument. Export a backup. Favorites are independent and remain untouched.','Conecta el FM-1 o el SMK en modo synth por USB y lee las 128 posiciones antes de organizar los sonidos del instrumento. Exporta una copia de seguridad. Los favoritos son independientes y quedan intactos.')+'</p>'+
 '<div class="row">'+btn('read')+btn('fetch')+btn('live')+btn('wheel')+btn('write')+btn('send','primary')+'</div><p id="usbInfo" aria-live="polite"></p>'+
 '<small>'+tr('Chrome ou Edge em HTTPS ou localhost. Use a F19 no FM-1 ou a R86 no SMK-37 Pro ou Elite. SMK-37 Elite experimental, sem teste físico.','Use Chrome or Edge over HTTPS or localhost. Use F19 on FM-1 or R86 on SMK-37 Pro or Elite. SMK-37 Elite is experimental and has not been tested on hardware.','Usa Chrome o Edge por HTTPS o localhost. Usa F19 en el FM-1 o R86 en el SMK-37 Pro o Elite. SMK-37 Elite experimental, sin prueba física.')+'</small></section>'
let pos=startSlot,bank=clone(factory),dirty=new Set(),busy=false,link,access,token=0
let fromDevice=false
const snapshot=[]
const visible=()=>fromDevice?snapshot:bank
function remember(i,a){snapshot[i]=a;known.set(i,signature(a))}
const known=new Map(),undo=[],storage='amber37.beta1.library'
const signature=a=>a?hash(a):'empty'
const all=Array.from({length:128},(_,i)=>i)
function checkpoint(){
 undo.push({bank:bank.slice(),dirty:new Set(dirty),pos})
 if(undo.length>16)undo.shift()
}
function stage(i,a){
 bank[i]=a
 if(!a||known.get(i)===signature(a))dirty.delete(i)
 else dirty.add(i)
}
function persist(){
 try{sessionStorage.setItem(storage,JSON.stringify({slots:bank.map((a,i)=>a?{raw:a,crc32:hash(a)}:null),pos,changed:[...dirty]}))}
 catch{say(tr('Exporte antes de sair desta página.','Export before leaving this page.','Exporta antes de salir de esta página.'))}
}
try{
 const session=JSON.parse(sessionStorage.getItem(storage))
 if(session&&session.slots.length===128&&all.includes(session.pos)&&session.changed.every(i=>all.includes(i))){
  bank=session.slots.map(r=>r?checked(r):null);pos=session.pos;dirty=new Set(session.changed)
 }
}catch{}
const showUSB=s=>{$('usbInfo').textContent=s;say(s)}
function redraw(){
 if(!link||!dirty.size)fromDevice=false
 const rows=visible(),b=pos>>4,raw=rows[pos],p=raw&&patch(raw)
 $('banks').replaceChildren();$('slots').replaceChildren()
 for(let j=0;j<8;j++){
  const a=el('button','ABCDEFGH'[j])
  a.setAttribute('aria-pressed',j===b)
  a.setAttribute('aria-label',bankText+' '+a.textContent)
  a.onclick=()=>{pos=16*j;redraw();$('banks').children[j].focus({preventScroll:true})}
  $('banks').append(a)
 }
 for(let i=b*16;i<b*16+16;i++){
  const item=el('button'),a=rows[i],fav=link?-1:amberPads.indexOf(i)
  item.setAttribute('aria-pressed',i===pos)
  item.append(el('span',label(i)),el('b',nameOf(a)),el('small',!fromDevice&&dirty.has(i)?'*':fav>=0&&signature(a)===signature(factory[i])?'★ '+(fav+1):''))
  item.onclick=()=>{pos=i;redraw();$('slots').children[i%16].focus({preventScroll:true})}
  $('slots').append(item)
 }
 const list=$('slots'),chosen=list.children[pos%16]
 if(list.clientHeight<list.scrollHeight){
  const top=chosen.getBoundingClientRect().top-list.getBoundingClientRect().top
  if(top<0||top+chosen.offsetHeight>list.clientHeight)list.scrollTop+=top
 }
 $('current').textContent=nameOf(raw)
 const pending=!fromDevice&&dirty.has(pos)
 $('views').hidden=!link||!dirty.size
 $('saved').setAttribute('aria-pressed',fromDevice)
 $('draft').setAttribute('aria-pressed',!fromDevice)
 $('where').textContent=label(pos)+'  /  '+(link&&!pending?stored:local)+(pending?' *':'')
 $('comparison').textContent=link&&dirty.has(pos)?(fromDevice?local:stored)+' · '+nameOf((fromDevice?bank:snapshot)[pos]):''
 for(const id of ['import','restore','init','dest'])$(id).disabled=fromDevice
 $('meta').textContent=p?[p.v[70]?'DUO':'MONO',p.v[150]+' BPM',p.xp?'XP':'',p.seq.length?'SEQ '+p.seq.length:'',p.v[147]||p.v[148]||p.v[149]?'FX':''].filter(Boolean).join(' · '):'—'
 $('renameTo').value=p?.name||''
 $('group').textContent=tr('Exportar','Export','Exportar')+' '+label(pos)[0]+' · 16'
 $('count').textContent='* '+dirty.size+' '+tr('alterações','changes','cambios')
 $('connection').textContent=link?'USB · '+link.family:local
 $('dest').replaceChildren(...all.map(i=>new Option(label(i)+' · '+nameOf(rows[i]),i)))
 $('dest').value=(pos+1)%128
 for(const id of ['play','one'])$(id).disabled=!raw
 for(const id of ['rename','renameTo','copy','swap'])$(id).disabled=fromDevice||!raw
 for(const id of ['read','fetch','live','wheel','write','send'])$(id).disabled=!link
 $('write').disabled=fromDevice||!link||!raw;$('send').disabled=fromDevice||!link||!dirty.size
 $('live').disabled=$('wheel').disabled=!link||fromDevice
 $('swap').disabled=fromDevice||!raw||!bank[+$('dest').value]
 $('undo').disabled=fromDevice||!undo.length
 persist()
}
$('dest').onchange=()=>$('swap').disabled=!bank[pos]||!bank[+$('dest').value]
async function task(fn){
 if(busy)return
 busy=true
 $('app').inert=true
 try{await fn()}catch(e){showUSB(e.message)}
 finally{busy=false;$('app').inert=false;redraw()}
}
function bind(id,fn){$(id).onclick=()=>task(fn)}
bind('saved',()=>{fromDevice=true;say(stored)})
bind('draft',()=>{fromDevice=false;say(local)})
bind('undo',()=>{
 const prev=undo.pop()
 if(!prev)return
 bank=prev.bank;pos=prev.pos;dirty=prev.dirty
 for(const [i,s] of known)if(bank[i]&&signature(bank[i])!==s)dirty.add(i)
 say(tr('Edição desfeita apenas na lista local.','Edit undone in the local list only.','Cambio deshecho solo en la lista local.'))
})
bind('rename',()=>{
 const name=short($('renameTo').value)
 if(!name||name===nameOf(bank[pos]))return
 checkpoint()
 const a=bank[pos].slice();a.fill(0,250,267)
 Array.from(name).forEach((c,i)=>a[250+i]=c.charCodeAt(0))
 stage(pos,a);say(local+' · '+label(pos)+' · '+name)
})
$('renameTo').onkeydown=e=>{if(e.key==='Enter')$('rename').click()}
const replace=i=>confirmAction(tr('Substituir na lista local?','Replace in local list?','¿Reemplazar en la lista local?')+'\n'+label(i)+' · '+nameOf(bank[i]))
for(const id of ['copy','swap'])bind(id,async()=>{
 const dst=+$('dest').value
 if(dst===pos||id==='copy'&&bank[dst]&&!await replace(dst))return
 checkpoint()
 const prev=bank[dst];stage(dst,bank[pos]);if(id==='swap')stage(pos,prev)
 pos=dst;say(local+' · '+label(pos)+' · '+nameOf(bank[pos]))
})
bind('init',async()=>{if(await replace(pos)){checkpoint();stage(pos,factory[64]);say(local+' · INIT')}})
bind('restore',async()=>{
 if(!await confirmAction(tr('Repor os 64 sons de fábrica em A01–D16 na lista local? E–H permanecem intactos.','Restore 64 factory presets to A01–D16 in the local list? E–H will stay intact.','¿Restaurar los 64 sonidos de fábrica en A01–D16 de la lista local? E–H quedarán intactos.')))return
 checkpoint();for(let i=0;i<64;i++)stage(i,factory[i]);pos=0;say(local+' · A01–D16')
})
bind('play',()=>handoff(visible()[pos],pos,'simulator'))
bind('one',()=>saveOne(visible()[pos],pos))
function exportBank(group){
 const slots=visible().map(record),base=pos&~15
 download('Amber37-'+(group?label(pos)[0]:'128')+'-'+Date.now(),{format:group?'amber37-group-1':'amber37-bank-1',firmware:link?.family==='FM-1'?'F19':'R86',time:new Date().toISOString(),readFromDevice:known.size,localChanges:fromDevice?[]:[...dirty].map(label),slots:group?slots.slice(base,base+16):slots})
 say(fromDevice?stored:tr('Lista local exportada.','Local list exported.','Lista local exportada.'))
}
bind('group',()=>exportBank(true));bind('export',()=>exportBank(false))
async function importRows(file){
 const rows=[]
 if(file.format==='amber37-web-1')rows.push([pos,checked(file)])
 else{
  const group=file.format==='amber37-group-1'
  if(!group&&!['amber37-bank-1','amber37-bank-draft-1'].includes(file.format)||file.slots?.length!==(group?16:128))throw invalid()
  file.slots.forEach((r,i)=>{
   if(!group&&r.slot!==label(i))throw invalid()
   if(r.raw||r.patch)rows.push([(group?pos&~15:0)+i,checked(r)])
  })
 }
 if(!rows.length)throw invalid()
 const start=label(rows[0][0]),end=label(rows.at(-1)[0])
 if(!await confirmAction(tr('Importar na lista local? Posições vazias serão ignoradas.','Import into the local list? Empty slots will be skipped.','¿Importar en la lista local? Se omitirán las posiciones vacías.')+'\n\n'+(rows.length===1?start+' · '+nameOf(rows[0][1]):start+' → '+end+' · '+rows.length)))return
 checkpoint();for(const [i,a] of rows)stage(i,a)
 pos=rows[0][0];say(local+' · '+rows.length)
}
$('import').onclick=()=>$('file').click()
$('file').onchange=()=>task(async()=>{
 const f=$('file').files[0];$('file').value=''
 if(!f)return
 try{await importRows(await parseFile(f))}catch{throw invalid()}
})
const disconnected=tr('Conecte apenas um Amber 37 por USB. No SMK, use o modo synth.','Connect just one Amber 37 via USB. On SMK, use synth mode.','Conecta un solo Amber 37 por USB. En el SMK, usa el modo synth.')
function request(op,id=0,raw=null){
 if(!link)throw Error(disconnected)
 const {input,output}=link,t=token=token%127+1,bytes=transport.frame(op,id,t,raw)
 return new Promise((resolve,reject)=>{
  const timer=setTimeout(()=>end(Error(label(id)+' · '+tr('Sem resposta. Confira a conexão e releia antes de repetir.','No response. Check the connection and read again before retrying.','Sin respuesta. Comprueba la conexión y vuelve a leer antes de repetir.'))),op===3?5000:2200)
  function end(err,val){
   clearTimeout(timer);input.removeEventListener('midimessage',received)
   if(err)reject(err);else resolve(val)
  }
  function received(ev){
   try{
    const r=transport.read(ev.data,op,id,t)
    if(r===undefined)return
    if(link?.input!==input||link.output!==output||input.state!=='connected'||output.state!=='connected'||(op===0&&link.family&&link.family!==r.family))throw Error(disconnected)
    if(r.pilot)throw Error(tr('Banco de demonstração antigo.','Legacy demo bank.','Banco de demostración antiguo.'))
    end(null,r.raw?checked({raw:r.raw,crc32:hash(r.raw)}):r.empty?null:r)
   }catch(e){end(e)}
  }
  input.addEventListener('midimessage',received)
  try{output.send(bytes)}catch(e){end(e)}
 })
}
bind('connect',async()=>{
 if(!navigator.requestMIDIAccess)throw Error(tr('Web MIDI indisponível. Use Chrome ou Edge em localhost ou HTTPS.','Web MIDI unavailable. Use Chrome or Edge on localhost or HTTPS.','Web MIDI no disponible. Usa Chrome o Edge en localhost o HTTPS.'))
 link=null;known.clear();snapshot.length=0;fromDevice=false
 if(access)access.onstatechange=null
 access=await navigator.requestMIDIAccess({sysex:true})
 // Port names are hints only. Require the device handshake before enabling transfers.
 function port(list){
  const candidates=[...list.values()].filter(p=>p.state==='connected'&&/^(?:AMBER[ -]?37|Felucca|FM-?1|SMK-37 (?:Pro|Elite))(?: (?:MIDI|USB|Port|Porta|In|Out|Input|Output|[0-9]+))*$/i.test((p.name||'').trim()))
  if(candidates.length!==1)throw Error(disconnected)
  return candidates[0]
 }
 const input=port(access.inputs),output=port(access.outputs)
 const prefix=p=>p.name.trim().toUpperCase().match(/^(AMBER[ -]?37|FELUCCA|FM-?1|SMK-37 (?:PRO|ELITE))/)[1].replace(/[ -]/g,'')
 if(prefix(input)!==prefix(output))throw Error(disconnected)
 await input.open();await output.open()
 link={input,output}
 try{
  const {family}=await request(0)
  if((prefix(input)==='FM1'&&family!=='FM-1')||(prefix(input).startsWith('SMK')&&family!=='SMK-37'))throw Error(disconnected)
  link.family=family
 }catch(e){link=null;throw Error(e.message+' '+tr('Confira a versão do firmware.','Check your firmware version.','Comprueba la versión del firmware.')+' FM-1 F19 · SMK-37 R86')}
 access.onstatechange=()=>{
  if(link&&(input.state!=='connected'||output.state!=='connected')){
   link=null;known.clear();snapshot.length=0;fromDevice=false;showUSB(disconnected);if(!busy)redraw()
  }
 }
 try{await readRows(all,true)}
 catch(e){link=null;known.clear();snapshot.length=0;throw e}
})
async function readRows(ids,connecting=false){
 if(!connecting&&ids.some(i=>dirty.has(i))&&!await confirmAction(tr('Substituir edições locais pelos dados do instrumento?','Replace local edits with data from the instrument?','¿Reemplazar los cambios locales con los datos del instrumento?')))return
 const result=[]
 for(const i of ids){showUSB(label(i)+' · '+(result.length+1)+' / '+ids.length);result.push(await request(1,i))}
 if(!link)throw Error(disconnected)
 // Commit the scan only after every reply passes the CRC and record checks.
 if(connecting)undo.length=0
 else if(ids.some(i=>dirty.has(i)))checkpoint()
 ids.forEach((i,k)=>{
  remember(i,result[k])
  if(connecting&&dirty.has(i)&&signature(bank[i])!==signature(result[k]))return
  bank[i]=result[k];dirty.delete(i)
 })
 fromDevice=connecting&&dirty.size>0
 showUSB(tr('Posições lidas','Slots read','Posiciones leídas')+' · '+ids.length)
}
bind('read',()=>readRows(all));bind('fetch',()=>readRows([pos]))
bind('live',async()=>{
 if(!await replace(pos))return
 const a=await request(2)
 checkpoint();stage(pos,a);showUSB(local+' · '+nameOf(a))
})
bind('wheel',async()=>{
 const saved=await request(1,pos),live=await request(2)
 if(!saved||nameOf(saved)!==nameOf(live))throw Error(tr('Selecione a posição ativa.','Select the active slot.','Selecciona la posición activa.'))
 showUSB(nameOf(saved)+' · '+tr('Roda salva / atual','Saved / current wheel','Rueda guardada / actual')+' · '+(saved[136]-1)+' / '+(live[136]-1))
})
async function sendRows(ids){
 await request(0)
 const plan=[]
 const conflict=i=>Error(label(i)+' · '+tr('O som mudou no instrumento. Releia a posição.','Preset changed on the instrument. Read the slot again.','El sonido cambió en el instrumento. Vuelve a leer la posición.'))
 for(const i of ids){
  if(!bank[i])continue
  const old=await request(1,i),crc=signature(old)
  if(crc===signature(bank[i])){remember(i,old);dirty.delete(i);continue}
  if(known.has(i)&&known.get(i)!==crc)throw conflict(i)
  plan.push({i,old,crc})
 }
 if(!plan.length)return showUSB(tr('Os sons já coincidem.','All presets already match.','Los sonidos ya coinciden.'))
 const warning=tr('Gravar no ' + link.family + '? Isto substitui os sons abaixo. Pare ARP e SEQ, solte as teclas e feche a monitoração.','Write to '+link.family+'? This replaces the presets below. Stop ARP and SEQ, release the keys and mute monitoring.','¿Grabar en el '+link.family+'? Esto reemplazará los sonidos indicados. Detén ARP y SEQ, suelta las teclas y silencia la monitorización.')
 if(!await confirmAction(warning+'\n\n'+plan.map(({i,old})=>label(i)+' · '+nameOf(old)+' → '+nameOf(bank[i])).join('\n')))return
 let done=0
 for(const {i,crc} of plan){
  showUSB(label(i)+' · '+(done+1)+' / '+plan.length)
  if(signature(await request(1,i))!==crc)throw conflict(i)
  await request(3,i,bank[i])
  const check=await request(1,i)
  if(!check||check.some((v,k)=>bank[i][k]!==v))throw Error(label(i)+' · '+tr('Falha na verificação. Releia a posição.','Verification failed. Read the slot again.','Error de verificación. Vuelve a leer la posición.'))
  remember(i,check);dirty.delete(i);done++
 }
 showUSB(tr('Gravação verificada','Write verified','Grabación verificada')+' · '+done)
}
bind('send',()=>sendRows([...dirty].sort((a,b)=>a-b)));bind('write',()=>sendRows([pos]))
redraw()
if(location.hash.startsWith('#patch=')){
 const a=incoming()
 history.replaceState(null,'',location.pathname+location.search)
 if(a)task(async()=>{
  const i=startSlot
  if(signature(bank[i])!==hash(a)){
   if(!await confirmAction(tr('Adicionar à lista local?','Add to local list?','¿Añadir a la lista local?')+'\n'+label(i)+' · '+nameOf(bank[i])+' → '+nameOf(a)))return
   checkpoint();stage(i,a)
  }
  pos=i;say(local+' · '+label(i))
 })
}
