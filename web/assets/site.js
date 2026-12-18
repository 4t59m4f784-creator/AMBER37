'use strict'
const locale=['pt-BR','en','es'].indexOf(document.documentElement.lang)
const local=(...choices)=>choices[locale]??choices[0]
document.querySelectorAll('.langs a')[locale]?.setAttribute('aria-current','page')
const by=id=>document.getElementById(id)
const views=[['estudio',local("Branco · Nogueira", "White · Walnut", "Blanco · Nogal")],['vermelho',local("Vermelho · Bancada", "Red · Bench", "Rojo · Banco de pruebas")],['preto',local("Preto · Estudo", "Black · Study", "Negro · Estudio")],['grafite',local("Grafite · Conceito", "Graphite · Concept", "Grafito · Concepto")]]
let view=0
function gallery(d){
 view=(view+d+views.length)%views.length
 by('portrait').src='assets/'+views[view][0]+'.png'
 by('portrait').alt=local("Ilustração do SMK · ", "SMK illustration · ", "Ilustración del SMK · ")+views[view][1]
 by('portrait').style.objectFit=view?'contain':'cover'
 by('viewname').textContent='0'+(view+1)+' / 04   '+views[view][1]
}
by('after').onclick=()=>gallery(1)
by('before').onclick=()=>gallery(-1)
let detail=false
by('altview').onclick=()=>{
 detail=!detail;by('fm').src='assets/fm1'+(detail?'-pfm':'')+'.png'
 by('altview').textContent=detail?local("Ver módulo ↙", "View module ↙", "Ver módulo ↙"):local("Ver painel ↗", "View panel ↗", "Ver panel ↗")
}

// One transport at a time across the page.
const transports=[]
const solo=owner=>transports.forEach(t=>{if(t!==owner)t.pause()})
function icon(button,running,name){
 button.querySelector('use').setAttribute('href',running?'#pause':'#start')
 button.setAttribute('aria-label',(running?local("Pausar ", "Pause ", "Pausar "):local("Ouvir ", "Play ", "Escuchar "))+name)
}
const stamp=t=>'0:'+Math.floor(t).toString().padStart(2,'0')
const elapsed=(now,duration)=>stamp(now)+' / '+stamp(Math.round(duration))

function preset(section){
 const {seconds,peaks}=excerpts[section.dataset.take]
 const get=s=>section.querySelector(s), audio=get('audio'), button=get('.play')
 const position=get('input'),canvas=get('canvas'),labels=section.querySelectorAll('.halves button')
 const title=get('h3').textContent, clock=get('time'),status=get('[role=status]')
 const ctx=canvas.getContext('2d'),style=getComputedStyle(section)
 const colors=['--bar','--gold','--a','--b'].map(k=>style.getPropertyValue(k))
 const peak=Math.max(...peaks)
 let raf,bars=[],width,height
 transports.push(audio)
 position.max=seconds
 function resize(){
  const dpr=window.devicePixelRatio||1
  width=canvas.clientWidth;height=canvas.clientHeight
  canvas.width=width*dpr;canvas.height=height*dpr
  ctx.scale(dpr,dpr)
  const count=Math.max(2,Math.min(peaks.length,2*Math.floor(width/7)))
  bars=Array.from({length:count},(_,i)=>{
   const max=Math.max(...peaks.slice(Math.floor(i*peaks.length/count),Math.floor((i+1)*peaks.length/count)))
   return Math.max(2,max/peak*(height-2))
  })
  paint()
 }
 function paint(){
  const t=audio.ended?0:audio.currentTime,f=t/seconds,side=Number(f>=.5)
  clock.textContent=elapsed(t,seconds)
  position.value=t
  position.setAttribute('aria-valuetext',labels[side].textContent+', '+stamp(t))
  labels.forEach((b,i)=>b.classList.toggle('active',i===side))
  ctx.clearRect(0,0,width,height)
  const step=width/bars.length
  bars.forEach((h,i)=>{
   const j=Number(i>=bars.length/2)
   ctx.fillStyle=colors[j+(i*step<width*f?2:0)]
   ctx.globalAlpha=i*step<width*f?1:.72
   ctx.fillRect(i*step+.65,(height-h)/2,step-1.3,h)
  })
  ctx.globalAlpha=1
  if(f>0){ctx.fillStyle=style.color;ctx.fillRect(width*f,0,2,height)}
 }
 function loop(){
  paint()
  if(!audio.paused)raf=requestAnimationFrame(loop)
 }
 async function play(){
  solo(audio)
  status.textContent=''
  try{await audio.play()}catch(e){
   if(e.name!=='AbortError')status.textContent=local("Não foi possível abrir a gravação.", "Unable to open recording.", "No se pudo abrir la grabación.")
  }
 }
 audio.onplay=()=>{icon(button,true,title);cancelAnimationFrame(raf);loop()}
 audio.onpause=()=>{icon(button,false,title);cancelAnimationFrame(raf);paint()}
 audio.onended=()=>{audio.currentTime=0;paint()}
 button.onclick=()=>audio.paused?play():audio.pause()
 labels.forEach((b,i)=>b.onclick=()=>{audio.currentTime=i*seconds/2;play()})
 position.oninput=()=>{audio.currentTime=+position.value;paint()}
 new ResizeObserver(resize).observe(canvas)
 resize()
}
document.querySelectorAll('.duet').forEach(preset)
document.querySelector('.intro .cta').onclick=()=>{
 if(by('timbres').querySelector('audio').paused)by('timbres').querySelector('.play').click()
}

// Both tracks share a sample clock. Load only the selected pair, also on file://.
const recordings=new Map(), decoded=new Map()
window.receivePair=(key,a,b)=>recordings.set(key,[a,b])
function loadPair(key){
 if(!decoded.has(key)){
  const loaded=new Promise((resolve,reject)=>{
   const script=document.createElement('script')
   script.src='assets/escuta/'+key+'.js'
   script.onload=()=>{script.remove();resolve(recordings.get(key))}
   script.onerror=()=>{script.remove();reject(Error(key))}
   document.head.append(script)
  }).then(pair=>Promise.all(pair.map(wav=>
   ctx.decodeAudioData(Uint8Array.from(atob(wav),c=>c.charCodeAt(0)).buffer)
  ))).then(pair=>{recordings.delete(key);return pair})
  decoded.set(key,loaded.catch(error=>{decoded.delete(key);throw error}))
 }
 return decoded.get(key)
}
const gestures={
 'morph1':local("O OSC 1 vai da onda triangular ao pulso estreito e volta.", "OSC 1 moves from triangle to narrow pulse and back.", "El OSC 1 pasa de una onda triangular a un pulso estrecho y vuelve."),
 'filter-64':local("O filtro fecha e abre com a ressonância em 50%.", "The filter closes and opens at 50% resonance.", "El filtro se cierra y se abre con la resonancia al 50%."),
 'res':local("Com o cutoff fixo, a ressonância vai de zero ao máximo e volta.", "At a fixed cutoff, resonance rises from zero to maximum and back.", "Con el cutoff fijo, la resonancia sube de cero al máximo y vuelve.")
}
const trials=document.querySelectorAll('.trials button'),sources=document.querySelectorAll('.sources button')
const plot=by('plot'),scrub=by('scrub'),listen=by('listen'),hint=by('hint'),tip=hint.textContent
let key='morph1',side=0,ctx,offset=0,started=0,voices=[],version=0,pending=false,frame
const duration=()=>excerpts[key].seconds
const current=()=>voices.length?Math.max(0,Math.min(duration(),ctx.currentTime-started)):offset
const ab={pause:()=>{offset=current();stop();hint.textContent=tip;tick()}}
transports.push(ab)
function stop(){
 version++
 cancelAnimationFrame(frame)
 for(const {node,gain} of voices){
  node.onended=null
  node.stop()
  node.disconnect()
  gain.disconnect()
 }
 pending=false
 voices=[]
 icon(listen,false,local("comparação", "comparison", "comparación"))
}
function tick(){
 const t=current()
 scrub.value=t
 by('clock').textContent=elapsed(t,duration())
 by('cursor')?.setAttribute('transform','translate('+(36+(plot.clientWidth-46)*t/duration())+' 0)')
 if(voices.length)frame=requestAnimationFrame(tick)
}
async function start(){
 solo(ab);stop()
 const session=version
 pending=true
 icon(listen,true,local("comparação", "comparison", "comparación"))
 hint.textContent=local("Carregando áudio…", "Loading audio…", "Cargando audio…")
 try{
  ctx??=new AudioContext()
  await ctx.resume()
  if(session!==version)return
  const tracks=await loadPair(key)
  if(session!==version)return
  if(offset>=duration()-.005)offset=0
  const at=ctx.currentTime+.015
  started=at-offset
  tracks.forEach((buffer,j)=>{
   const node=ctx.createBufferSource(),gain=ctx.createGain()
   node.buffer=buffer;gain.gain.value=Number(side===j)
   node.connect(gain).connect(ctx.destination)
   if(!j)node.onended=()=>{if(session===version){stop();offset=0;tick()}}
   voices.push({node,gain})
   node.start(at,offset)
  })
  pending=false;hint.textContent=tip;tick()
 }catch(error){
  if(session===version){stop();hint.textContent=local("Falha ao abrir o áudio. Tente de novo.", "Could not load audio. Try again.", "No se pudo cargar el audio. Inténtalo de nuevo.")}
 }
}
listen.onclick=()=>{if(pending||voices.length){ab.pause();hint.textContent=tip}else start()}
scrub.oninput=()=>{offset=+scrub.value;if(voices.length)start();else tick()}
sources.forEach((b,i)=>b.onclick=()=>{
 side=i
 sources.forEach((button,j)=>{
  button.setAttribute('aria-pressed',i===j)
  if(voices[j]){
   const g=voices[j].gain.gain, at=ctx.currentTime
   g.cancelScheduledValues(at)
   g.setValueAtTime(g.value,at)
   g.linearRampToValueAtTime(Number(i===j),at+.012)
  }
 })
})
function graph(){
 const w=plot.clientWidth,h=plot.clientHeight
 const x=t=>36+(w-46)*t/duration(),y=db=>10-db*(h-40)/70
 let svg=''
 for(let db=0;db>=-70;db-=10){
  svg+='<path d="M36 '+y(db)+' H'+(w-10)+'" stroke="#ffffff22"/><text text-anchor="end" x="27" y="'+(y(db)+4)+'">'+db+'</text>'
 }
 for(let t=0;t<duration();t+=2)svg+='<text text-anchor="middle" x="'+x(t)+'" y="'+(h-6)+'">'+t+' s</text>'
 for(const j of [1,0]){
  const points=excerpts[key].curves[j].map((v,i)=>x(.04+.02*i).toFixed(2)+','+y(v).toFixed(2)).join(' ')
  svg+='<polyline points="'+points+'" fill="none" stroke-linejoin="round" stroke-width="2.5" '+(j?'stroke="#ffb13a"':'stroke="#c1e5f9" stroke-dasharray="6 4"')+'/>'
 }
 plot.innerHTML='<g font-family="monospace" font-size="12" fill="#ccc7bc">'+svg+'</g><path id="cursor" d="M0 8V'+(h-29)+'" stroke="white" opacity=".8"/>'
 plot.setAttribute('aria-label',gestures[key]+local(" Nível RMS ao longo do tempo. Sub 37 em azul tracejado e Amber 37 em âmbar.", " RMS level over time. Dashed blue for Sub 37 and amber for Amber 37.", " Nivel RMS en el tiempo. Sub 37 en azul discontinuo y Amber 37 en ámbar."))
 cancelAnimationFrame(frame);tick()
}
function selectTrial(id){
 stop();key=id;offset=0
 trials.forEach(b=>b.setAttribute('aria-pressed',b.dataset.id===key))
 by('gesture').textContent=gestures[key]
 hint.textContent=tip;scrub.max=duration()
 graph()
}
trials.forEach(b=>b.onclick=()=>{if(b.dataset.id!==key)selectTrial(b.dataset.id)})
new ResizeObserver(graph).observe(plot)
selectTrial(key)
