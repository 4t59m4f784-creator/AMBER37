// SPDX-License-Identifier: GPL-3.0-only
'use strict'
function wire(){
 function crc(a){
  let c=-1
  for(const x of a){c^=x;for(let j=0;j<8;j++)c=(c>>>1)^((c&1)?0xedb88320:0)}
  return ~c>>>0
 }
 const hash=a=>crc(a).toString(16).padStart(8,'0')
 function sign(a){
  let s=crc(a)
  for(let k=0;k<5;k++){a.push(s&127);s>>>=7}
  return Uint8Array.from([240,...a,247])
 }
 function frame(op,slot,token,raw){
  let a=[125,65,77,66,37,2,op,slot,token]
  if(!Number.isInteger(slot)||slot<0||slot>127||![0,1,2,3].includes(op))throw Error(tr('Endereço inválido','Invalid address','Dirección incorrecta'))
  if(op===3){
   if(raw?.length!==452)throw Error(tr('Tamanho inválido','Invalid length','Tamaño incorrecto'))
   for(let j=0;j<raw.length;){
    const h=a.length;a.push(0)
    for(let k=0;k<7&&j<raw.length;k++,j++){a[h]|=(raw[j]>>7)<<k;a.push(raw[j]&127)}
   }
  }
  return sign(a)
 }
 function read(d,op,slot,token){
  if(![240,125,65,77,66,37,2,64+op,slot,token].every((v,i)=>v===d[i]))return
  if(d.length<17||d.at(-1)!==247||!sign(Array.from(d.slice(1,-6))).every((x,i)=>x===d[i]))throw Error(tr('CRC inválido','Invalid CRC','CRC incorrecto'))
  const status=d[10]
  if(op===1&&(status===1||status===2))return {empty:true,pilot:status===2}
  if(status)throw Error(({3:tr('Dados rejeitados','Data rejected','Datos rechazados'),4:tr('Amber 37 ocupado. Pare as notas e saia de SAVE ou REC.','Amber 37 busy. Stop playing and exit SAVE or REC.','Amber 37 ocupado. Suelta las teclas y sal de SAVE o REC.'),5:tr('Erro de leitura ou gravação na memória','Memory read or write error','Error de lectura o escritura')})[status]||tr('Resposta inválida','Invalid reply','Respuesta no válida'))
  if(op===0){
   if(d[11]!==76||d[12]!==1||!(d.length===19||d.length===20&&d[13]===1))throw Error(tr('Versão incompatível','Incompatible version','Versión incompatible'))
   return {family:d.length===20?"FM-1":"SMK-37"}
  }
  if(op===3&&d.length===17)return true
  if(d.length!==534)throw Error(tr('Resposta incompleta','Incomplete reply','Respuesta incompleta'))
  const raw=new Uint8Array(452)
  for(let j=11,i=0;i<452;){
   const h=d[j++];for(let k=0;k<7&&i<452;k++)raw[i++]=d[j++]|(((h>>k)&1)<<7)
  }
  return {raw:Array.from(raw)}
 }
 return {frame,read,hash,sign}
}
if(typeof module!=='undefined')module.exports=wire
