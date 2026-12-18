import csv,html,subprocess as sp
from pathlib import Path
here=Path(__file__).resolve().parent
repo=here.parents[1]
root=repo/'web/manual'
fm=repo/'fm1/firmware/src'
smk=repo/'smk/firmware/src'
tmp=repo/'scratch'
tmp.mkdir(exist_ok=True)
def metadata():
 h=(fm/'amber_midi.h').read_bytes()
 assert h==(smk/'amber_midi.h').read_bytes()
 (tmp/'tables.h').write_bytes(h.split(b'typedef struct')[0])
 ks=fm/'konsequent'
 assert (ks/'params_data.c').read_bytes()==(smk/'konsequent/params_data.c').read_bytes()
 sp.run(['clang','-I'+str(ks),'-I'+str(tmp),here/'metadata.c',ks/'params_data.c','-o',tmp/'dump'],check=True)
 return sp.check_output([tmp/'dump']).decode().splitlines()
params=[]; cc={};nr={}
for line in metadata():
 a,b,*c=line.split('\t')
 if a in ['CC','NR']:(cc if a=='CC' else nr)[int(b)]=int(c[0])
 else:params.append((a,int(b),c))
assert (len(cc),len(nr),len(params))==(71,88,112)
rows=[]
def add(group,title,t,num,val,note=''):
 pair=''
 if t=='CC' and num in cc and num<32:pair=f'CC {num+32}'
 elif t=='NRPN':pair=f'{num//128} + {num%128}'
 rows.append([group,title,t,str(num),pair,val,note])
def choices(c,nums=None):
 return ' · '.join(f'{n} {x}' for n,x in zip(range(len(c)) if nums is None else nums,c))
def group(i):
 return next(name for end,name in [(16,'MOD 1'),(32,'MOD 2'),(47,'EG filtro'),(62,'EG amp'),(72,'OSC'),(82,'Mixer'),(88,'Filtro'),(94,'Glide'),(105,'ARP / SEQ'),(112,'Voz'),(201,'Expressão')] if i<end)
def row(t,n,i,native=False):
 title,k,c=params[i] if i!=200 else ('MOD WHEEL',0,[])
 if title=='VOLUME':title='VOICE VOLUME'
 if i==99:c=['UP','DOWN','ORDER','RANDOM','reservado','SEQ']
 high=t=='CC'
 v=('0–127' if high else '0–16383') if k<2 else choices(c) if k==2 else '0 OFF · 64 ON' if high else '0 OFF · 1 ON'
 note={105:'Volume da voz no timbre. Master físico independente.',99:'REC apenas pelo painel. SEQ usa os passos carregados.',100:'Liga ARP ou SEQ conforme o padrão.',107:'A mudança solta as notas.',104:'Centro em 8192. Limite da engine de 10% a 90%.'}.get(i,'')
 if k==1:note='Centro em '+('64 ou 8192 com o par fino.' if high else '8192.')
 if i==200:note='Roda virtual em tempo real.'
 if not native:
  if i in (6,22,89):c=['BOTH','OSC 1','OSC 2']
  if i in (8,24):c=[c[j] for j in (0,1,2,4,3,5,6)]
  if i==71:c=['OFF','LO','HI']
  if k==2:
   if high:
    if n in [107,108]:
     v='0–24 semitons';note='Valor disponível mais próximo entre 0, 1, 2, 3, 4, 5, 7, 12 e 24. Acima de 24 fica em 24.'
    else:v=choices(c,[0,32,64] if n==111 else {3:[0,43,85],4:[0,32,64,96],5:[0,26,51,77,102],6:[0,21,43,64,85,107],7:[0,18,37,55,73,91,110]}[len(c)])
   else:v=choices(c)
  if i in (2,18):v='0 normal · 85 alta' if high else '0/1 normal · 2 alta'
  if not high and n==405:v='0–1 −2 · 2 −1 · 3 uníssono · 4 +1 · 5–6 +2'
  if not high and n in [427,452,413,518]:
   v='0–20 · divisão';note='Ver tabela de sincronismo.'
   if n in [427,452]:title+=' · DIV';note+=' Atua no mesmo knob de RATE. Ative SYNC para ouvir a divisão.'
  if high and n in (3,8):note='Em SYNC, usa a tabela de divisões.'
 add(group(i),title,t,n,v,note)
for n,i in cc.items():row('CC',n,i)
for n,i in nr.items():row('NRPN',n,i)
for i in range(len(params)):row('NRPN',12000+i,i,True)
for i,title in enumerate('Chorus Rate|Chorus Depth|Chorus Mix|Delay Division|Delay Feedback|Delay Tone|Delay Mix|Reverb Size|Reverb Damp|Reverb Pre-delay|Reverb Mix|Chorus ON|Delay ON|Reverb ON|Delay Type|Delay Time Mode|Delay Time|Delay Mod Rate|Delay Mod Depth|Delay Mod Wave|FX Bypass|Tempo interno'.split('|')):
 v={3:'0 1/16 · 1 1/8T · 2 1/8 · 3 1/8. · 4 1/4 · 5 1/4. · 6 1/2',14:'0 Ping-pong · 1 Analógico',15:'0 Sync · 1 Livre',19:'0 Sine · 1 Tri · 2 Saw up · 3 Saw down · 4 Square · 5 Random',21:'40–240 BPM'}.get(i,'0 OFF · 1 ON' if i in [11,12,13,20] else '0–127')
 note='Delay analógico.' if 17<=i<=19 else 'Modo livre. 20–740 ms em PP e 20–1200 ms em analógico. Curva quadrática.' if i==16 else 'Bypass manual. A proteção do DSP continua ativa.' if i==20 else ''
 add('FX' if i!=21 else 'ARP / SEQ',title,'NRPN',12200+i,v,note)
for n,name,v in [(0,'Banco MSB','0'),(32,'Banco LSB','0'),(64,'Sustain','0 OFF · 64 ON'),(120,'All Sound Off','0'),(123,'All Notes Off','0'),(99,'Seleção NRPN MSB','0–127'),(98,'Seleção NRPN LSB','0–127'),(6,'Data Entry MSB','0–127'),(38,'Data Entry LSB','0–127'),(100,'RPN LSB','Cancela NRPN'),(101,'RPN MSB','Cancela NRPN')]:
 add('Protocolo',name,'CC',n,v,'Ambos acionam a rotina de pânico.' if n in [120,123] else '')
for name,code,v in [('Note On / Off','9n / 8n','0–127 · velocidade 0 solta'),('Pitch Bend','En','0–16383 · centro 8192'),('Aftertouch de canal','Dn','0–127'),('Program Change','Cn','0–127 · A01–H16, posições disponíveis'),('Clock','F8','24 pulsos por semínima'),('Start / Continue / Stop','FA / FB / FC','Transporte externo')]:
 add('Protocolo',name,'MIDI',code,v)
rows.sort(key=lambda x:(['CC','NRPN','MIDI'].index(x[2]),int(x[3]) if x[3].isdigit() else 0))
with (root/'Amber37-MIDI.csv').open('w',encoding='utf-8-sig',newline='') as f:
 w=csv.writer(f);w.writerow(['Seção','Parâmetro','Tipo','Número','CC fino ou CC99 + CC98','Valores','Observações']);w.writerows(rows)
def esc(s):return html.escape(s,quote=True)
def tr(r):
 g,t,m,n,p,v,o=map(esc,r)
 return f'<tr data-group="{g}" data-mode="{m}"><td><small>{g}</small><b>{t}</b></td><td>{m} {n}</td><td>{p or "—"}</td><td>{v}<em>{o}</em></td></tr>'
page=(here/'template.html').read_text().replace('ROWS_HERE','\n'.join(map(tr,rows))).replace('GROUPS_HERE',''.join(f'<option>{g}</option>' for g in sorted(set(r[0] for r in rows))))
(root/'midi.html').write_text(page)
print(len(rows),'linhas')
from languages import translated
for lang in ('en','es'):
 (root/f'midi-{lang}.html').write_text(translated(page,lang))
