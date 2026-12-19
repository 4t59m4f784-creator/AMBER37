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
   log(e.message)
   status(e.code==='ambiguous'?t('Conecte só um instrumento.','Connect one device only.','Conecta un solo dispositivo.'):t('Operação interrompida. Consulte o log antes de tentar novamente.','Stopped. Read the log before retrying.','Operación detenida. Consulta el registro antes de reintentar.'))
  }finally{busy=false;$('find').disabled=false;check()}
 }
}
$('find').onclick=exclusive(async()=>{
 reset()
 if(!navigator.requestMIDIAccess){status(t('Abra em Chrome ou Edge com Web MIDI.','Open in Chrome or Edge with Web MIDI.','Abre en Chrome o Edge con Web MIDI.'));return}
 status(t('Consultando…','Checking…','Consultando…'))
 access=await navigator.requestMIDIAccess({sysex:true})
 const dev=await new Updater(access,log).find()
 if(!dev){status(t('Nenhum instrumento reconhecido.','No instrument detected.','Ningún instrumento detectado.'));return}
 dev.link.close()
 const id=dev.id.text,m=detect(id,localStorage.getItem(pending))
 const installed=packages.some(x=>x.product===id)
 if(!m){
  if(installed&&packages.some(x=>x.product===id&&x.sha===localStorage.getItem(pending)))localStorage.removeItem(pending)
  status(id+' · '+(installed?t('Beta 1 instalado.','Beta 1 installed.','Beta 1 instalada.'):t('Esta origem não permite instalação.','Unsupported starting version.','Versión de origen no admitida.')))
  return
 }
 device={id,m}
 status(id+' → '+m.product+' · '+t('Se a etiqueta e o USB divergirem, pare aqui.','Stop if the label and USB identity disagree.','Detente si la etiqueta y el USB no coinciden.'))
 $('eliteReview').hidden=m.key!=='elite'
 $('review').hidden=false
 $('write').textContent=id===m.loader?t('Retomar','Resume','Reanudar'):t('Instalar e apagar dados','Install and erase data','Instalar y borrar datos')
})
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
 const {m,id}=device
 reset()
 status(t('Verificando arquivo…','Checking file…','Verificando archivo…'))
 const image=await verify(Uint8Array.from(atob(m.payload),x=>x.charCodeAt(0)),m)
 const api=new Updater(access,log,{guard:guardFor(m,id)})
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
