// SPDX-License-Identifier: GPL-3.0-only
const $=id=>document.getElementById(id)
const lang=['pt','en','es'].indexOf(new URLSearchParams(location.search).get('lang'))
const t=(pt,en,es)=>[pt,en,es][Math.max(0,lang)]
document.documentElement.lang=t('pt-BR','en','es')
document.querySelectorAll('.lang a')[Math.max(0,lang)].setAttribute('aria-current','true')
$('guide').search='?lang='+t('pt','en','es')
document.querySelector('header a').href='../'+t('index','en','es')+'.html'
const eliteNotice=t('SMK-37 Elite experimental. Ainda sem teste em unidade física.','Experimental SMK-37 Elite support. Not yet tested on a physical unit.','SMK-37 Elite experimental. Aún sin pruebas en una unidad física.')
const copy={
 eliteReview:eliteNotice,
 portHelp:t('Selecione apenas a porta do seu SMK ou FM-1. No SMK, prefira Private quando disponível. A consulta não grava dados.','Select only your SMK or FM-1 port. For SMK, prefer Private when available. This check does not write data.','Selecciona solo el puerto de tu SMK o FM-1. En el SMK, elige Private si está disponible. La consulta no graba datos.'),
 probe:t('Consultar porta selecionada','Check selected port','Consultar puerto seleccionado'),
 title:t('Primeira instalação','First installation','Primera instalación'),
 requires:t('Use Chrome ou Edge no computador com um único instrumento conectado por USB de dados. O SMK requer o firmware original V016. O FM-1 requer V015.','Use desktop Chrome or Edge with one instrument connected by USB data cable. The SMK requires stock V016. The FM-1 requires stock V015.','Usa Chrome o Edge de escritorio con un solo instrumento por USB de datos. El SMK requiere el firmware original V016. El FM-1 requiere V015.'),
 warning:t('A instalação substitui os sons e ajustes. Faça backup antes.','Installation replaces sounds and settings. Back up first.','La instalación sustituye sonidos y ajustes. Haz una copia antes.'),
 before:t('Feche a DAW e outros aplicativos MIDI. Desligue a monitoração. Mantenha cabo e energia estáveis.','Close MIDI apps and mute monitoring. Keep power and USB stable.','Cierra las aplicaciones MIDI y silencia el monitoreo. Mantén la alimentación y el USB estables.'),
 guide:t('Consultar o manual','Read the manual','Consultar el manual'),
 status:t('A consulta identifica o instrumento sem gravar.','Identify the instrument without writing.','Identifica el instrumento sin grabar.'),
 find:t('Identificar instrumento','Identify instrument','Identificar instrumento'),
 modelLabel:t('Confirme o modelo impresso no aparelho','Confirm the model printed on the unit','Confirma el modelo impreso en el equipo'),
 consent:t('Fiz backup e aceito apagar os dados.','I have a backup and accept data loss.','Hice una copia y acepto borrar los datos.'),
 manual:t('Arquivos de fábrica para uso manual. Confira o modelo e a versão de origem. Nunca use para atualizar.','Factory files for manual installation. Check the model and stock version. Never use for an update.','Archivos de fábrica para instalación manual. Comprueba el modelo y la versión original. Nunca los uses para actualizar.'),
 modelHeading:t('Modelo','Model','Modelo'),
 stockHeading:t('Firmware original necessário','Required stock firmware','Firmware original requerido'),
 downloadHeading:t('Download','Download','Descarga'),
 integrity:t('Verificação de integridade','Integrity check','Verificación de integridad'),
 checksums:t('↓ Baixar checksums SHA-256 dos três firmwares','↓ Download SHA-256 checksums for all three firmware files','↓ Descargar las sumas de verificación SHA-256 de los tres archivos de firmware'),
 resume:t('Se a conexão cair','If disconnected','Si se pierde la conexión'),
 rescue:t('Reabra esta página no mesmo navegador, com o mesmo aparelho, e consulte novamente. A retomada exige o registro desta instalação. Guarde o log caso a identificação falhe. Não experimente outro pacote.','Reopen this page in the same browser with the same device and identify it again. Resume requires the original installation record. Save the log if identification fails. Do not try another file.','Abre esta página en el mismo navegador con el mismo dispositivo e identifícalo de nuevo. La reanudación requiere el registro original. Guarda el registro si falla. No pruebes otro archivo.')
}
for(const [id,v] of Object.entries(copy))$(id).textContent=v
const pending='amber37.beta1.factory.v1'
let access,device,busy=false
function log(v){$('log').textContent+=v+'\n'}
function status(v){$('status').textContent=v;log(v)}
for(const m of packages){
 const label=m.key==='elite'?m.name+' · Experimental':m.name
 $('model').add(new Option(label,m.key))
 const row=$('links').insertRow()
 const model=document.createElement('th')
 model.scope='row'
 model.textContent=m.name
 row.append(model)
 const stock=row.insertCell()
 stock.dataset.label=copy.stockHeading
 stock.textContent=m.stock.split('_').pop()
 const a=document.createElement('a')
 a.download=m.file;a.href='../downloads/'+m.file
 a.textContent='↓ Amber 37 Beta 1'
 a.setAttribute('aria-label',t('Baixar','Download','Descargar')+' Amber 37 Beta 1 · '+m.name+' (.fwsc)')
 if(m.key==='elite'){
  const note=document.createElement('span')
  note.id='eliteNotice'
  note.textContent=eliteNotice
  model.append(note)
  a.setAttribute('aria-describedby',note.id)
 }
 row.insertCell().append(a)
}
function detect(id,record){
 return packages.find(m=>id===m.stock||(id===m.loader&&record===m.sha))
}
function reset(){
 device=null;$('review').hidden=true;$('model').value='';$('ack').checked=false;$('write').disabled=true
}
function permit(){
 return !!device&&$('ack').checked&&$('model').value===device.m.key
}
function check(){$('write').disabled=busy||!permit()}
$('ack').onchange=$('model').onchange=check
function exclusive(fn){
 return async()=>{
  if(busy)return
  busy=true;$('find').disabled=true;$('write').disabled=true
  try{await fn()}catch(e){
   reset()
   $('picker').hidden=true;$('details').open=true
   log(e.message)
   status(e.code==='ambiguous'?t('Há portas MIDI duplicadas ou mais de um aparelho compatível. Deixe só o instrumento a instalar conectado e consulte o log.','Duplicate MIDI ports or multiple compatible devices. Leave only the target connected and check the log.','Hay puertos MIDI duplicados o varios dispositivos compatibles. Deja conectado solo el instrumento que vas a instalar y revisa el registro.'):t('Operação interrompida. Consulte o log antes de tentar novamente.','Stopped. Read the log before retrying.','Operación detenida. Consulta el registro antes de reintentar.'))
  }finally{busy=false;$('find').disabled=false;check()}
 }
}
const help={
 missing:t('O navegador não encontrou portas MIDI. Confira a conexão USB de dados e tente novamente.','No MIDI ports found. Check the USB data connection and try again.','El navegador no encontró puertos MIDI. Revisa la conexión USB de datos y vuelve a intentarlo.'),
 ports:t('Não encontrei um par MIDI compatível. Confira as entradas e saídas no log.','No matching MIDI pair. Check the inputs and outputs in the log.','No se encontró un par MIDI compatible. Revisa las entradas y salidas en el registro.'),
 busy:t('Não foi possível abrir a porta MIDI. Feche outros aplicativos e abas que usam MIDI e tente novamente.','Could not open the MIDI port. Close other MIDI apps and tabs and try again.','No se pudo abrir el puerto MIDI. Cierra otras aplicaciones y pestañas MIDI y vuelve a intentarlo.'),
 noanswer:t('A porta MIDI abriu, mas o instrumento não respondeu à identificação. Feche outros aplicativos MIDI e tente novamente.','The MIDI port opened, but the instrument did not respond. Close other MIDI applications and retry.','El puerto MIDI se abrió, pero el instrumento no respondió. Cierra otras aplicaciones MIDI y vuelve a intentarlo.'),
 denied:t('Permita acesso MIDI com SysEx nas configurações deste site e tente novamente.','Allow MIDI with SysEx in site settings and try again.','Permite el acceso MIDI con SysEx en los ajustes del sitio y vuelve a intentarlo.')
}
let choices=[]
$('find').onclick=exclusive(()=>identify())
$('probe').onclick=exclusive(()=>identify(choices[$('ports').value]))
$('ports').onchange=()=>{$('probe').disabled=!$('ports').value}
async function identify(selected){
 reset()
 $('picker').hidden=true
 $('log').textContent=''
 $('details').open=false
 if(!navigator.requestMIDIAccess){status(t('Abra em Chrome ou Edge com Web MIDI.','Open in Chrome or Edge with Web MIDI.','Abre en Chrome o Edge con Web MIDI.'));return}
 status(t('Consultando…','Checking…','Consultando…'))
 if(!selected){
  try{access=await navigator.requestMIDIAccess({sysex:true})}
  catch(e){
   if(!['NotAllowedError','SecurityError'].includes(e.name))throw e
   status(help.denied);return
  }
 }
 const api=new Updater(access,log,{selected})
 // Some drivers register the input and output at different times.
 if(!selected)for(let i=0;i<5&&!portPairs(access).some(p=>p.auto);i++)await sleep(160)
 const ins=connected(access.inputs),outs=connected(access.outputs)
 log('IN: '+(ins.map(p=>p.name).join(' | ')||'—'))
 log('OUT: '+(outs.map(p=>p.name).join(' | ')||'—'))
 const dev=await api.find()
 if(!dev){
  choices=portPairs(access)
  status(help[!ins.length&&!outs.length?'missing':api.reason])
  $('details').open=true
  if(choices.length){
   $('ports').replaceChildren(new Option(t('Escolha a porta MIDI','Choose MIDI port','Elige el puerto MIDI'),''))
   choices.forEach(({input,output},i)=>$('ports').add(new Option(input.name===output.name?input.name:input.name+' / '+output.name,String(i))))
   $('probe').disabled=true
   $('picker').hidden=false
  }
  return
 }
 dev.link.close()
 const id=dev.id.text,m=detect(id,localStorage.getItem(pending))
 const installed=packages.some(x=>x.product===id)
 if(!m){
  if(installed&&packages.some(x=>x.product===id&&x.sha===localStorage.getItem(pending)))localStorage.removeItem(pending)
  status(id+' · '+(installed?t('Beta 1 instalado.','Beta 1 installed.','Beta 1 instalada.'):t('Esta origem não permite instalação.','Unsupported starting version.','Versión de origen no admitida.')))
  return
 }
 device={id,m,pair:dev.pair}
 status(id+' → '+m.product+' · '+t('Se a etiqueta e o USB divergirem, pare aqui.','Stop if the label and USB identity disagree.','Detente si la etiqueta y el USB no coinciden.'))
 $('eliteReview').hidden=m.key!=='elite'
 $('review').hidden=false
 $('write').textContent=id===m.loader?t('Retomar','Resume','Reanudar'):t('Instalar e apagar dados','Install and erase data','Instalar y borrar datos')
}
async function verify(bytes,m){
 const sha=Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',bytes)),b=>b.toString(16).padStart(2,'0')).join('')
 if(bytes.length!==m.size||sha!==m.sha||productOf(bytes)!==m.product)throw Error('SHA-256 / model mismatch')
 const image=logicalImage(bytes)
 if(!filesOk(image))throw Error('CRC mismatch')
 return image
}
function guardFor(m,expected){
 return (stage,id,product)=>{
  if(stage==='start'&&(id.text!==expected||id.text!==m.stock||product!==m.product))throw Error('Stock identity changed')
  if(stage==='write'&&id.text!==m.loader)throw Error('Unexpected loader')
  if(!['start','write'].includes(stage)||localStorage.getItem(pending)!==m.sha)throw Error('No matching session')
 }
}
$('write').onclick=exclusive(async()=>{
 if(!permit())return
 const {m,id,pair}=device
 reset()
 status(t('Verificando arquivo…','Checking file…','Verificando archivo…'))
 const image=await verify(Uint8Array.from(atob(m.payload),x=>x.charCodeAt(0)),m)
 const api=new Updater(access,log,{selected:pair,guard:guardFor(m,id)})
 const step=(name,value='')=>{
  if(typeof value==='number'&&value%50!==0)return
  status(({start:'USB',loader:'Loader',verify:'CRC',write:'Flash',reboot:'Boot',done:'OK'})[name]+' '+value)
 }
 const previous=localStorage.getItem(pending)
 if(id===m.loader){
  if(previous!==m.sha||!await api.resume(image,step,{product:m.product}))throw Error('Resume failed')
 }else{
  if(previous&&previous!==m.sha)throw Error('Another installation pending')
  localStorage.setItem(pending,m.sha)
  await api.install(image,m.product,step)
 }
 localStorage.removeItem(pending)
 status('✓ '+m.product)
})
