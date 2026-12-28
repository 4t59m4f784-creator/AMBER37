// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Leo Kuroshita (@kurogedelic), Hügelton Instruments
// SMK-37 adaptations: genkigenki. Extracted from genkigenki/smk37, bf94853f7f28cdecfae044057962fa9a2821b773.
// SMKTRON: optional guard before upgrade/write; transfer protocol retained.
const HS_QUERY = [0xF0, 0x00, 0x32, 0x45, 0x00, 0x00, 0x00, 0x40, 0x7F, 0xF7];
const UPGRADE = [0xF0, 0x22, 0x24, 0x35, 0x7F, 0xF7];
const MAXDATA = 512;
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
const IS_OTA = (id) => /^ota-/i.test(id.model);
// the update loader of SLOOP / Felucca packages ("ota-FM-1_9XX", "ota-SMK-37 Pro_9XX"; the SMK ports also under the
// Elite's and the MKE-P37's model name, Makkuro37 / Vector37 _7XX, Gen37 _6XX, Speak37 _5XX: "ota-FM-1_500" on the FM-1). A device left in the update mode of another firmware (the
// stock updater's loader) is never written: its loader may lay the image out differently. The bare "SMK-37" name
// ("ota-SMK-37_931") is ChanceTheMaker's SMK firmwares' RAM updater: another package format, so not ours.
const OUR_LOADER = (id) => /^ota-(FM-1|SMK-37 Pro|SMK-37 Elite|MKE-P37)_[56789]\d\d$/i.test(id.text);
// ChanceTheMaker's SMK firmwares (Felucca SMK, Sloop SMK, Melodee SMK, Doom): "SMK-37_9NN", their own updater
const OTHER_SMK = (id) => /^(ota-)?SMK-37_9\d\d$/i.test(id.text);
// the SMK-37 Pro, SMK-37 Elite, MKE-P37, Starrykey 37 Play and the SMK-37+VA mod: one keyboard under several model
// names, so a package for one runs on all of them (also "SMK-37", the name other firmwares report); an FM-1 is
// another device
const SMK_FAMILY = /^(ota-)?(SMK-37([ +].*)?|MKE-P37|STARRYKEY-37.*)$/i;
const sameKeyboard = (a, b) => a === b || (SMK_FAMILY.test(a) && SMK_FAMILY.test(b));   // two models
// an official package on the connected keyboard (the return to the M-Vave firmware): "same" (its model), "other"
// (another model of the same keyboard: allowed, the page warns), "unknown" (the keyboard does not name its model,
// as "SMK-37" or "SMK-37+VA": allowed, the page warns), "refuse" (another device: FM-1 and SMK never mix)
const NAMED = /^(SMK-37 Pro|SMK-37 Elite|MKE-P37|STARRYKEY-37 PLAY)$/i;
function stockFit(deviceModel, product) {
  const dm = deviceModel.replace(/^ota-/i, ""), pm = product.split("_")[0];
  if (!sameKeyboard(dm, pm)) return "refuse";
  if (dm.toLowerCase() === pm.toLowerCase()) return "same";
  return NAMED.test(dm) ? "other" : "unknown";
}
// Amber 37: group cables only within one named device. Private is preferred,
// but the driver may number the working cable differently. Never pair by order.
const EXCLUDED = /moog|sub[ -]?37/i;
const PORT_RE = /amber[ -]?37|smk|\bfm-?1\b|felucca|mke-p37|starrykey|\belite\b|\bota[- ]/i;
const GENERIC_LOADER = /composite|sinco/i;
const connected = list => [...list.values()].filter(p => p.state !== 'disconnected' && p.name?.trim());
function portInfo(port) {
  const name = port.name.trim().toLowerCase().replace(/\s+/g,' ')
    .replace(/[ -]+(?:in|out|input|output)$/, '');
  const win = /^midi(?:in|out)(\d*)\s*\((.+)\)$/.exec(name);
  const base = win ? win[2].trim() : name;
  const suffix = /^(.+?)(?:[ -]+(private|master|mcp)|[ -]+(?:midi(?:in|out)?|port|porta|puerto)\s*([123]))$/.exec(base);
  const key = suffix ? suffix[1] : base;
  const cable = suffix?.[2] || suffix?.[3] || win?.[1] || '1';
  return {key,cable,port};
}
function installerPorts(list) {
  const groups = new Map();
  for (const port of connected(list)) {
    if (EXCLUDED.test(port.name)) continue;
    const {key,cable} = portInfo(port);
    const group = groups.get(key) || new Map();
    // Null marks a duplicate, including two keyboards with identical USB names.
    group.set(cable, group.has(cable) ? null : port);
    groups.set(key,group);
  }
  return groups;
}
function portPairs(access, manualKey) {
  const inputs=installerPorts(access.inputs), outputs=installerPorts(access.outputs);
  const keys=[...new Set([...inputs.keys(),...outputs.keys()])];
  const known=keys.filter(k=>PORT_RE.test(k));
  const ambiguous=key=>fail('ambiguous','Ambiguous MIDI ports: '+key);
  // Windows may number only the extra endpoints. Compare the model names
  // for ambiguity, but never use a stripped name to pair inputs with outputs.
  const family=k=>k.replace(/^\d+-\s*/, '').replace(/ [123]$/, '');
  if (new Set(known.map(family)).size>1) throw ambiguous(known.join(', '));
  const seen=new Set(), pairs=[];
  let manual=known.length!==1;
  for (const key of known.length ? known : keys) {
    const ins=inputs.get(key), outs=outputs.get(key);
    const groups=[ins,outs].filter(Boolean);
    if (groups.some(g=>[...g.values()].includes(null))) {
      if (known.length || manualKey===key) throw ambiguous(key);
      continue;
    }
    if (known.length) {
      const cables=new Set(groups.flatMap(g=>[...g.keys()]));
      for (const cable of cables) {
        const label=cable==='1' ? / ([123])$/.exec(key)?.[1] || cable : cable;
        if (seen.has(label)) throw ambiguous(key);
        seen.add(label);
      }
      if (seen.has('private') && seen.has('1')) manual=true;
    }
    if (!ins || !outs || (manualKey!==undefined && key!==manualKey)) continue;
    for (const cable of ['private','1','2','3','master','mcp']) {
      if (!ins.has(cable) || !outs.has(cable)) continue;
      pairs.push({key,cable,input:ins.get(cable),output:outs.get(cable),auto:!manual});
    }
  }
  return pairs;
}
const samePair=(a,b)=>a.input===b.input && a.output===b.output;

// errors carry a code the pages translate: notfound, model, stopped, noloader, lost, noreturn,
// mismatch (detail: the identity the device reports), badreq, foreign (detail: the loader's identity)
function fail(code, msg, detail = "") { const e = new Error(msg); e.code = code; e.detail = detail; return e; }

function pack7(data) {
  const out = []; let acc = 0, nb = 0;
  for (const b of data) {
    acc |= b << nb; nb += 8;
    while (nb >= 7) { out.push(acc & 0x7F); acc >>>= 7; nb -= 7; }
  }
  if (nb) out.push(acc & 0x7F);
  return out;
}

function unpack7(s) {
  const out = []; let acc = 0, nb = 0;
  for (const b of s) {
    acc |= (b & 0x7F) << nb; nb += 7;
    while (nb >= 8) { out.push(acc & 0xFF); acc >>>= 8; nb -= 8; }
  }
  return out;
}

function response(addr, data, fl = 0) {
  const len = data.length;
  const body = [0x00, 0x59, 0x30, (len + 8) & 0xFF, ((len + 8) >> 8) & 0xFF, 0, fl,
    addr & 0xFF, (addr >>> 8) & 0xFF, (addr >>> 16) & 0xFF, (addr >>> 24) & 0xFF,
    len & 0xFF, (len >> 8) & 0xFF, 0, ...data];
  let s = 0;
  for (let i = 6; i < body.length; i++) s += body[i];
  body.push(~s & 0xFF);
  return [0xF0, ...pack7(body), 0xF7];
}

function parseRequest(pkt) {
  if (pkt[0] !== 0xF0 || pkt[pkt.length - 1] !== 0xF7) return null;
  const u = unpack7(pkt.slice(1, -1));
  if (u.length !== 15 || u[0] !== 0 || u[1] !== 0x59 || u[2] !== 0x30) return null;
  let s = 0;
  for (let i = 6; i < 14; i++) s += u[i];
  if ((~s & 0xFF) !== u[14]) return null;
  return { fl: u[6], addr: (u[7] | (u[8] << 8) | (u[9] << 16) | (u[10] << 24)) >>> 0, len: u[11] | (u[12] << 8) | (u[13] << 16) };
}

function parseIdentity(pkt) {
  const d = unpack7(pkt.slice(1, -1));
  if (d.length !== 34 || d[0] !== 0 || d[1] !== 0x59 || d[2] !== 0x11) return null;
  const txt = String.fromCharCode(...d.slice(6, 33)).split("\0")[0];   // (some firmwares end the text early)
  const m = /^([^_]+)_(\d+)$/.exec(txt);
  return m ? { text: txt, model: m[1], version: parseInt(m[2], 10) } : null;
}

// one MIDI in/out pair with a SysEx queue
class Link {
  constructor(input, output) {
    this.input = input; this.output = output; this.q = []; this.waiter = null;
    input.onmidimessage = (ev) => {
      if (ev.data[0] !== 0xF0) return;
      this.q.push(Array.from(ev.data));
      if (this.waiter) { const w = this.waiter; this.waiter = null; w(); }
    };
  }
  get lost() { return this.input.state === "disconnected" || this.output.state === "disconnected"; }
  // false when the port is gone (unplugged): WebMIDI throws on a disconnected output
  send(bytes) {
    try { this.output.send(bytes); return true; } catch (_) { return false; }
  }
  drain() { this.q.length = 0; }
  async read(ms) {
    if (!this.q.length) {
      let tm;
      await Promise.race([new Promise((r) => { this.waiter = r; }), new Promise((r) => { tm = setTimeout(r, ms); })]);
      clearTimeout(tm);
      this.waiter = null;
    }
    return this.q.shift() || null;
  }
  close() { this.input.onmidimessage = null; }
}

async function handshake(link, tries = 3) {
  link.drain();
  for (let t = 0; t < tries; t++) {
    if (!link.send(HS_QUERY)) return null;
    const end = Date.now() + 1000;
    while (Date.now() < end) {
      const p = await link.read(end - Date.now());
      if (!p) break;
      const id = parseIdentity(p);
      if (id) return id;
    }
  }
  return null;
}

class Updater {
  constructor(access, log, opts = {}) {
    this.access = access;
    this.log = log || (() => {});
    this.selected = opts.selected;
    this.origin = opts.selected;
    this.initialPorts = new Set([...connected(access.inputs),...connected(access.outputs)]);
    this.guard = opts.guard || (() => {});
    this.said = new Set();
  }

  say(t) { if (!this.said.has(t)) { this.said.add(t); this.log(t); } }   // each port line once

  async find(filter, reconnect=false) {
    const selected=this.selected;
    const routes=()=>{
      const all=portPairs(this.access,selected?.key);
      if (selected) return all.filter(p=>samePair(p,selected));
      if (reconnect && this.origin) {
        // The same instrument can reappear with new Web MIDI objects.
        const original=all.find(p=>p.key===this.origin.key && p.cable===this.origin.cable);
        if (original && !original.auto) return [original];
        // Some loaders enumerate as a new USB Composite / Sinco device.
        // Never probe an unrelated generic port present before the reboot.
        if (!all.some(p=>PORT_RE.test(p.key))) {
          const loaders=all.filter(p=>GENERIC_LOADER.test(p.key) &&
            !this.initialPorts.has(p.input) && !this.initialPorts.has(p.output));
          if (loaders.length===1) return loaders;
        }
      }
      return all.filter(p=>p.auto);
    };
    const pairs=routes();
    this.reason='ports';
    for (const pair of pairs) {
      const {input,output}=pair;
      if (!routes().some(p=>samePair(p,pair))) continue;
      const label='MIDI "'+input.name+'" / "'+output.name+'"';
      try { await input.open(); await output.open(); }
      catch (e) {
        this.say(label+': open failed ('+e.name+')');
        if (this.reason==='ports') this.reason='busy';
        continue;
      }
      if (!routes().some(p=>samePair(p,pair))) continue;
      const link=new Link(input,output);
      let keep=false;
      try {
        this.reason='noanswer';
        const id=await handshake(link,2);
        this.say(label+': '+(id ? id.text : 'no answer'));
        if (!id || link.lost || (filter && !filter(id))) continue;
        if (!routes().some(p=>samePair(p,pair))) continue;
        // Pin the exact pair through the second handshake. The loader then
        // re-enumerates under a different USB name and must be found afresh.
        this.selected=null;
        keep=true;
        return {link,id,name:input.name,pair};
      } finally {
        if (!keep) link.close();
      }
    }
    return null;
  }

  async waitFor(filter, ms) {
    const end = Date.now() + ms;
    while (Date.now() < end) {
      const dev = await this.find(filter,true);
      if (dev) return dev;
      await sleep(1000);
    }
    return null;
  }

  // serve read requests until the device asks for one of the finish addresses; stops early
  // when the port disappears (lost: true) instead of waiting out idleMs
  async serve(link, image, finishAddr, idleMs, onProgress) {
    let served = 0, last = Date.now();
    for (;;) {
      const pkt = await link.read(1000);
      if (!pkt) {
        if (link.lost) return { served, finished: false, lost: true };
        if (Date.now() - last > idleMs) return { served, finished: false };
        continue;
      }
      const r = parseRequest(pkt);
      if (!r) continue;
      last = Date.now();
      if (r.addr === 0xE0000000 || r.addr === 0xF0000000) {
        link.send(response(r.addr, [...new TextEncoder().encode("success"), 0]));
        if (r.addr === finishAddr) return { served, finished: true };
        continue;
      }
      if (r.len > MAXDATA || r.addr + r.len > image.length) throw fail("badreq", `bad request ${r.addr.toString(16)}+${r.len}`);
      await sleep(10);
      if (!link.send(response(r.addr, Array.from(image.subarray(r.addr, r.addr + r.len)), r.fl))) {
        return { served, finished: false, lost: true };
      }
      served++;
      if (onProgress) onProgress(served, r.addr);
    }
  }

  // full install: running firmware -> loader -> new firmware. anyModel: the package may be for another model of the
  // same keyboard (an SMK-37 Elite package on a unit that reports SMK-37 Pro); never an FM-1 one on an SMK, nor back
  async install(image, product, onStep, anyModel = false) {
    const step = onStep || (() => {});
    const dev = await this.find((id) => !IS_OTA(id));
    if (!dev) throw fail("notfound", "FM-1 not found (USB cable, and no other app using it?)");
    if (OTHER_SMK(dev.id)) { dev.link.close(); throw fail("other", `the keyboard runs a firmware with its own updater (${dev.id.text}): nothing was sent`, dev.id.text); }
    const [model] = product.split("_");
    if (dev.id.model !== model && !(anyModel && sameKeyboard(dev.id.model, model))) { dev.link.close(); throw fail("model", `the device is ${dev.id.text}, the package is for ${product}`); }
    try { this.guard("start", dev.id, product); } catch (e) { dev.link.close(); throw e; }
    step("start", dev.id.text);
    dev.link.send(UPGRADE);
    await sleep(2000);
    const s1 = await this.serve(dev.link, image, 0xE0000000, 8000, (n) => step("verify", n));
    dev.link.close();
    // some firmwares restart into their loader at once, without step 1: such a loader (ours, of this keyboard) goes on
    const jumped = !s1.finished && s1.lost && s1.served === 0;
    if (!s1.finished && !jumped) throw fail(s1.lost ? "lost" : "stopped", `the device ${s1.lost ? "was disconnected" : "stopped"} after ${s1.served} requests: nothing was written`);
    step("loader");
    await sleep(3000);
    const ota = await this.waitFor(IS_OTA, jumped ? 15000 : 30000);
    if (jumped && !(ota && OUR_LOADER(ota.id) && sameKeyboard(ota.id.model.replace(/^ota-/i, ""), dev.id.model))) {
      if (ota) ota.link.close();
      throw fail(ota ? "foreign" : "lost", ota ? `the device restarted into the update mode of another firmware (${ota.id.text}): nothing was written`
        : "the device was disconnected after 0 requests: nothing was written", ota ? ota.id.text : "");
    }
    if (!ota) throw fail("noloader", "the update loader did not appear. Replug the USB cable and press Install again: the device stays in update mode until it is finished.");
    const s2 = await this.write(ota, image, step);
    if (!s2.finished) throw fail(s2.lost ? "lost" : "stopped", `the loader ${s2.lost ? "was disconnected" : "stopped"} after ${s2.served} requests. Replug and press Install again to resume.`);
    step("reboot");
    await sleep(3000);
    const back = await this.waitFor((id) => !IS_OTA(id), 40000);
    if (!back) throw fail("noreturn", "the device did not come back: power-cycle it");
    back.link.close();
    if (back.id.text !== product) throw fail("mismatch", `installed, but the device reports ${back.id.text}`, back.id.text);
    step("done", back.id.text);
    return back.id.text;
  }

  // step 2 with the loader found by find()/waitFor()
  async write(ota, image, step) {
    try { this.guard("write", ota.id); } catch (e) { ota.link.close(); throw e; }
    ota.link.send(UPGRADE);
    await sleep(2000);
    const s2 = await this.serve(ota.link, image, 0xF0000000, 180000, (n) => step("write", n));
    ota.link.close();
    return s2;
  }

  // resume: the device is already in update mode (loader) -> true when the write finished. Only SLOOP's
  // own loader is resumed, except for the return to the official firmware (opts.product: the official
  // package, its identity checked once the FM-1 is back, after Felucca 1.0): that one is the official
  // loader's own image, as M-UPGRADE would write it. opts.package: the identity of the package being
  // written; the loader's model must match it (or opts.product's) by install()'s rule (the same model, or with
  // opts.anyModel another model of the same keyboard), and without either identity nothing is written
  async resume(image, onStep, opts = {}) {
    const ota = await this.find(IS_OTA);
    if (!ota) return false;
    if (!OUR_LOADER(ota.id) && !opts.product) {
      ota.link.close();
      throw fail("foreign", `the FM-1 is in the update mode of another firmware (${ota.id.text}): finish that update with its own updater`, ota.id.text);
    }
    const want = opts.product || opts.package || "";
    const [lm, pm] = [ota.id.model.replace(/^ota-/i, ""), want.split("_")[0]];
    if (!want || (lm !== pm && !(opts.anyModel && sameKeyboard(lm, pm)))) {
      ota.link.close();
      throw fail("model", `the device is in the update mode of ${ota.id.text}, the package is for ${want || "an unknown model"}`, ota.id.text);
    }
    const step = onStep || (() => {});
    if (!(await this.write(ota, image, step)).finished) return false;
    if (opts.product) {
      step("reboot");
      await sleep(3000);
      const back = await this.waitFor((id) => !IS_OTA(id), 40000);
      if (!back) throw fail("noreturn", "the FM-1 did not come back after the write: power-cycle it");
      back.link.close();
      if (back.id.text !== opts.product) throw fail("mismatch", `written, but the FM-1 reports ${back.id.text}`, back.id.text);
      step("done", back.id.text);
    }
    return true;
  }
}

export { Updater, pack7, unpack7, parseRequest, parseIdentity };

