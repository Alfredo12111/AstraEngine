"""Produce Astra's release artwork with the same executable used for live viewing."""
from argparse import ArgumentParser
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import time

root=Path(__file__).resolve().parent.parent
parser=ArgumentParser(description=__doc__)
parser.add_argument('--exe', type=Path, default=root/'.build/release/ascii-render.exe')
parser.add_argument('--backend', choices=['auto','cpu','vulkan'], default='auto')
parser.add_argument('--overwrite',action='store_true')
parser.add_argument('--stills',action='store_true')
parser.add_argument('--video',action='store_true')
parser.add_argument('--scene',choices=['meridian','rt64','crystal-cavern'],default='meridian')
parser.add_argument('--size',choices=['1080','1440','2160','ultrawide'],action='append')
parser.add_argument('--shot',type=int,action='append',help='Select a numbered RT-64 or Selenite gallery view')
parser.add_argument('--gallery',action='store_true')
args=parser.parse_args()
if not any((args.stills,args.video,args.gallery)):
    parser.error('Select --gallery, --stills and/or --video')
exe=args.exe.resolve()
winter=args.scene=='rt64'
cavern=args.scene=='crystal-cavern'
if winter:
    from rt64_collection import GALLERY, SIZES, inspect_ink, label as plate_label, recipe
elif cavern:
    from cavern_collection import GALLERY, SIZES, crossing, label as plate_label, recipe, wallpaper
elif 'ultrawide' in (args.size or []):
    parser.error('Choose RT-64 or Selenite for ultrawide')
logdir=root/'out'/'art' / (args.scene if winter or cavern else '')
logdir.mkdir(parents=True,exist_ok=True)
wall=root/'wallpaper'
gallery=root/'gallery'
if winter or cavern:
    wall=wall/args.scene
    gallery=gallery/args.scene
for folder in (wall,gallery):
    folder.mkdir(exist_ok=True,parents=True)
def execute(op, dest, switches):
    command=[str(exe),op,'--backend',args.backend,*map(str,switches),'--output',str(dest)]
    if args.overwrite: command.append('--overwrite')
    print(op, dest.name, flush=True)
    t=time.monotonic()
    log=logdir/(dest.name+'.log')
    with log.open('w',encoding='utf-8') as output:
        p=subprocess.run(command,stdout=output,stderr=subprocess.STDOUT,cwd=root)
    report=log.read_text(encoding='utf-8',errors='replace')
    if p.returncode!=0:
        sys.exit(report[-1000:]+'\nStopped at '+dest.name)
    dt=time.monotonic()-t
    print(f'  {dt:.2f} s   {dest.stat().st_size:,} bytes',flush=True)
    if op=='export' and 'Verified periodic endpoint' not in report:
        raise ValueError('No endpoint check in '+log.name)
    return dt

def still(dest,opts,ansi=False):
    execute('render',dest,[*opts,'--metadata'])
    meta=dest.with_suffix('.grid.json')
    text=dest.with_suffix('.txt').read_text(encoding='ascii')
    frame=json.loads(meta.read_bytes())
    if text!='\n'.join(frame['text'])+'\n' or any(not 32<=ord(c)<=126 for c in text if c!='\n'):
        raise ValueError('Grid mismatch in '+dest.name)
    if winter:
        red=inspect_ink(frame)
        print(f'  {frame["columns"]} by {frame["rows"]}, {red} red cells',flush=True)
    with tempfile.TemporaryDirectory(dir=logdir) as tmp:
        other=Path(tmp)/(dest.stem+'-verified.png')
        execute('replay',other,['--input',meta])
        if dest.read_bytes()!=other.read_bytes():
            raise ValueError('Reconstruction mismatch in '+dest.name)
    if ansi:
        execute('replay',dest.with_suffix('.ans'),['--input',meta,'--color','truecolor'])
specs=['--quality','ultra','--spp',48,'--bounces',6,'--local-lights',2]
if args.gallery and (winter or cavern):
    if args.shot and not all(0<i<=len(GALLERY) for i in args.shot):
        parser.error('Gallery number out of range')
    for i,item in enumerate(GALLERY,1):
        if not args.shot or i in args.shot:
            still(gallery/(item[0]+'.png'),recipe(item))
elif args.gallery:
    views=[
        ('01-inside-the-ring','inside-ring',0),
        ('02-the-crossing','crossing',31),
        ('03-axial-abyss','axial-abyss',11),
        ('04-exterior-monument','exterior',0),
        ('05-industrial-flythrough','industrial',38),
        ('06-desktop-loop','wallpaper',0)
    ]
    for name,pose,t in views:
        still(gallery/(name+'.png'),['--preset',pose,'--time',t,'--width',2560,'--height',1440,*specs])
    for i,name in enumerate(('studio','mirror','resonance'),7):
        still(gallery/(str(i).zfill(2)+'-'+name+'.png'),['--scene',name,'--width',1920,'--height',1080,
            '--glyph-width',8,'--glyph-height',14,'--quality','ultra','--spp',64,'--bounces',6,'--palette','physical'])

for size in (args.size or (SIZES if winter or cavern else ['1080','1440','2160'])):
    label=plate_label(size) if winter or cavern else f'meridian-{size}p'
    config=crossing(size) if cavern else ['--config',root/'presets'/((label if winter else f'wallpaper-{size}p')+'.json')]
    if args.stills:
        frame=wallpaper(size) if cavern else [*config,'--preset','inside-ring','--no-loop',*specs]
        if winter:
            frame=[*config,'--preset','winter','--no-loop','--time',36,'--quality','ultra','--bounces',6,
                   '--spp',32,'--air-steps',24,'--sky-scale',.764,'--exposure',2.15,'--fog',1.37,'--snow',.78,'--full-lod']
        still(wall/(label+'.png'),frame,True)
    if args.video:
        first=logdir/(label+'-first.png')
        execute('render',first,config)
        execute('export',wall/(label+'.mp4'),config)
print('Art pass complete.',flush=True)
