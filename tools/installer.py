from pathlib import Path
import base64,json,hashlib,re
root=Path(__file__).resolve().parents[1]/'web'
out=root/'install'
packages=[]
for key,name,n,v in [('pro','SMK-37 Pro','016','19844'),('elite','SMK-37 Elite','016','19844'),('fm1','FM-1','015','19845')]:
    f=root/'downloads'/f'Amber37-Beta1-{key}-FACTORY.fwsc'
    data=f.read_bytes()
    packages.append(dict(key=key,name=name,file=f.name,sha=hashlib.sha256(data).hexdigest(),size=len(data),stock=name+'_'+n,product=name+'_'+v,loader='ota-'+name+'_900'))
(root/'downloads/SHA256SUMS').write_text(''.join(x['sha']+'  '+x['file']+'\n' for x in packages))
(out/'manifest.json').write_text(json.dumps(packages,indent=2)+'\n')
for p in packages:p['payload']=base64.b64encode((root/'downloads'/p['file']).read_bytes()).decode()
src="const packages="+json.dumps(packages,separators=(',',':'))+";\n"
for name in ('protocol','package','app'):
    src+=re.sub('^export .*','',(out/(name+'.js')).read_text(),flags=re.M)+'\n'
(out/'bundle.js').write_text(src)
