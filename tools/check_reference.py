"""Re-trace the original nine Astra views into scratch space, retaining the originals."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--exe',type=Path,default=root/'.build/release/ascii-render.exe')
parser.add_argument('--overwrite',action='store_true')
args=parser.parse_args()
report=root/'benchmarks/rt64/regression.json'
if report.exists() and not args.overwrite:
    parser.error('Use --overwrite to refresh measurements')
report.parent.mkdir(exist_ok=True,parents=True)
(root/'out').mkdir(exist_ok=True)
sources=['inside-ring','crossing','axial-abyss','exterior','industrial','wallpaper','studio','mirror','resonance']
times=[0,31,11,0,38,0,0,0,0]
results=[]
with TemporaryDirectory(dir=root/'out') as tmp:
    for i,(name,t) in enumerate(zip(sources,times),1):
        png,=list((root/'gallery').glob(f'{i:02}-*.png'))
        new=Path(tmp)/png.name
        options=['--scene','meridian','--preset',name,'--time',str(t),'--width','2560','--height','1440',
                 '--spp','48','--local-lights','2'] if i<=6 else [
                 '--scene',name,'--width','1920','--height','1080','--glyph-width','8','--glyph-height','14',
                 '--spp','64','--palette','physical']
        proc=subprocess.run([args.exe.resolve(),'render','--backend','vulkan','--quality','ultra','--bounces','6',
                             *options,'--metadata','--output',new],capture_output=True,cwd=root,timeout=240)
        if proc.returncode:
            raise RuntimeError(proc.stderr.decode(errors='replace'))
        a,b=[json.loads(p.with_suffix('.grid.json').read_bytes()) for p in (png,new)]
        if (a['columns'],a['rows'])!=(b['columns'],b['rows']):
            raise RuntimeError('Grid size changed')
        glyph=sum(x!=y for x,y in zip(''.join(a['text']),''.join(b['text'])))
        colors=[bytes.fromhex(''.join(data['rgb'])) for data in (a,b)]
        ink=sum(colors[0][j:j+3]!=colors[1][j:j+3] for j in range(0,len(colors[0]),3))
        before,after=[hashlib.sha256(p.read_bytes()).hexdigest() for p in (png,new)]
        item=dict(view=name,original=png.name,columns=a['columns'],rows=a['rows'],unequalLetters=glyph,
                  unequalColors=ink,originalSHA256=before,newSHA256=after,byteIdentical=before==after)
        results.append(item)
        print(f'{name}: {glyph} letters and {ink} foregrounds differ. Identical PNG: {before==after}',flush=True)
report.write_text(json.dumps(results,indent=2)+'\n',encoding='utf8')
if not all(item['byteIdentical'] for item in results):
    raise SystemExit('Inspect the differences in benchmarks/rt64/regression.json. Re-tracing is sensitive to the GPU and driver.')
