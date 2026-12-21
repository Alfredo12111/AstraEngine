"""Assemble a silent tour entirely from native Astra movie exports."""
import argparse
from pathlib import Path
import json
import os
import subprocess
import tempfile

root=Path(__file__).resolve().parent.parent
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--exe',type=Path,default=root/'.build/release/ascii-render.exe')
parser.add_argument('--overwrite',action='store_true')
parser.add_argument('--scene',choices=('meridian','rt64','crystal-cavern'),default='meridian')
parser.add_argument('--backend',choices=('auto','vulkan','cpu'),default='auto')
args=parser.parse_args()
winter=args.scene=='rt64'
cavern=args.scene=='crystal-cavern'
subset=args.scene if winter or cavern else ''
folder=root/'gallery'/subset
folder.mkdir(exist_ok=True,parents=True)
dest=folder/('selenite.mp4' if cavern else 'winter-watch.mp4' if winter else 'meridian-flight.mp4')
if dest.exists() and not args.overwrite: parser.error('Use --overwrite if replacing your previous film.')
shots=[
    ('inside-ring',0,12,''),
    ('crossing',28,10,''),
    ('industrial',34,9,''),
    ('axial-abyss',22,10,''),
    ('exterior',4,10,''),
    ('wallpaper',16,9,'')
]
if winter:
    from rt64_collection import FILM as shots
elif cavern:
    from cavern_collection import FILM as shots
fps=24 if subset else 30
length_seconds=sum(shot[2] for shot in shots)
pitch=(5,9) if subset else (7,12)
out=root/'out/art'/subset
out.mkdir(exist_ok=True, parents=True)
def probe(path,seconds,count=False):
    extra=['-count_frames'] if count else []
    info=json.loads(subprocess.check_output(['ffprobe','-v','error','-threads','3',*extra,
                              '-show_streams','-of','json',path],timeout=600))['streams']
    v=info[0]
    assert len(info)==1 and v['codec_name']=='h264' and v['width']==1920 and v['height']==1080
    assert v['r_frame_rate']==f'{fps}/1' and int(v['nb_frames'])==seconds*fps
    assert abs(float(v['duration'])-seconds)<.001
    if count: assert int(v['nb_read_frames'])==seconds*fps
    return v

with tempfile.TemporaryDirectory(dir=out,prefix='flight') as temp:
    work=Path(temp)
    playlist=[]
    shots_json=[]
    elapsed=0
    for i,(view,t,length,overrides) in enumerate(shots):
        file=work/f'clip{i}.mp4'
        cmd=[args.exe.resolve(),'export','--scene',args.scene,'--backend',args.backend,'--preset',view,
             '--quality','fine','--spp','6','--no-loop','--time',str(t),'--duration',str(length),
             '--fps',str(fps),'--width','1920','--height','1080','--glyph-width',str(pitch[0]),
             '--glyph-height',str(pitch[1]),'--crf','13',*overrides.split(),'--output',file]
        print(f'{i+1:02d}  {elapsed:3d} s   {view}   {length} s',flush=True)
        with (out/f'flight{i}.log').open('wb') as report:
            subprocess.run(cmd,check=True,stdout=report,stderr=subprocess.STDOUT,timeout=3600)
        probe(file,length)
        playlist.append('file '+file.name)
        shots_json.append(dict(camera=view,firstFrame=fps*elapsed,seconds=length,sceneStartSecond=t,settings=overrides))
        elapsed+=length
    (work/'list.txt').write_text('\n'.join(playlist)+'\n',encoding='ascii')
    result=work/'flight.mp4'
    # Keep cuts exactly on the reported frame boundaries. No compositing.
    subprocess.run(['ffmpeg','-hide_banner','-loglevel','error','-nostdin','-n','-f','concat','-safe','1',
                  '-i','list.txt','-map','0:v:0','-an','-c:v','copy','-movflags','+faststart',result],cwd=work,check=True,timeout=420)
    video=probe(result,length_seconds,True)
    subprocess.run(['ffmpeg','-hide_banner','-loglevel','error','-xerror','-threads','3','-i',result,
                    '-f','null','-'],check=True,timeout=600)
    if args.overwrite: os.replace(result,dest)
    elif os.name=='nt': os.rename(result,dest)
    else: os.link(result,dest)
    if subset:
        audit=dict(file=dest.name,bytes=dest.stat().st_size,width=1920,height=1080,columns=1920//pitch[0],
                   rows=1080//pitch[1],codec='h264',pixelFormat=video['pix_fmt'],audio=False,fps=fps,
                   seconds=elapsed,decodedFrames=int(video['nb_read_frames']),shots=shots_json)
        evidence=root/'benchmarks'/subset
        evidence.mkdir(exist_ok=True,parents=True)
        (evidence/'film.json').write_text(json.dumps(audit,indent=2)+'\n',encoding='utf8')
    print(f"{dest.name}, {dest.stat().st_size:,} bytes, decoded {int(video['nb_read_frames']):,} frames.",flush=True)
