"""One process per run. Only the eight warm-up frames are excluded from throughput."""
import argparse
import json
from pathlib import Path
import subprocess
import sys
import time

root=Path(__file__).resolve().parent.parent
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--exe',type=Path,default=root/'.build/release/ascii-render.exe')
parser.add_argument('--cpu-only',action='store_true')
parser.add_argument('--overwrite',action='store_true')
parser.add_argument('--only',action='append')
parser.add_argument('--scene',choices=['meridian','rt64'],default='meridian')
parser.add_argument('--soak',action='store_true',help='Also include the 32,400-frame RT-64 run')
opts=parser.parse_args()
winter=opts.scene=='rt64'
folder=root/'benchmarks'/('rt64' if winter else '')
folder.mkdir(exist_ok=True,parents=True)
exe=opts.exe.resolve()
cases=[
    ('gpu-cold',300,'--width 2560 --height 1440 --quality quality --cold'),
    ('gpu-quality',480,'--width 2560 --height 1440 --quality quality'),
    ('gpu-performance',600,'--preset performance --width 2560 --height 1440 --glyph-width 10 --glyph-height 18 --fps 60'),
    ('gpu-fine',300,'--width 2560 --height 1440 --quality fine'),
    ('gpu-terminal',600,'--quality compact --columns 140 --rows 50 --aspect 1.9 --mono'),
    ('gpu-wallpaper',360,'--width 3840 --height 2160 --preset wallpaper --quality wallpaper --duration 30 --loop'),
    ('gpu-ultra',35,'--config presets/ultra.json'),
    ('gpu-still',150,'--width 1920 --height 1080 --quality quality --paused --diagnostics'),
    ('gpu-accumulate',150,'--width 1920 --height 1080 --quality quality --paused --vary-noise --diagnostics'),
    ('gpu-moving',180,'--width 1920 --height 1080 --quality quality --diagnostics'),
    ('gpu-ring-motion',180,'--width 1920 --height 1080 --preset crossing --no-tour --quality quality --diagnostics'),
    ('gpu-industrial',240,'--preset industrial --width 2560 --height 1440 --quality quality'),
    ('gpu-studio',180,'--scene studio --quality quality'),
    ('gpu-resonance',180,'--scene resonance --quality quality'),
    ('gpu-max',120,'--sectors 96 --lattice 8 --rings 5 --detail 2 --scale 8 --width 2560 --height 1440'),
    ('cpu-terminal',120,'--quality compact --columns 140 --rows 50 --aspect 1.9 --mono'),
    ('cpu-large-terminal',90,'--quality compact --columns 160 --rows 60 --aspect 1.9 --mono'),
    ('cpu-preview',100,'--quality performance --width 1280 --height 720 --adaptive --glyph-width 9 --glyph-height 16'),
    ('cpu-quality',20,'--quality quality --width 1920 --height 1080')
]
if winter:
    # Each quality run samples the crossing in the shot over the access road.
    base='--scene rt64 --time 33 --fps 60 '
    watch='--config presets/rt64-watch.json '
    cases=[
        ('gpu-cold',300,base+'--width 2560 --height 1440 --quality quality --cold'),
        ('gpu-1080p',480,base+'--width 1920 --height 1080 --quality quality'),
        ('gpu-1440p',480,base+'--width 2560 --height 1440 --quality quality'),
        ('gpu-ultrawide',480,base+'--width 3440 --height 1440 --quality quality'),
        ('gpu-2160p',480,base+'--width 3840 --height 2160 --quality quality'),
        ('gpu-wallpaper',360,watch+'--width 3840 --height 2160 --time 27'),
        ('gpu-fine',240,base+'--width 2560 --height 1440 --quality fine'),
        ('gpu-ultra',30,base+'--width 1920 --height 1080 --quality ultra --full-lod --air-steps 24 --spp 24 --bounces 6'),
        ('gpu-quiet-snow',180,'--scene rt64 --time 5 --fps 30 --width 1920 --height 1080 --quality wallpaper --diagnostics'),
        ('gpu-passage',180,base+'--width 1920 --height 1080 --quality wallpaper --diagnostics'),
        ('gpu-approach',240,base+'--preset approach --width 2560 --height 1440 --quality quality'),
        ('gpu-assembly',360,base+'--preset assembly --width 2560 --height 1440 --quality quality'),
        ('gpu-curtain',240,base+'--preset drift --width 2560 --height 1440 --quality quality'),
        ('gpu-terminal',420,base+'--quality compact --columns 140 --rows 50 --aspect 1.9 --mono'),
        ('cpu-terminal',120,base+'--quality compact --columns 140 --rows 50 --aspect 1.9 --mono'),
        ('cpu-large-terminal',90,base+'--quality compact --columns 160 --rows 60 --aspect 1.9 --mono'),
        ('cpu-preview',100,base+'--quality performance --width 1280 --height 720 --adaptive --glyph-width 9 --glyph-height 16'),
    ]
    if opts.soak:
        cases.append(('gpu-soak',32400,watch+'--width 1920 --height 1080'))
if opts.only:
    names=set(opts.only)-{c[0] for c in cases}
    if names: parser.error('Unknown profiles '+str(sorted(names)))
for name,n,spec in cases:
    if opts.only and name not in opts.only: continue
    cpu=name.startswith('cpu-')
    if not cpu and opts.cpu_only: continue
    path=folder/(name+'.json')
    cmd=['benchmark','--backend','cpu' if cpu else 'vulkan',*spec.split(),'--frames',str(n),'--report',path.relative_to(root).as_posix()]
    if opts.overwrite: cmd.append('--overwrite')
    t=time.monotonic()
    p=subprocess.run([exe,*cmd],cwd=root,capture_output=True,text=True,timeout=2400 if n>=1800 else 420)
    if p.returncode: sys.exit(name+' failed: '+p.stderr[-600:])
    j=json.loads(path.read_text(encoding='utf-8'))
    assert j['frames']==n and j['work']['primary']>0
    if winter:
        assert 'RT-64' in j['scene'] and j['weather']['tracking']
        if name=='gpu-soak':
            segments=j['checkpoints']
            assert segments[-1]['frames']==n and len(segments)>=60
            assert all(item['blockFPS']>0 for item in segments)
    j['processSeconds']=time.monotonic()-t
    j['command']='ascii-render '+' '.join(cmd)
    path.write_text(json.dumps(j,indent=2)+'\n',encoding='utf-8')
    print(f"{name:20s} {j['columns']:4}x{j['rows']:<3} {j['renderFPS']:8.2f} fps",flush=True)
