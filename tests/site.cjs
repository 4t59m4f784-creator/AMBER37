// SPDX-License-Identifier: GPL-3.0-only
// Run from the repository root. All MIDI calls are simulated.
const fs = require('node:fs'), assert = require('node:assert/strict')
const {pathToFileURL} = require('node:url')
const {chromium} = require('playwright')
;(async()=>{
 const browser=await chromium.launch({executablePath:process.env.CHROME||undefined,headless:true,args:['--mute-audio','--disable-background-networking']})
 try{
 const page=await browser.newPage(), errors=[]
 await page.addInitScript(()=>Object.defineProperty(navigator,'requestMIDIAccess',{value:async()=>({inputs:new Map(),outputs:new Map()})}))
 page.on('pageerror',e=>errors.push(e.message))
 page.on('requestfailed',r=>{
  const why=r.failure()?.errorText
  // Chrome cancels media byte-range requests on seeks. Playback is tested separately.
  if(why==='net::ERR_ABORTED'&&r.resourceType()==='media')return
  errors.push([r.url().slice(-55),why])
 })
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
    const notice=await page.innerText('#eliteNotice')
    assert.match(notice,/SMK-37 Elite/i)
    assert.match(notice,/experimental/i)
    assert.match(notice,({pt:/unidade física/,en:/physical unit/,es:/unidad física/})[lang])
    const rows=page.locator('#links tr')
    assert.deepEqual(await rows.locator('td:first-of-type').allTextContents(),['016','016','015'])
    assert.doesNotMatch(await rows.evaluateAll(rs=>rs.map(r=>r.innerText).join(' ')),/19844|19855/)
    assert.equal(await page.locator('#links #eliteNotice').count(),1)
    for(const [i,key] of ['pro','elite','fm1'].entries()){
     const row=rows.nth(i), link=row.locator('a')
     assert.equal(await link.getAttribute('href'),'../downloads/Amber37-Beta1-'+key+'-FACTORY.fwsc')
     assert.equal(await row.locator('#eliteNotice').count(),Number(key==='elite'))
     assert.equal(await link.getAttribute('aria-describedby'),key==='elite'?'eliteNotice':null)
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
  const port={name:'SMK-37 Pro'}, other={name:'Moog Sub 37'}
  const mock=inputs=>new Updater({inputs,outputs:[port]},()=>{})
  check(await mock([other]).find()===null,'Moog')
  check(await mock([port,port]).find().then(()=>false,e=>e.code==='ambiguous'),'ambiguous')
  check(packages.length===3,'models')
  let n=0
  for(const m of packages){
   const bytes=Uint8Array.from(atob(m.payload),x=>x.charCodeAt(0))
   const image=await verify(bytes,m)
   bytes[bytes.length-1]^=1
   check(await verify(bytes,m).then(()=>false,()=>true),'corrupt SHA')
   check(detect(m.stock)===m && !detect(m.loader)&&detect(m.loader,m.sha)===m&&!detect(m.product),'origin')
   const guard=guardFor(m,m.stock)
   localStorage.removeItem(pending)
   check(fails(()=>guard('write',ids(m.loader))),'session')
   localStorage.setItem(pending,m.sha)
   guard('start',ids(m.stock),m.product)
   guard('write',ids(m.loader))
   for(const other of packages.filter(x=>x!==m)){
    check(fails(()=>guard('start',ids(other.stock),m.product))&&fails(()=>guard('write',ids(other.loader)))&&!detect(m.loader,other.sha),'cross model')
   }
   localStorage.removeItem(pending)
   const link={close(){},send(){}}
   Updater.prototype.find=async()=>({id:ids(m.stock),link})
   Updater.prototype.waitFor=async f=>[m.loader,m.product].map(text=>({id:ids(text),link})).find(d=>f(d.id))
   const steps=[]
   Updater.prototype.serve=async(l,img,address)=>{check(img.length===image.length,'size');steps.push(address);return {finished:true}}
   await $('find').onclick()
   check($('eliteReview').hidden===(m.key!=='elite'),'Elite warning')
   check($('model').querySelector('option[value="elite"]').text.includes('Experimental'),'Elite option')
   $('model').value=packages.find(x=>x!==m).key
   $('ack').checked=true;checkUI()
   function checkUI(){$('ack').onchange()}
   check($('write').disabled,'label mismatch')
   $('model').value=m.key;checkUI()
   check(!$('write').disabled,'ready')
   await $('write').onclick()
   check($('status').textContent==='✓ '+m.product&&steps.join()===[0xe0000000,0xf0000000].join()&&!localStorage.getItem(pending),$('log').textContent)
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
