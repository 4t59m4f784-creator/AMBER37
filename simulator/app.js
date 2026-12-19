// SPDX-License-Identifier: GPL-3.0-only
'use strict'
const presets=tr('Timbres','Presets','Sonidos')
const stopText=tr('Silenciar','Silence','Silenciar')
const octave=tr('Oitava','Octave','Octava')
const seqTitle=tr('Sequência','Sequence','Secuencia')
const fx=tr('Efeitos','Effects','Efectos')
const wheel=tr('Modulação','Mod wheel','Modulación')
const midiText=tr('Entrada MIDI','MIDI input','Entrada MIDI')
const saveText=tr('Salvar cópia','Save copy','Guardar copia')
const modeName=tr('Simulador','Simulator','Simulador')
$('app').innerHTML='<div class="headline"><h1>'+playTitle+'</h1><div class="row"><button id="midi">'+midiText+'</button><select hidden id="ports" aria-label="'+midiText+'"></select><button class="primary" id="panic">'+stopText+' · Esc</button></div></div>'+
 '<div class="bar row"><div class="picker"><button id="prev" aria-label="'+tr('Anterior','Previous','Anterior')+'">‹</button><select id="preset" aria-label="'+presets+'"></select><button id="next" aria-label="'+tr('Próximo','Next','Siguiente')+'">›</button></div>'+
 '<button id="save">'+saveText+'</button><button id="export">'+tr('Exportar','Export','Exportar')+'</button><button id="fileOpen">'+tr('Importar','Import','Importar')+'</button><input hidden id="file" type="file" accept=".json"><button id="toLib">Librarian ↗</button></div>'+
 '<div id="instrument"><div class="deck"><div class="left"><div class="lcd"><small id="mode"></small><b id="name"></b><canvas id="scope" width="512" height="72"></canvas><small id="status"></small></div><div class="buttons"><button id="down" aria-label="'+octave+' −">OCT −</button><button id="up" aria-label="'+octave+' +">OCT +</button><button id="dry">FX BYPASS</button></div></div>'+
 '<div class="panel"><div id="tabs"></div><div id="params"></div></div></div>'+
 '<div class="expression"><label>'+wheel+' <output id="mw"></output><input id="mod" type="range" min="0" max="127" value="0"></label><label>Aftertouch <output id="at">0</output><input id="press" type="range" min="0" max="127" value="0"></label><label>Master <output id="vol">45%</output><input id="volume" type="range" min="0" max="100" value="45"></label></div>'+
 '<div class="keybed"><div id="keys"></div></div></div><div class="row tips"><span>'+tr('Toque nas teclas ou use','Play the keys or use','Toca las teclas o usa')+' <b>A S D F G H J K</b> · <b>W E T Y U</b></span><span>Z / X · '+octave+'　'+tr('Espaço','Space','Espacio')+' · Sustain</span></div>'+
 '<p id="msg" role="status"></p><details id="sequence"><summary>'+seqTitle+' <span id="length"></span></summary><div class="row"><button id="add">'+tr('Adicionar passo','Add step','Añadir paso')+'</button><button id="remove">'+tr('Remover último','Remove last','Quitar último')+'</button><button id="run">SEQ</button></div><div id="steps"></div><div id="stepEditor" class="row"></div></details>'+
 '<details><summary>'+tr('Como tocar e salvar','Playing and saving','Cómo tocar y guardar')+'</summary><p>'+tr('Comece com o volume baixo. Arraste os controles ou use as setas. Clique duas vezes para restaurar o valor de INIT. Em SEQ, segure uma tecla para disparar os passos. Latch mantém a reprodução. Salve cópias neste navegador ou exporte um arquivo para a Librarian.','Start at a low volume. Drag controls or use the arrow keys. Double-click to restore the INIT value. In SEQ, hold a key to trigger the steps. Latch keeps playback going. Save copies in this browser or export a file for Librarian.','Empieza con el volumen bajo. Arrastra los controles o usa las flechas. Haz doble clic para recuperar el valor INIT. En SEQ, mantén una tecla para disparar los pasos. Latch mantiene la reproducción. Guarda copias en este navegador o exporta un archivo para Librarian.')+'</p></details>'
const storeKey='amber37.beta1.copies'
let saved=[]
try{saved=JSON.parse(localStorage.getItem(storeKey)||'[]').map(checked)}catch{}
let selected=startSlot<64?startSlot:64,raw,p,dirty=false,bypass=false,group=0,stepIndex=0,midiPort
const audio=createAudio(()=>{loadSound();say('')},pos=>{
 document.querySelectorAll('#steps button').forEach((b,i)=>b.classList.toggle('playing',i===pos))
})
const set=(i,n)=>audio.send('set',i,n)
const held=new Map()
const incomingPatch=incoming()
function choices(){
 $('preset').replaceChildren()
 const bank=(title)=>{const b=el('optgroup');b.label=title;$('preset').append(b);return b}
 let b
 for(let i=0;i<64;i++){
  if(i%16===0)b=bank(tr('Banco ','Bank ','Banco ')+label(i)[0])
  b.append(new Option(label(i)+'   '+nameOf(factory[i])+(amberPads.includes(i)?'  ★':''),i))
 }
 b=bank('INIT');b.append(new Option('INIT',64))
 if(saved.length){b=bank(tr('Neste navegador','In this browser','En este navegador'));saved.forEach((a,i)=>b.append(new Option(nameOf(a),65+i)))}
 if(selected<0)$('preset').append(new Option('↗ '+nameOf(raw),-1))
 $('preset').value=selected
}
function loadSound(){
 audio.send('load',p,bypass)
 set(155,+$('press').value/127)
}
function silence(){
 held.clear()
 document.querySelectorAll('#keys .on').forEach(e=>e.classList.remove('on'))
 $('press').value=0;$('at').textContent='0'
 audio.send('stop');set(154,p?.wheel??0);set(155,0);set(156,0)
}
function update(){
 $('name').textContent=(dirty?'* ':'')+p.name
 $('mode').textContent=(selected>=0&&selected<64?label(selected):'AMBER 37')+'  /  '+(p.v[70]?'DUO':'MONO')+(p.xp?'  XP':'')
 $('status').textContent='OCT '+(p.oct>0?'+':'')+p.oct+'   '+p.v[150]+' BPM'+(p.v[100]?(p.v[99]===5?'  SEQ':'  ARP'):'')
 $('down').disabled=p.oct<=-3;$('up').disabled=p.oct>=3
 $('dry').setAttribute('aria-pressed',bypass)
 $('run').setAttribute('aria-pressed',!!p.v[100]&&p.v[99]===5)
 $('length').textContent=p.seq.length+' / 64'
}
function choose(i,a){
 if(p)silence();selected=i;raw=a|| (i<=64?factory[i]:saved[i-65])
 p=patch(raw);dirty=false;stepIndex=0
 $('mod').value=Math.round(p.wheel*127);$('mw').textContent=$('mod').value
 choices();loadSound();update();controls();sequence();say('')
}
$('preset').onchange=e=>choose(+e.target.value)
function move(d){const n=65+saved.length;choose(selected<0?0:(selected+n+d)%n)}
$('prev').onclick=()=>move(-1);$('next').onclick=()=>move(1)
function change(k,v){
 if(k===157)p.drift=v
 else if(k===158)p.xp=!!v
 else p.v[k]=v
 if(k!==158)set(k,v)
 dirty=true;update()
}
const range=(start,n)=>Array.from({length:n},(_,i)=>start+i)
const panels=[
 ['Live',[82,83,84,86,32,35,88,93]],
 ['OSC',[62,63,64,65,66,67,68,69,70,71,157]],
 ['Mix',[72,73,74,75,76,105,77,78,79,80,81]],
 [tr('Filtro','Filter','Filtro'),[82,83,84,85,86,87,32,33,34,35]],
 ['EG', [32,33,34,35,47,48,49,50,...range(36,11),...range(51,11)]],
 ['Mod 1',range(0,16)],['Mod 2',range(16,16)],
 ['ARP / SEQ',[100,99,101,150,95,103,96,102,104,94,97,98]],
 [fx,[147,148,149,141,130,131,132,142,133,143,134,135,136,144,145,146,137,138,139,140]],
 [tr('Teclas','Keys','Teclas'),[70,71,88,93,89,90,91,92,106,107,108,109,110,111,158]]
]
const names={32:'Filter A',33:'Filter D',34:'Filter S',35:'Filter R',47:'Amp A',48:'Amp D',49:'Amp S',50:'Amp R',66:'OSC 2 Tune',67:'OSC 2 Beat',72:'OSC 1',73:'Sub',74:'OSC 2',75:'Noise',76:'Feedback',82:'Cutoff',83:tr('Ressonância','Resonance','Resonancia'),84:'MultiDrive',86:'Filter EG',88:'Glide',93:'Glide On',105:'Voice',130:'Chorus Rate',131:'Chorus Depth',132:'Chorus Mix',133:tr('Divisão','Division','División'),134:'Feedback',135:'Tone',136:'Delay Mix',137:'Size',138:'Damp',139:'Pre-delay',140:'Reverb Mix',141:'Delay',142:tr('Tempo','Time','Tiempo'),143:tr('Tempo livre','Free time','Tiempo libre'),144:'Delay LFO',145:'LFO Depth',146:'LFO Wave',147:'Chorus',148:'Delay',149:'Reverb',150:'BPM',157:'OSC Drift',158:'XP'}
const opts={...schema.choices,133:['1/16','1/8T','1/8','1/8.','1/4','1/4.','1/2'],141:['Ping-pong',tr('Analógico','Analog','Analógico')],142:['Sync',tr('Livre','Free','Libre')],146:['Sin','Tri','Ramp','Saw','Sqr','S&H']}
const initial=patch(factory[64])
function format(k,v){
 if(k===66)return Math.round((v-.5)*(p.v[70]&&p.v[71]===1?7200:1400))+' ct'
 if(k===67)return ((v-.5)*7).toFixed(2)+' Hz'
 if(k===143)return (20+Math.round(v*v*(p.v[141]?1180:720)/16129))+' ms'
 if(k===144)return (.05+.01*Math.round(v*v*795/16129)).toFixed(2)+' Hz'
 if(k===157)return v+'%'
 if(k>=130)return v
 return Math.round(v*100)+'%'
}
panels.forEach(([title],i)=>{
 const b=el('button',title)
 b.onclick=()=>{group=i;controls()}
 $('tabs').append(b)
})
function controls(){
 const container=$('params');container.replaceChildren()
 Array.from($('tabs').children).forEach((b,i)=>b.setAttribute('aria-pressed',i===group))
 for(const k of panels[group][1]){
  const title=names[k]||schema.names[k].replace('MOD 1 ','').replace('MOD 2 ','').replace('FILTER EG ','F.').replace('AMP EG ','A.').replace('ARP ','')
  const value=q=>k===157?q.drift:k===158?+q.xp:q.v[k]
  const cell=el('label',null,'control'),cap=el('span',title)
  cell.append(cap)
  const toggle=schema.kind[k]===3||[147,148,149,158].includes(k)
  const input=el(opts[k]?'select':toggle?'button':'input')
  input.id='p'+k;input.setAttribute('aria-label',title)
  if(opts[k]){
   opts[k].forEach((s,i)=>{if(k!==99||i!==4)input.append(new Option(s,i))})
   input.value=value(p);input.onchange=()=>{change(k,+input.value);if(k===141)controls()}
  }else if(toggle){
   function paint(){input.textContent=value(p)?'ON':'OFF';input.setAttribute('aria-pressed',!!value(p))}
   input.onclick=()=>{change(k,1-value(p));paint()}
   paint()
  }else{
   input.type='range';input.min=k===150?40:0;input.max=k===150?240:k===157?100:k>=130?127:1
   input.step=k>=130?1:.0001
   const read=el('output'),knob=el('div',null,'knob')
   function paint(){
    input.value=value(p)
    read.textContent=format(k,value(p));cap.append(read)
    knob.style.setProperty('--angle',(-140+280*(input.value-input.min)/(input.max-input.min))+'deg')
    input.setAttribute('aria-valuetext',read.textContent)
   }
   input.oninput=()=>{change(k,+input.value);paint()}
   input.ondblclick=()=>{change(k,value(initial));paint()}
   knob.onpointerdown=e=>{
    e.preventDefault();knob.setPointerCapture(e.pointerId)
    const y=e.clientY,x=e.clientX,start=+input.value
    knob.onpointermove=m=>{
     input.value=start+(m.clientX-x+y-m.clientY)*(input.max-input.min)/(m.shiftKey?1100:145)
     input.oninput()
    }
   }
   knob.onlostpointercapture=()=>knob.onpointermove=null
   knob.ondblclick=input.ondblclick
   cell.append(knob);paint()
  }
  cell.append(input);container.append(cell)
 }
}
function edited(){return dirty?[...encode(p,raw)]:raw.slice()}
$('export').onclick=()=>saveOne(edited(),selected>=0&&selected<64?selected:startSlot)
$('save').onclick=()=>{
 const n=prompt(tr('Nome da cópia','Copy name','Nombre de la copia'),p.name)
 if(n===null||!short(n))return
 const a=edited();a.fill(0,250,267);[...short(n)].forEach((c,i)=>a[250+i]=c.charCodeAt(0))
 const next=[...saved,a]
 try{localStorage.setItem(storeKey,JSON.stringify(next.map(record)))}catch{return say(tr('Não foi possível salvar. Use Exportar.','Could not save. Use Export.','No se pudo guardar. Usa Exportar.'))}
 saved=next;choose(64+saved.length)
 say(tr('Cópia salva neste navegador.','Copy saved in this browser.','Copia guardada en este navegador.'))
}
$('toLib').onclick=()=>handoff(edited(),selected>=0&&selected<64?selected:startSlot,'librarian')
$('fileOpen').onclick=()=>$('file').click()
$('file').onchange=async e=>{
 try{
  const r=await parseFile(e.target.files[0])
  if(r.format!=='amber37-web-1')throw invalid()
  choose(-1,checked(r))
 }catch{say(tr('Importe um timbre .amber.json. Para bancos, use a Librarian.','Import one .amber.json preset. Use Librarian for banks.','Importa un sonido .amber.json. Usa Librarian para bancos.'))}
 e.target.value=''
}
const noteName=n=>['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B'][n%12]+(Math.floor(n/12)-1)
function sequence(){
 const list=$('steps'),box=$('stepEditor')
 list.replaceChildren();box.replaceChildren()
 update()
 $('add').disabled=p.seq.length>=64;$('remove').disabled=!p.seq.length;$('run').disabled=!p.seq.length
 p.seq.forEach(([n,,kind],i)=>{
  const b=el('button',(i+1)+' · '+(p.muted[i]?'×':kind===1?'–':kind===2?'⌒':noteName(n)))
  b.setAttribute('aria-pressed',i===stepIndex)
  b.onclick=()=>{stepIndex=i;sequence()}
  list.append(b)
 })
 const step=p.seq[stepIndex]
 if(!step)return
 const fields=[tr('Nota','Note','Nota'),'Duo',tr('Tipo','Type','Tipo'),'Velocity',tr('Ligado','Legato','Ligado'),tr('Mudo','Mute','Silencio')]
 fields.forEach((title,i)=>{
  const cell=el('label',title+' '),input=el(i===2?'select':'input')
  if(i<2||i===3){
   input.type='number';input.min=[0,-1,0,1][i];input.max=127;input.value=step[i]
  }else if(i===2){
   ;[fields[0],tr('Pausa','Rest','Pausa'),tr('Ligadura','Tie','Ligadura')].forEach((s,j)=>input.append(new Option(s,j)))
   input.value=step[2]
  }else{input.type='checkbox';input.checked=i===4?!!step[4]:p.muted[stepIndex]}
  input.onchange=()=>{
   if(!input.checkValidity()||input.value===''){sequence();return}
   if(i===5)p.muted[stepIndex]=input.checked
   else step[i]=i===4?+input.checked:+input.value
   commitSeq()
  }
  cell.append(input);box.append(cell)
 })
}
function commitSeq(){dirty=true;silence();loadSound();sequence();controls()}
$('run').onclick=()=>{p.v[100]=+(p.v[99]!==5||!p.v[100]);p.v[99]=5;commitSeq()}
$('add').onclick=()=>{if(p.seq.length<64){stepIndex=p.seq.push([60,-1,0,100,0])-1;p.muted.push(false);commitSeq()}}
$('remove').onclick=()=>{p.seq.pop();p.muted.pop();stepIndex=Math.max(0,p.seq.length-1);commitSeq()}
function expr(id,out,k){
 $(id).oninput=()=>{
  const v=+$(id).value
  $(out).textContent=v
  if(k===154){p.wheel=v/127;dirty=true;update()}
  set(k,v/127)
 }
}
expr('mod','mw',154);expr('press','at',155)
$('volume').oninput=()=>{$('vol').textContent=$('volume').value+'%';audio.volume(+$('volume').value/100)}
$('dry').onclick=()=>{bypass=!bypass;set(151,+bypass);update()}
$('down').onclick=()=>{p.oct=Math.max(-3,p.oct-1);dirty=true;update()}
$('up').onclick=()=>{p.oct=Math.min(3,p.oct+1);dirty=true;update()}
$('panic').onclick=silence
function off(id){
 const key=held.get(id)
 if(!key)return
 held.delete(id)
 if(![...held.values()].some(x=>x.index===key.index))key.btn?.classList.remove('on')
 if(![...held.values()].some(x=>x.note===key.note))audio.send('key',key.note,0)
}
async function on(id,index,velocity=100,midi=false){
 if(held.get(id)?.index===index&&!held.get(id).released)return
 off(id)
 const note=midi?index:48+index+12*p.oct
 const btn=$('keys').children[midi?note-48-12*p.oct:index]
 const key={note,btn,index}
 btn?.classList.add('on');held.set(id,key)
 const ready=await audio.ready()
 if(held.get(id)!==key)return
 if(!ready){off(id);return}
 audio.send('key',note,velocity)
 key.started=performance.now()
 if(key.released)releasePointer(id)
}
// A tap can finish while the browser is still unlocking the audio context.
function releasePointer(id){
 const key=held.get(id)
 if(!key)return
 key.released=true
 if(key.started==null){audio.ready();return}
 const delay=55-(performance.now()-key.started)
 if(delay<=0)off(id)
 else setTimeout(()=>{if(held.get(id)===key)off(id)},delay)
}
let white=0
for(let j=0;j<37;j++){
 const black=[1,3,6,8,10].includes(j%12)
 const b=el('button',j%12===0?noteName(48+j):'',black?'black':'white')
 b.style.left=(white-(black?.31:0))*100/22+'%'
 b.setAttribute('aria-label',noteName(48+j))
 b.onpointerdown=e=>{e.preventDefault();b.setPointerCapture(e.pointerId);on(e.pointerId,j)}
 b.onpointermove=e=>{
  if(!b.hasPointerCapture(e.pointerId))return
  const other=document.elementFromPoint(e.clientX,e.clientY)
  if(other?.parentElement===$('keys'))on(e.pointerId,[...$('keys').children].indexOf(other))
  else off(e.pointerId)
 }
 b.onpointerup=e=>releasePointer(e.pointerId)
 b.onpointercancel=e=>off(e.pointerId)
 b.onlostpointercapture=e=>{if(!held.get(e.pointerId)?.released)off(e.pointerId)}
 b.onkeydown=e=>{if(!e.repeat&&['Enter',' '].includes(e.key)){e.preventDefault();on('focus',j)}}
 b.onkeyup=b.onblur=()=>off('focus')
 $('keys').append(b);if(!black)white++
}
const codes=['KeyA','KeyW','KeyS','KeyE','KeyD','KeyF','KeyT','KeyG','KeyY','KeyH','KeyU','KeyJ','KeyK','KeyO','KeyL']
window.addEventListener('keydown',e=>{
 if(e.key==='Escape')return silence()
 if(e.defaultPrevented||e.altKey||e.metaKey||e.ctrlKey||e.repeat||e.target.matches('input[type=text],input[type=number],select,textarea')||$('confirm').open)return
 if(e.code==='Space'&&e.target.tagName!=='BUTTON'){e.preventDefault();set(156,1)}
 if(e.code==='KeyZ')$('down').click()
 if(e.code==='KeyX')$('up').click()
 const j=codes.indexOf(e.code);if(j>=0)on(e.code,12+j)
})
window.addEventListener('keyup',e=>{off(e.code);if(e.code==='Space')set(156,0)})
window.addEventListener('blur',silence)
window.addEventListener('pagehide',silence)
function midiEvent({data:[s,a,b]}){
 const code=s>>4,id='m'+(s&15)+'-'+a
 if(code===9&&b)on(id,a,b,true)
 if(code===8||code===9&&!b)off(id)
 if(code===14)set(153,((b<<7)+a-8192)/8192)
 if(code===11&&a===64)set(156,+(b>=64))
 if(code===11&&a===1){$('mod').value=b;$('mod').oninput()}
 if(code===13){$('press').value=a;$('press').oninput()}
 if(code===11&&[120,123].includes(a))silence()
 if(code===12&&a<64)choose(a)
}
$('midi').onclick=async()=>{
 try{
  if(!navigator.requestMIDIAccess)throw Error()
  await audio.ready()
  const access=await navigator.requestMIDIAccess({sysex:false})
  const select=$('ports')
  function refresh(){
   const ports=[...access.inputs.values()].filter(x=>x.state==='connected')
   if(midiPort&&!ports.includes(midiPort)){midiPort.onmidimessage=null;midiPort=null;silence()}
   select.hidden=false
   select.replaceChildren(new Option('MIDI OFF',''),...ports.map(x=>new Option(x.name,x.id)))
   select.value=midiPort?.id||''
   say(ports.length?tr('Selecione a entrada MIDI.','Choose a MIDI input.','Elige una entrada MIDI.'):tr('Nenhuma entrada MIDI.','No MIDI input.','Sin entradas MIDI.'))
  }
  access.onstatechange=refresh;refresh()
  select.onchange=()=>{silence();if(midiPort)midiPort.onmidimessage=null;midiPort=access.inputs.get(select.value);if(midiPort)midiPort.onmidimessage=midiEvent;say('')}
 }catch{say(tr('Para MIDI, use Chrome ou Edge via HTTPS ou localhost.','For MIDI use Chrome or Edge over HTTPS or localhost.','Para MIDI usa Chrome o Edge por HTTPS o localhost.'))}
}
const ctx=$('scope').getContext('2d'),signal=new Float32Array(1024)
function draw(){
 audio.waveform(signal)
 ctx.clearRect(0,0,512,72);ctx.beginPath()
 for(let x=0;x<512;x++)ctx.lineTo(x,36-signal[2*x]*120)
 ctx.strokeStyle='#162e44';ctx.lineWidth=2;ctx.stroke()
 requestAnimationFrame(draw)
}
if(location.hash.startsWith('#patch='))history.replaceState(null,'',location.pathname+location.search)
choose(incomingPatch?-1:selected,incomingPatch)
for(const a of $('langs').children)a.onclick=()=>{
 const u=new URL(a.href)
 u.searchParams.set('slot',selected>=0&&selected<=64?selected:startSlot)
 if(dirty||selected<0||selected>64){
  const data=edited()
  u.hash='patch='+encoded(data)+'&crc='+hash(data)
 }
 a.href=u.href
}
draw()
