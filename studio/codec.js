// SPDX-License-Identifier: GPL-3.0-only
'use strict'
function amberCodec(schema){
 const {init,max,kind}=schema
 const label=i=>'ABCDEFGH'[i>>4]+String(1+i%16).padStart(2,'0')
 const sane=(v,limit,min=0,int=true)=>{if(!Number.isFinite(v)||v<min||v>limit||(int&&!Number.isInteger(v)))throw Error(tr('Valor fora da faixa ','Out of range ','Fuera de rango ')+v);return v}
 const short=s=>s.normalize('NFD').replace(/[\u0300-\u036f]/g,'').replace(/[^ -~]/g,' ').trim().slice(0,16)
 function encode(p,base){
  const a=new Uint8Array(base||452),dv=new DataView(a.buffer),v=p.v
  a.fill(0,250,267);a.fill(0,268)
  const word=(i,n)=>dv.setUint16(i*2,n,true)
  for(let i=0;i<112;i++)word(i,Math.round(65535*sane(v[i],max[i],0,kind[i]>=2)/max[i]))
  const bit=(i,lo)=>a[i*2]=lo
  word(116,0x7642);word(117,sane(v[150],240,40))
  for(let i=0;i<11;i++)a[238+i]=sane(v[130+i],i===3?6:127)
  a[249]=[147,148,149].reduce((m,k)=>m|(sane(v[k],1)<<(k-147)),0)
  if(v[141]||v[142]){
    a[249]|=sane(v[141],1)*128+sane(v[142],1)*64
    ;[78,77,79,80].forEach((k,i)=>bit(k,sane(v[143+i],i===3?5:127)))
  }
  bit(68,1+Math.round(127*sane(p.wheel??0,1,0,false)))
  const drift=sane(p.drift??100,100)
  if(drift<100)bit(69,100-drift)
  if(p.xp!==false)bit(70,0x67)
  bit(81,160+8*(v[99]<4?v[99]:sane(p.arp??0,3))+sane(p.oct??0,3,-3)+3)
  const name=short(p.name)
  for(let i=0;i<name.length;i++)a[250+i]=name.charCodeAt(i)
  if(!Array.isArray(p.seq)||p.seq.length>64||v[99]===4)throw Error(tr('Sequência inválida','Invalid sequence','Secuencia no válida'))
  p.seq.forEach(([n,d,k,vel,link],i)=>{
   sane(n,127);sane(d,127,-1);sane(k,2);sane(vel,127,1);sane(link,1)
   let z=k?k:n|((d<0?n:d)<<7)|(vel<<14)
   if(p.muted?.[i]&&k!==1)z|=1<<21
   z|=link<<22
   for(let b=0;b<23;b++)a[268+((23*i+b)>>3)]|=((z>>b)&1)<<((23*i+b)&7)
  })
  return a
 }
 function decode(a){
  if(a.length!==452)throw Error(tr('Tamanho inválido','Invalid length','Tamaño incorrecto'))
  const v={...init.v},seq=[],muted=[],d=new DataView(a.buffer,a.byteOffset,a.byteLength)
  for(let i=0;i<112;i++){
   const x=d.getUint16(i*2,true)*max[i]/65535
   v[i]=kind[i]>=2?Math.round(x):x
  }
  for(let i=0;i<11;i++)v[130+i]=a[238+i]
  const m=a[249]
  for(let i=0;i<3;i++)v[147+i]=(m>>i)&1
  v[141]=m>>7;v[142]=(m>>6)&1
  if(m&192)[78,77,79,80].forEach((k,i)=>v[143+i]=a[k*2])
  if(d.getUint16(232,true)===0x7642)v[150]=d.getUint16(234,true)
  for(let i=0;i<64;i++){
   let z=0
   for(let b=0;b<23;b++)z|=((a[268+((23*i+b)>>3)]>>((23*i+b)&7))&1)<<b
   if(!z)break
   const n=z&127,n2=(z>>7)&127,vel=(z>>14)&127
   seq.push([vel?n:60,vel&&n!==n2?n2:-1,vel?0:(n===2?2:1),vel||100,z>>22])
   muted.push(!!(z&(1<<21)))
  }
  const tag=a[162],has=(tag&224)===160&&(tag&7)<7
  return {v,seq,muted,drift:a[138]<=100?100-a[138]:100,name:String.fromCharCode(...a.slice(250,266)).split('\0')[0].trimEnd(),wheel:a[136]>0&&a[136]<=128?(a[136]-1)/127:0,xp:a[140]===103,oct:has?(tag&7)-3:0,arp:has?(tag>>3)&3:0}
 }
 return {encode,decode,short,label}
}
if(typeof module!=='undefined')module.exports=amberCodec
