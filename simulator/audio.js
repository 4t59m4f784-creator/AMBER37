// SPDX-License-Identifier: GPL-3.0-only
// Same 44.1 kHz engine in the worklet and the fallback for local HTTP previews.
function renderer(binary,rate,position){
 const w=new WebAssembly.Instance(new WebAssembly.Module(binary)).exports
 w._initialize?.();w.init()
 const mem=new Float32Array(w.memory.buffer)
 let offset=0,cursor=128,last=-2,phase=0,l=0,r=0
 function receive([op,a,b]){
  if(op==='load'){
   w.stop()
   for(const k in a.v)w.control(+k,a.v[k])
   w.load()
   a.seq.forEach((s,i)=>w.step(i,...s))
   w.sequence(a.seq.length)
   a.muted?.forEach((muted,i)=>{if(muted)w.mute(i)})
   w.control(157,a.drift);w.control(154,a.wheel)
   w.control(152,80);w.control(151,+b)
  }else if(op==='key')w.play(a,b)
  else if(op==='set')w.control(a,b)
  else if(op==='stop')w.stop()
  if(op==='stop'||op==='load'){cursor=128;phase=l=r=0}
 }
 function block(){
  offset=w.render()>>>2;cursor=0
  const step=w.position()
  if(last!==step){position(step);last=step}
 }
 function fill(left,right){
  const ratio=44100/rate
  for(let i=0;i<left.length;i++){
   if(cursor===128)block()
   if(ratio===1){
    left[i]=mem[offset+cursor];right[i]=mem[offset+128+cursor++]
   }else{
    left[i]=l+(mem[offset+cursor]-l)*phase
    right[i]=r+(mem[offset+128+cursor]-r)*phase
    phase+=ratio
    while(phase>=1){
     if(cursor===128)block()
     l=mem[offset+cursor];r=mem[offset+128+cursor++];phase--
    }
   }
  }
 }
 return {fill,receive}
}
function registerVoice(){
 class AmberVoice extends AudioWorkletProcessor {
  constructor(opts){
   super()
   this.renderer=renderer(opts.processorOptions.binary,sampleRate,i=>this.port.postMessage(i))
   this.port.onmessage=e=>this.renderer.receive(e.data)
  }
  process(_,out){this.renderer.fill(...out[0]);return true}
 }
 registerProcessor('amber37',AmberVoice)
}
function createAudio(onReady,position){
 let context,pending,node,analyser,level,send,volume=.45
 async function start(){
  try{context=new AudioContext({sampleRate:44100,latencyHint:'interactive'})}
  catch{context=new AudioContext()}
  await context.resume()
  if(context.audioWorklet){
   const url=URL.createObjectURL(new Blob([renderer.toString(),'\n(',registerVoice.toString(),')()'],{type:'text/javascript'}))
   try{
    await context.audioWorklet.addModule(url)
    node=new AudioWorkletNode(context,'amber37',{numberOfInputs:0,numberOfOutputs:1,outputChannelCount:[2],processorOptions:{binary}})
    node.port.onmessage=e=>position(e.data)
    send=m=>node.port.postMessage(m)
   }catch{node=null}
   finally{URL.revokeObjectURL(url)}
  }
  if(!node){
   const voice=renderer(binary,context.sampleRate,position)
   node=context.createScriptProcessor(1024,0,2)
   node.onaudioprocess=({outputBuffer:b})=>voice.fill(b.getChannelData(0),b.getChannelData(1))
   send=voice.receive
  }
  level=context.createGain();level.gain.value=volume
  analyser=context.createAnalyser();analyser.fftSize=1024
  node.connect(level).connect(analyser).connect(context.destination)
  onReady()
 }
 return {
  async ready(){
   if(context&&context.state!=='running')context.resume().catch(()=>{})
   if(!pending)pending=start().catch(e=>{pending=send=node=null;context?.close();context=null;throw e})
   try{await pending;return true}catch{say(tr('Não foi possível iniciar o áudio. Toque novamente.','Could not start audio. Tap again.','No se pudo iniciar el audio. Vuelve a tocar.'));return false}
  },
  send(...m){send?.(m)},
  waveform(data){analyser?.getFloatTimeDomainData(data)},
  volume(v){volume=v;level?.gain.setTargetAtTime(v,context.currentTime,.01)}
 }
}
