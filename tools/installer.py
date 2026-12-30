# SPDX-License-Identifier: GPL-3.0-only
from pathlib import Path
import json,hashlib,re
root=Path(__file__).resolve().parents[1]/'web'
out=root/'install'
packages=[]
legacy=[]
# Exact USB identity fingerprints accepted for an in-place update.
# Keep package selection separate from the public firmware labels.
allow = {'pro': ['a66be5d901b335ac2843f888a45a755dcfd9f35d3e86d9ae987a180c452a7871', '08d5dafec37c6470a712b4a47929caa7a35f8426e4c33c44b6ee270a5cfb6c2e'],
         'elite': ['40b11b6b1304b6f845c4a12bc312428a54f82d8bc3611281421cb3b1fecc50c7'],
         'fm1': ['c5b2d2942d71677acd4a37de9e975013614c6d1d0ed7004da68e8f2470a9a591', '54782e17b6071860e4426372b630a7256ec7ff511ca9bf6e682e9c6031e78adb']}
for key,name,n,v in [('pro','SMK-37 Pro','016','19877'),('elite','SMK-37 Elite','016','19877'),('fm1','FM-1','015','19878')]:
    def entry(release,kind,target,allowed):
        f=root/'downloads'/f'Amber37-Beta{release}-{key}-{kind}.fwsc'
        data=f.read_bytes()
        return dict(key=key,name=name,file=f.name,sha=hashlib.sha256(data).hexdigest(),size=len(data),kind=kind,origins=[name+'_'+x for x in allowed],product=name+'_'+target if target else None,loader='ota-'+name+'_900')
    prior='19866' if key=='fm1' else '19865'
    allow[key].append(hashlib.sha256((name+'_'+prior).encode()).hexdigest())
    beta2=allow[key][-1]
    def fingerprint(version):
        return hashlib.sha256((name+'_'+str(version)).encode()).hexdigest()
    beta3=fingerprint(19868 if key=='fm1' else 19867)
    allow[key].append(beta3)
    allow[key].extend(map(fingerprint, (19871,19873,19875) if key=='fm1' else (19870,19872,19874,19876)))
    packages.append(entry(4,'FACTORY',v,[n]))
    packages.append(dict(entry(4,'UPDATE',v,[]),sourceHashes=allow[key]))
    legacy.append(dict(entry(1,'FACTORY',None,[]),installedHash=allow[key][0],release=1)) # interrupted writes only
    for kind in ('FACTORY','UPDATE'):
        legacy.append(dict(entry(2,kind,None,[]),installedHash=beta2,release=2))
        legacy.append(dict(entry(3,kind,None,[]),installedHash=beta3,release=3))
(root/'downloads/SHA256SUMS').write_text(''.join(x['sha']+'  '+x['file']+'\n' for x in packages))
(out/'manifest.json').write_text(json.dumps(packages,indent=2)+'\n')
src='const packages='+json.dumps(packages,separators=(',',':'))+';\nconst legacy='+json.dumps(legacy,separators=(',',':'))+';\n'
for name in ('protocol','package','app'):
    src+=re.sub('^export .*','',(out/(name+'.js')).read_text(),flags=re.M)+'\n'
(out/'bundle.js').write_text(src)
