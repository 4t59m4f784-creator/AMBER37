// SPDX-License-Identifier: GPL-3.0-only
const $=id=>document.getElementById(id)
const lang=['pt','en','es'].indexOf(new URLSearchParams(location.search).get('lang'))
const t=(pt,en,es)=>[pt,en,es][Math.max(0,lang)]
document.documentElement.lang=t('pt-BR','en','es')
document.querySelectorAll('.lang a')[Math.max(0,lang)].setAttribute('aria-current','true')
$('guide').search='?lang='+t('pt','en','es')
document.querySelector('header a').href='../'+t('index','en','es')+'.html'
const copy={
 portHelp:t('Selecione apenas a porta do seu SMK ou FM-1. No SMK, prefira Private quando disponível. A consulta não grava dados.','Select only your SMK or FM-1 port. For SMK, prefer Private when available. This check does not write data.','Selecciona solo el puerto de tu SMK o FM-1. En el SMK, elige Private si está disponible. La consulta no graba datos.'),
 probe:t('Consultar porta selecionada','Check selected port','Consultar puerto seleccionado'),
 title:t('Instalar ou atualizar','Install or update','Instalar o actualizar'),
 requires:t('Desligue o USB Host no Amber. Use Chrome ou Edge no computador e conecte um instrumento por USB de dados. Para a primeira instalação, use o firmware original V016 no SMK ou V015 no FM-1. Se já usa a Beta 1, 2 ou 3, o instalador seleciona a atualização.','Turn off USB Host on Amber. Use desktop Chrome or Edge and connect one instrument over USB data. First installation requires stock V016 on SMK or V015 on FM-1. For Beta 1, 2 or 3, the installer selects the update.','Desactiva USB Host en Amber. Usa Chrome o Edge en un ordenador y conecta un instrumento por USB de datos. La primera instalación requiere el firmware original V016 en SMK o V015 en FM-1. Si usas la Beta 1, 2 o 3, el instalador selecciona la actualización.'),
 warning:t("Faça backup antes. A primeira instalação apaga os dados. Para atualizar, prefira este instalador web.","Back up first. First installation erases data. We recommend this web installer for updates.","Haz una copia de seguridad. La primera instalación borra los datos. Para actualizar, recomendamos este instalador web."),
 before:t('Feche a DAW e outros aplicativos MIDI. Desligue a monitoração. Mantenha cabo e energia estáveis.','Close MIDI apps and mute monitoring. Keep power and USB stable.','Cierra las aplicaciones MIDI y silencia el monitoreo. Mantén la alimentación y el USB estables.'),
 guide:t('Consultar o manual','Read the manual','Consultar el manual'),
 status:t('A consulta identifica o instrumento sem gravar.','Identify the instrument without writing.','Identifica el instrumento sin grabar.'),
 find:t('Identificar instrumento','Identify instrument','Identificar instrumento'),
 modelLabel:t('Confirme o modelo impresso no aparelho','Confirm the model printed on the unit','Confirma el modelo impreso en el equipo'),
 consent:t('Fiz backup e aceito apagar os dados.','I have a backup and accept data loss.','Hice una copia y acepto borrar los datos.'),
 manual:t("Para atualizar pelo M-Flasher, use somente o arquivo com MFLASHER-UPDATE no nome. Os arquivos UPDATE antigos das Betas 2 e 3 podem apagar seus timbres.","For M-Flasher updates, use only the file with MFLASHER-UPDATE in its name. Earlier Beta 2 and 3 UPDATE files can erase your presets.","Para actualizar con M-Flasher, usa solo el archivo que lleva MFLASHER-UPDATE en el nombre. Los archivos UPDATE anteriores de las betas 2 y 3 pueden borrar tus presets."),
 layout:t("O M-Flasher pode avisar que o mapa de memória mudou. O arquivo ficou menor. Se houver dúvida sobre o aviso ou o modelo, cancele e use o instalador web.","M-Flasher may flag a change in memory layout because the image is shorter. If unsure about the warning or model, cancel and use the web installer.","M-Flasher puede avisar de un cambio en el mapa de memoria porque la imagen es más corta. Si dudas del aviso o del modelo, cancela y usa el instalador web."),
 flashHelp:t('Se o FM-1 já mostra FLASH UNAVAILABLE, a versão anterior pode bloquear a atualização USB. Não use FACTORY para tentar corrigir o erro. Anote a versão e a mensagem e procure suporte.','If FM-1 already shows FLASH UNAVAILABLE, the previous version may block USB updates. Do not use FACTORY as a fix. Note the version and message and contact support.','Si el FM-1 ya muestra FLASH UNAVAILABLE, la versión anterior puede impedir la actualización USB. No uses FACTORY para corregir el error. Anota la versión y el mensaje y solicita ayuda.'),
 recovery:t("Se os timbres já sumiram, não reinstale. Guarde a cópia anterior à atualização em Backups no M-Flasher. O novo arquivo não recupera dados apagados.","If presets are missing, do not reinstall. Keep the pre-update copy in M-Flasher’s Backups. The new file cannot restore erased data.","Si ya faltan presets, no reinstales. Conserva la copia anterior en Backups de M-Flasher. El archivo nuevo no recupera los datos borrados."),
 manualLink:t("Downloads para M-Flasher","M-Flasher downloads","Descargas para M-Flasher"),
 manualSums:t("↓ SHA-256 das atualizações manuais","↓ Manual update checksums (SHA-256)","↓ SHA-256 de actualizaciones manuales"),
 firstTitle:t('Primeira instalação','First installation','Primera instalación'),
 firstNote:t('FACTORY apaga os timbres e ajustes. Use apenas com o firmware original indicado.','FACTORY erases presets and settings. Use only with the stock firmware listed below.','FACTORY borra los presets y ajustes. Úsalo solo con el firmware original indicado.'),
 updateTitle:t("Atualizar para a Beta 4","Update to Beta 4","Actualizar a la Beta 4"),
 updateNote:t("Faça backup e confira o modelo. Estes pacotes terminam antes dos bancos. A gravação foi simulada com o código do M-Flasher e ainda não foi testada no aparelho.","Back up and check the model. These packages stop before the preset banks. Writes were simulated with M-Flasher code and have yet to be tested on hardware.","Haz una copia y comprueba el modelo. Los paquetes terminan antes de los bancos. Se simuló la escritura con el código de M-Flasher. Falta probarla en el equipo físico."),
 updateModel:t('Modelo','Model','Modelo'),
 updateSource:t('Versão instalada','Installed version','Versión instalada'),
 updateFile:t('Download','Download','Descarga'),
 modelHeading:t('Modelo','Model','Modelo'),
 stockHeading:t('Firmware original necessário','Required stock firmware','Firmware original requerido'),
 downloadHeading:t('Download','Download','Descarga'),
 integrity:t('Verificação de integridade','Integrity check','Verificación de integridad'),
 checksums:t("↓ SHA-256 dos pacotes FACTORY e do instalador web","↓ FACTORY and web installer checksums (SHA-256)","↓ SHA-256 de los paquetes FACTORY y del instalador web"),
 resume:t('Se a conexão cair','If disconnected','Si se pierde la conexión'),
 rescue:t('Reabra esta página no mesmo navegador, com o mesmo aparelho, e consulte novamente. A retomada exige o registro desta instalação. Guarde o log caso a identificação falhe. Não experimente outro pacote.','Reopen this page in the same browser with the same device and identify it again. Resume requires the original installation record. Save the log if identification fails. Do not try another file.','Abre esta página en el mismo navegador con el mismo dispositivo e identifícalo de nuevo. La reanudación requiere el registro original. Guarda el registro si falla. No pruebes otro archivo.')
}
for(const [id,v] of Object.entries(copy))$(id).textContent=v
const pending='amber37.beta1.factory.v1'
let access,device,busy=false
function log(v){$('log').textContent+=v+'\n'}
function status(v){$('status').textContent=v;log(v)}
for(const m of packages){
 const first=m.kind==='FACTORY'
 if(first)$('model').add(new Option(m.name,m.key))
 const row=$(first?'links':'updates').insertRow()
 const model=document.createElement('th')
 model.scope='row'
 model.textContent=m.name
 row.append(model)
 const stock=row.insertCell()
 stock.dataset.label=first?copy.stockHeading:copy.updateSource
 stock.textContent=first?m.origins[0].split('_').pop():t('Beta 1, 2 ou 3','Beta 1, 2 or 3','Beta 1, 2 o 3')
 const a=document.createElement('a')
 const filename=first?m.file:'Amber37-Beta4-'+m.key+'-MFLASHER-UPDATE.fwsc'
 a.download=filename
 a.href='../downloads/'+(first?'':'mflasher/')+filename
 a.textContent='↓ '+(first?m.kind:'MFLASHER-UPDATE')+' · '+(m.key==='fm1'?'F30':'R99')
 a.setAttribute('aria-label',t('Baixar','Download','Descargar')+' Amber 37 Beta 4 · '+m.name+' · '+(first?m.kind:'MFLASHER-UPDATE')+' (.fwsc)')
 row.insertCell().append(a)
}
async function digest(bytes){
 const raw=await crypto.subtle.digest('SHA-256',bytes)
 return Array.from(new Uint8Array(raw),b=>b.toString(16).padStart(2,'0')).join('')
}
async function detect(id,record){
 const hash=await digest(new TextEncoder().encode(id))
 return [...packages,...legacy].find(m=>m.origins.includes(id)||(m.sourceHashes?.includes(hash)&&id.startsWith(m.name+'_'))||(id===m.loader&&record===m.sha))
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
  }finally{$('progress').hidden=true;busy=false;$('find').disabled=false;check()}
 }
}
const help={
 choose:t('Selecione a porta do instrumento para confirmar o modelo.','Choose the instrument’s MIDI port to confirm the model.','Elige el puerto MIDI del instrumento para confirmar el modelo.'),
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
 if(!selected)for(let i=0;i<5;i++){
  try{if(portPairs(access).some(p=>p.auto))break}
  catch(e){if(e.code!=='ambiguous')throw e}
  await sleep(160)
 }
 const ins=connected(access.inputs),outs=connected(access.outputs)
 log('IN: '+(ins.map(p=>p.name).join(' | ')||'—'))
 log('OUT: '+(outs.map(p=>p.name).join(' | ')||'—'))
 const dev=await api.find()
 if(!dev){
  choices=portPairs(access)
  status(help[!ins.length&&!outs.length?'missing':choices.length&&api.reason==='ports'?'choose':api.reason])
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
 const id=dev.id.text,record=localStorage.getItem(pending)
 const prior=[...packages,...legacy].find(x=>x.sha===record)
 if(prior && (prior.product===id || prior.installedHash===await digest(new TextEncoder().encode(id))))localStorage.removeItem(pending)
 const m=await detect(id,localStorage.getItem(pending))
 const installed=packages.some(x=>x.product===id)
 if(!m){
  status((installed?packages.find(x=>x.product===id).name:id)+' · '+(installed?t('Beta 4 instalado.','Beta 4 installed.','Beta 4 instalada.'):t('Esta origem não permite instalação.','Unsupported starting version.','Versión de origen no admitida.')))
  return
 }
 device={id,m,pair:dev.pair}
 const update=m.kind==='UPDATE'
 $('consent').textContent=update?t('Fiz backup e salvei minhas edições.','I backed up and saved my edits.','Hice una copia y guardé mis cambios.'):copy.consent
 const action=update?t('Atualizar mantendo os dados salvos','Update and keep saved data','Actualizar y conservar los datos guardados'):t('Instalar e apagar dados','Install and erase data','Instalar y borrar datos')
 status(m.name+' · '+action+' · '+t('Se a etiqueta e o USB divergirem, pare aqui.','Stop if the label and USB identity disagree.','Detente si la etiqueta y el USB no coinciden.'))
 $('review').hidden=false
 $('write').textContent=id===m.loader?t('Retomar','Resume','Reanudar'):action
}
async function verify(bytes,m){
 const sha=await digest(bytes)
 if(bytes.length!==m.size||sha!==m.sha)throw Error('SHA-256 mismatch')
 const product=productOf(bytes)
 if(m.installedHash){
  if(await digest(new TextEncoder().encode(product))!==m.installedHash)throw Error('Recovery model mismatch')
 }else if(product!==m.product)throw Error('Model mismatch')
 const image=logicalImage(bytes)
 if(!filesOk(image))throw Error('CRC mismatch')
 return image
}
async function guardFor(m,expected){
 if(await detect(expected,localStorage.getItem(pending))!==m)throw Error('Unexpected source')

 return (stage,id,product)=>{
  if(stage==='start'&&(id.text!==expected||expected===m.loader||product!==m.product))throw Error('Source identity changed')
  if(stage==='write'&&id.text!==m.loader)throw Error('Unexpected loader')
  if(!['start','write'].includes(stage)||localStorage.getItem(pending)!==m.sha)throw Error('No matching session')
 }
}
$('write').onclick=exclusive(async()=>{
 if(!permit())return
 const {m,id,pair}=device
 reset()
 status(t('Verificando arquivo…','Checking file…','Verificando archivo…'))
 $('progress').hidden=false
 $('progress').setAttribute('aria-label',copy.title)
 const response=await fetch('../downloads/'+m.file,{cache:'no-store'})
 if(!response.ok)throw Error('HTTP '+response.status)
 const bytes=new Uint8Array(await response.arrayBuffer())
 const image=await verify(bytes,m)
 const api=new Updater(access,log,{selected:pair,guard:await guardFor(m,id)})
 const step=(name,value='')=>{
  if(typeof value==='number'&&value%50!==0)return
  const stages={
   start:t('Iniciando…','Starting…','Iniciando…'),
   verify:t('Conferindo o pacote…','Checking the package…','Comprobando el paquete…'),
   loader:t('Aguardando o carregador…','Waiting for the loader…','Esperando al cargador…'),
   write:t('Gravando. Mantenha o cabo conectado.','Writing. Keep USB connected.','Grabando. Mantén el cable conectado.'),
   reboot:t('Reiniciando…','Restarting…','Reiniciando…'),done:'OK'
  }
  if($('status').textContent!==stages[name])status(stages[name])
  if(typeof value==='number')log(name+' · '+value)
 }
 const previous=localStorage.getItem(pending)
 if(id===m.loader){
  if(previous!==m.sha||!await api.resume(image,step,{product:productOf(bytes)}))throw Error('Resume failed')
 }else{
  if(previous&&previous!==m.sha)throw Error('Another installation pending')
  localStorage.setItem(pending,m.sha)
  await api.install(image,m.product,step)
 }
 localStorage.removeItem(pending)
 status('✓ '+m.name+' · '+(legacy.includes(m)?'Beta '+m.release:'Beta 4'))
})
