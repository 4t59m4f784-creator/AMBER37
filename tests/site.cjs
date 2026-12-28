// SPDX-License-Identifier: GPL-3.0-only
// Run from the repository root. All MIDI calls are simulated.
const fs = require('node:fs'), assert = require('node:assert/strict')
const {pathToFileURL} = require('node:url')
const {chromium} = require('playwright')
;(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME||undefined,headless:true,args:['--allow-file-access-from-files','--mute-audio','--disable-background-networking']})
 try{
 const page=await browser.newPage(), errors=[]
 await page.addInitScript(()=>Object.defineProperty(navigator,'requestMIDIAccess',{configurable:true,value:async()=>({inputs:new Map(),outputs:new Map()})}))
 page.on('pageerror',e=>errors.push(e.message))
 page.on('requestfailed',r=>{
  const why=r.failure()?.errorText
  // Chrome cancels media byte-range requests on seeks. Playback is tested separately.
  if(why==='net::ERR_ABORTED'&&r.resourceType()==='media')return
  errors.push([r.url().slice(-55),why])
 })
 await page.route('**/downloads/*.fwsc',route=>route.fulfill({path:'web/downloads/'+route.request().url().split('/').pop()}))
 const open=async file=>{await page.goto(pathToFileURL('web/'+file.split('?')[0]).href+(file.includes('?')?'?'+file.split('?')[1]:''));await page.waitForTimeout(100)}
 for (const [lang,file] of [['pt','index'],['en','en'],['es','es']]){
  for(const path of [file+'.html','manual/index.html?lang='+lang,'install/index.html?lang='+lang]){
   await open(path)
   assert.equal((await page.locator('html').getAttribute('lang')).slice(0,2),lang)
   for(const width of [1440,390]){
    await page.setViewportSize({width,height:900})
    const extra=await page.evaluate(()=>document.documentElement.scrollWidth-innerWidth)
    if(extra>1)errors.push([path,width,extra])
   }
   const urls=await page.evaluate(()=>[...document.links].map(a=>a.href).filter(x=>x.startsWith('file:')))
   for(const url of urls)assert.ok(fs.existsSync(new URL(url)),url)
   if(path===file+'.html'){
    assert.equal(await page.locator('.duet').count(),3)
    await page.click('#after')
    await page.click('#before')
    if(lang==='pt'){
     await page.screenshot({path:'scratch/mobile.png'})
     await page.setViewportSize({width:1360,height:840})
     await page.screenshot({path:'scratch/home.png'})
     for(let j=0;j<3;j++){
      const duet=page.locator('.duet').nth(j)
      await duet.locator('.play').click()
      await page.waitForFunction(i=>document.querySelectorAll('audio')[i].currentTime>.1,j,{timeout:5000})
      const a=duet.locator('audio')
      await a.evaluate(el=>el.currentTime=el.duration/2-.3)
      await page.waitForFunction(i=>{
       const el=document.querySelectorAll('audio')[i]
       return el.currentTime>el.duration/2+.1&&!el.error&&el.closest('.duet').querySelectorAll('.halves button')[1].classList.contains('active')
      },j,{timeout:5000})
      await duet.locator('.play').click()
     }
     for(const id of ['morph1','filter-64','res']){
      await page.click('[data-id="'+id+'"]')
      await page.click('#listen')
      await page.waitForFunction(()=>voices.length===2,null,{timeout:5000})
      await page.locator('.sources button').last().click()
      await page.click('#listen')
     }
    }
   }else if(path.startsWith('manual'))assert.ok((await page.locator('article').innerText()).length>1100)
   else{
    assert.doesNotMatch(await page.innerText('body'),/experimental/i)
    assert.match(await page.innerText('#manual'),/MFLASHER-UPDATE/)
    assert.match(await page.innerText('#recovery'),/Backups/)
    assert.equal(await page.locator('#manualSums').getAttribute('href'),'../downloads/mflasher/SHA256SUMS')
    assert.equal(await page.locator('a[href$="-UPDATE.fwsc"]').count(),3)
    const rows=page.locator('#links tr')
    assert.deepEqual(await rows.locator('td:first-of-type').allTextContents(),['016','016','015'])
    for(const [id,kind] of [['links','FACTORY'],['updates','UPDATE']]){
     const group=page.locator('#'+id+' tr')
     assert.equal(await group.count(),3)
     assert.doesNotMatch(await group.evaluateAll(rs=>rs.map(r=>r.innerText).join(' ')),/\b\d{5}\b/)
     for(const [i,key] of ['pro','elite','fm1'].entries()){
      const link=group.nth(i).locator('a')
      const target=kind==='FACTORY'?'Amber37-Beta3-'+key+'-FACTORY.fwsc':'mflasher/Amber37-Beta3-'+key+'-MFLASHER-UPDATE.fwsc'
      assert.equal(await link.getAttribute('href'),'../downloads/'+target)
      assert.equal(await link.getAttribute('download'),target.split('/').pop())
      assert.ok((await link.innerText()).includes(kind))
     }
    }
    assert.equal(await page.locator('#checksums').getAttribute('href'),'../downloads/SHA256SUMS')
    assert.equal(await page.locator('#links #checksums').count(),0)
    await page.click('#find')
    assert.equal(await page.isEnabled('#write'),false)
   }
  }
  console.log(lang,'ok')
 }
 await page.setViewportSize({width:1280,height:930})
 await open('install/index.html')
 await page.screenshot({path:'scratch/installer.png'})
 console.log(await page.evaluate(async()=>{
  function check(ok,why){if(!ok)throw Error(why)}
  const fails=f=>{try{f()}catch{return true}return false}
  const ids=text=>({text,model:text.split('_')[0]})
  const stock=model=>packages.find(m=>m.kind==='FACTORY'&&m.name===model).origins[0]
  const port={name:'SMK-37 Pro'}, other={name:'Moog Sub 37'}
  const mock=inputs=>new Updater({inputs,outputs:[port]},()=>{})
  check(await mock([other]).find()===null,'Moog')
  check(await mock([port,port]).find().then(()=>false,e=>e.code==='ambiguous'),'ambiguous')
  const winNames=(direction,model)=>[model,...[2,3].map(i=>'MIDI'+direction+i+' ('+model+')')]
  const paired=ports=>portPairs({inputs:ports,outputs:ports})
  for(const model of ['SMK-37 Pro','SMK-37 Elite']){
   const names=['MCP','Master','Private'].map(role=>model+' -'+role)
   const mac=names.map(name=>({name}))
   check(paired(mac)[0].input===mac[2],'Private after MCP/Master')
   const win=portPairs({inputs:winNames('IN',model).map(name=>({name})),outputs:winNames('OUT',model).reverse().map(name=>({name}))})
   check(win.map(p=>p.cable).join()==='1,2,3'&&win[0].input.name===model&&win[1].output.name==='MIDIOUT2 ('+model+')','Windows stock')
   const linux=[3,1,2].map(i=>({name:model+' MIDI '+i}))
   check(paired(linux)[0].input===linux[1],'Linux MIDI 1')
   for(const extra of [mac[2],{name:'FM-1'},{name:'2- '+model+' -Private'}]){
    check(fails(()=>paired([...mac,extra])),'second device')
   }
   for(const mixed of [[{name:model},...mac],[model,model+' 2',model+' 3'].map(name=>({name}))]){
    const manual=paired(mixed)
    check(manual.length===mixed.length&&manual.every(p=>!p.auto),'ambiguous labels require choice')
   }
   const alias=portPairs({inputs:[{name:model},{name:'MIDIIN2 (2- '+model+')'}],
     outputs:[{name:'MIDIOUT2 (2- '+model+')'},{name:model}]})
   check(alias.length===2&&!alias.some(p=>p.auto)&&alias[1].output.name.startsWith('MIDIOUT2'),'Windows aliases')
   check(fails(()=>portPairs({inputs:[{name:model}],outputs:[{name:'2- '+model}]})),'never pair across aliases')
   const extra={name:'USB Composite Device'}
   check(paired([...mac,extra]).length===3 && portPairs({inputs:mac,outputs:[...mac,extra]})[0].auto,'ignore unrelated composite')
   const sent=[]
   const inputs=names.map(name=>({name,open:async()=>{}}))
   const outputs=names.map(name=>({name,open:async()=>{},send:bytes=>{
    sent.push([name,bytes])
    const id=[0,0x59,0x11,0,0,0,...new TextEncoder().encode(stock(model))]
    while(id.length<34)id.push(0)
    inputs[2].onmidimessage({data:[240,...pack7(id),247]})
   }})).reverse()
   const d=await new Updater({inputs,outputs}).find()
   check(d?.id.text===stock(model)&&sent.length===1&&sent[0][0]===names[2]&&sent[0][1]===HS_QUERY,'Private handshake only')
   d.link.close()
   check(await new Updater({inputs,outputs:outputs.concat(outputs)}).find().then(()=>false,e=>e.code==='ambiguous')&&sent.length===1,'duplicate outputs')
  }
  const query=(model=stock(port.name))=>{
   const id=[0,0x59,0x11,0,0,0,...new TextEncoder().encode(model)]
   while(id.length<34)id.push(0)
   return {data:[240,...pack7(id),247]}
  }
  const openPort=name=>({name,open:async()=>{}})
  const inputs=winNames('IN',port.name).map(openPort)
  const sent=[]
  const outputs=winNames('OUT',port.name).map((name,i)=>({...openPort(name),send(bytes){
   sent.push([name,bytes])
   if(i===1)inputs[i].onmidimessage(query())
  }}))
  const usb={inputs,outputs}
  const found=await new Updater(usb).find()
  check(found?.id.text===stock(port.name)&&found.pair.cable==='2'&&sent.length===3&&sent.every(a=>a[1]===HS_QUERY),'silent first cable')
  found.link.close()
  const again=new Updater(usb,null,{selected:found.pair})
  const retry=await again.find()
  check(retry?.link.output===outputs[1]&&sent.length===4&&!again.selected,'pin confirmed pair')
  retry.link.close()
  inputs[1]={...inputs[1]}
  check(!await new Updater(usb,null,{selected:found.pair}).find()&&sent.length===4,'replaced port refused')
  inputs[0].open=async()=>{throw Error('busy')}
  const fallback=await new Updater(usb).find()
  check(fallback?.link.input===inputs[1],'busy first cable')
  fallback.link.close()
  check(!portPairs({inputs:[inputs[0]],outputs:[outputs[1]]}).length,'no cross pairing')
  const probes=[]
  function midiPair(name,identity){
   const input=openPort(name)
   const output={...openPort(name),send(bytes){
    probes.push([name,bytes])
    input.onmidimessage(query(identity))
   }}
   return {input,output}
  }
  const base=midiPair(port.name),priv=midiPair(port.name+' -Private'),generic=midiPair('USB Composite Device')
  const accessFor=(...ports)=>({inputs:ports.map(p=>p.input),outputs:ports.map(p=>p.output)})
  const mixed=accessFor(base,priv,generic)
  Object.defineProperty(navigator,'requestMIDIAccess',{value:async()=>mixed,configurable:true})
  await $('find').onclick()
  check(!$('picker').hidden&&$('ports').options.length===3&&$('ports').options[1].text===priv.input.name&&!probes.length,'choose Private first')
  $('ports').value='0';$('ports').onchange()
  await $('probe').onclick()
  check(!$('review').hidden&&$('write').disabled&&probes.length===1&&probes[0][0]===priv.input.name,'mixed driver identified safely')
  const pinned=new Updater(mixed,null,{selected:device.pair})
  const first=await pinned.find()
  check(first?.link.input===priv.input,'mixed pinned')
  first.link.close()
  const ota=midiPair('Sinco USB Composite','ota-'+port.name+'_900')
  Object.assign(mixed,accessFor(generic,ota))
  const loader=await pinned.waitFor(IS_OTA,100)
  check(loader?.link.input===ota.input,'new loader only')
  loader.link.close()
  const back=midiPair(priv.input.name)
  Object.assign(mixed,accessFor(generic,base,back))
  const returned=await pinned.waitFor(id=>!IS_OTA(id),100)
  check(returned?.link.input===back.input&&probes.length===4&&probes.every(([name,bytes])=>bytes===HS_QUERY&&name!==generic.input.name),'reconnect on selected cable')
  returned.link.close()
  Object.assign(mixed,accessFor(base,priv,midiPair('FM-1')))
  await $('find').onclick()
  check($('picker').hidden&&$('review').hidden&&$('write').disabled&&$('log').textContent.includes('IN: SMK')&&probes.length===4,'two models blocked with log')
  const unnamed={inputs:[openPort('USB-MIDI In')],outputs:[openPort('USB-MIDI Out')]}
  let queries=0
  unnamed.outputs[0].send=bytes=>{queries++;if(bytes===HS_QUERY)unnamed.inputs[0].onmidimessage(query())}
  check(!await new Updater(unnamed).find()&&!queries,'generic port requires user choice')
  check(!paired([other]).length,'exclude unrelated Moog')
  Object.defineProperty(navigator,'requestMIDIAccess',{value:async()=>unnamed,configurable:true})
  await $('find').onclick()
  check(!$('picker').hidden&&$('write').disabled&&$('probe').disabled&&$('details').open&&!queries,'manual choice offered')
  $('ports').value='0';$('ports').onchange()
  await $('probe').onclick()
  check(queries===1&&!$('review').hidden&&$('picker').hidden&&$('write').disabled&&!$('ack').checked,'manual route needs model and consent')
  unnamed.outputs[0].send=()=>unnamed.inputs[0].onmidimessage(query(port.name+'_unknown'))
  await $('find').onclick()
  $('ports').value='0';$('ports').onchange()
  await $('probe').onclick()
  check($('review').hidden&&$('write').disabled,'manual selection cannot bypass stock version')
  check(packages.length===6,'models')
  const sources={}
  for(const prev of legacy){
   const data=new Uint8Array(await (await fetch('../downloads/'+prev.file)).arrayBuffer())
   await verify(data,prev)
   ;(sources[prev.key]??=new Set()).add(productOf(data))
   check(await detect(prev.loader,prev.sha)===prev && (await detect(productOf(data)))?.kind==='UPDATE','legacy recovery')
  }
  for(const m of packages){
   for(const id of [m.name+'_unknown',m.name,m.product+'0',stock(m.name)+' '])check(!await detect(id),'unknown source')
  }
  let n=0
  for(const m of packages)for(const source of m.kind==="UPDATE"?sources[m.key]:m.origins){
   const bytes=new Uint8Array(await (await fetch('../downloads/'+m.file)).arrayBuffer())
   const image=await verify(bytes,m)
   bytes[bytes.length-1]^=1
   check(await verify(bytes,m).then(()=>false,()=>true),'corrupt SHA')
   check(await detect(source)===m && !await detect(m.loader)&&await detect(m.loader,m.sha)===m&&!await detect(m.product),'origin')
   const sibling=packages.find(x=>x.key===m.key&&x.kind!==m.kind)
   check(await detect(m.loader,sibling.sha)===sibling,'resume package')
   const guard=await guardFor(m,source)
   localStorage.removeItem(pending)
   check(fails(()=>guard('write',ids(m.loader))),'session')
   localStorage.setItem(pending,m.sha)
   check(fails(()=>guard('start',ids(sibling.origins[0]||Array.from(sources[m.key])[0]),m.product)),'no mode switch')
   guard('start',ids(source),m.product)
   guard('write',ids(m.loader))
   for(const other of packages.filter(x=>x.key!==m.key)){
    check(fails(()=>guard('start',ids(other.origins[0]||Array.from(sources[other.key])[0]),m.product))&&fails(()=>guard('write',ids(other.loader)))&&!await detect(m.loader,other.sha),'cross model')
   }
   localStorage.removeItem(pending)
   const link={close(){},send(){}}
   Updater.prototype.find=async()=>({id:ids(source),link})
   Updater.prototype.waitFor=async f=>[m.loader,m.product].map(text=>({id:ids(text),link})).find(d=>f(d.id))
   const steps=[]
   Updater.prototype.serve=async(l,img,address)=>{check(img.length===image.length,'size');steps.push(address);return {finished:true}}
   await $('find').onclick()
   check(($('consent').textContent===copy.consent)===(m.kind==='FACTORY'),'data warning')
   check($('model').querySelector('option[value="elite"]').text==='SMK-37 Elite','Elite option')
   $('model').value=packages.find(x=>x.key!==m.key).key
   $('ack').checked=true;checkUI()
   function checkUI(){$('ack').onchange()}
   check($('write').disabled,'label mismatch')
   $('model').value=m.key;checkUI()
   check(!$('write').disabled,'ready')
   await $('write').onclick()
   check($('status').textContent==='✓ '+m.name+' · Beta 3'&&steps.join()===[0xe0000000,0xf0000000].join()&&!localStorage.getItem(pending),$('log').textContent)
   localStorage.setItem(pending,m.sha)
   Updater.prototype.find=async()=>({id:ids(m.loader),link})
   await $('find').onclick()
   $('model').value=m.key;$('ack').checked=true;checkUI()
   steps.length=0
   await $('write').onclick()
   check(steps.join()==='4026531840'&&!localStorage.getItem(pending),'resume')
   n++
  }
  return n+' two-stage simulations passed'
 }))
 for(const suffix of ['', '-en', '-es']){
  await open('manual/midi'+suffix+'.html')
  assert.equal(await page.locator('tbody tr').count(),310)
  await page.locator('button[data-find="cutoff"]').click()
  assert.match(await page.locator('tbody').innerText(),/CC 19/)
  await page.click('#calc summary')
  await page.fill('#nn','12000')
  await page.fill('#vv','0')
  assert.match(await page.locator('#result').innerText(),/CC 99 = 93 .*CC 98 = 96/)
 }
 assert.deepEqual(errors,[])
 }finally{await browser.close()}
})().catch(e=>{console.error(e);process.exitCode=1})
