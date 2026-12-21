"""Decode each frame and check a rendered loop. Needs ffprobe and ffmpeg on PATH."""
import argparse
import json
import operator
from pathlib import Path
import re
import statistics
import subprocess
import tempfile

root=Path(__file__).resolve().parent.parent
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--size',action='append',choices=['1080','1440','2160','ultrawide'])
parser.add_argument('--scene',choices=['meridian','rt64'],default='meridian')
opts=parser.parse_args()
winter=opts.scene=='rt64'
if winter:
    from rt64_collection import SIZES, label
elif 'ultrawide' in (opts.size or []):
    parser.error('Select --scene rt64 for ultrawide')
def inspect(size):
    name=label(size) if winter else f'meridian-{size}p'
    width,height=SIZES[size] if winter else (int(size)*16//9,int(size))
    folder='rt64' if winter else ''
    mp4=root/'wallpaper'/folder/(name+'.mp4')
    log=root/'out/art'/folder/(name+'.mp4.log')
    first=root/'out/art'/folder/(name+'-first.png')
    seconds,fps=(120,24) if winter else (30,30)
    count=seconds*fps
    if not first.exists() or not log.exists():
        raise RuntimeError('Use tools/art.py --video to generate movie and reference data first.')
    text=log.read_text(encoding='utf-8')
    endpoint=re.search(r'Verified periodic endpoint across (\d+) cells',text)
    assert endpoint and 'Published' in text
    wall=re.search(r' in ([\d.]+) s\. Rendering and readback took ([\d.]+) s',text)
    info=json.loads(subprocess.check_output(['ffprobe','-v','error','-show_streams','-of','json',mp4],timeout=90))
    assert len(info['streams'])==1
    stream=info['streams'][0]
    assert stream['height']==height and stream['width']==width
    assert stream['codec_name']=='h264' and stream['pix_fmt']=='yuv420p'
    assert stream['r_frame_rate']==f'{fps}/1' and int(stream['nb_frames'])==count and float(stream['duration'])==seconds
    if winter:
        preset=json.loads((root/'presets'/(name+'.json')).read_bytes())['render']
        cells=width//preset['glyphWidth']*(height//preset['glyphHeight'])
        assert int(endpoint.group(1))==cells, (cells,endpoint.group(1))
    def ffmpeg(*args):
        return subprocess.run(['ffmpeg','-hide_banner','-nostdin','-nostats','-xerror','-threads','3',*args],
                              capture_output=True,check=True,timeout=420)
    with tempfile.TemporaryDirectory() as temp:
        actual=Path(temp)/'frame.png'
        ffmpeg('-i',mp4,'-frames:v','1',actual)
        def metric(filt,pattern):
            p=ffmpeg('-i',actual,'-i',first,'-lavfi',filt,'-f','null','-')
            return float(re.search(pattern,p.stderr.decode('utf-8',errors='replace')).group(1))
        ssim=metric('ssim',r'All:([0-9.]+)')
        psnr=metric('psnr',r'average:([0-9.]+)')
    assert ssim>.98 and psnr>36,(ssim,psnr)
    # Count decoded frames and look for unusually abrupt transitions. This
    # small luma signal is for temporal QA only. No resampled frame is shipped.
    small=ffmpeg('-loglevel','error','-i',mp4,'-vf',f'scale={round(90*width/height)}:90:flags=area,format=gray',
                 '-f','rawvideo','pipe:1').stdout
    n=round(90*width/height)*90
    assert len(small)==n*count
    frames=[small[i:i+n] for i in range(0,len(small),n)]
    def distance(a,b):
        return sum(map(abs,map(operator.sub,a,b)))/n
    steps=[distance(a,b) for a,b in zip(frames,frames[1:])]
    seam=distance(frames[0],frames[-1])
    means=[sum(f)/n for f in frames]
    assert min(means)>2 and min(steps)>0 and seam>0
    assert seam<max(steps)*1.6 and seam<statistics.median(steps)*4,(seam,max(steps))
    report={
        'file':mp4.name,'bytes':mp4.stat().st_size,'width':stream['width'],'height':height,'codec':stream['codec_name'],
        'pixelFormat':stream['pix_fmt'],'frames':len(frames),'fps':fps,'seconds':seconds,'audio':False,
        'exactLoopCellsCompared':int(endpoint.group(1)),'firstFrameRGB':{'ssim':ssim,'psnrDb':psnr},
        f'stepMeanAbsoluteLumaDifference{n//90}x90':{'first':steps[0],'median':statistics.median(steps),
            'p95':sorted(steps)[int(len(steps)*.95)],'maximum':max(steps),'last':steps[-1],'wrap':seam},
        'encodingSeconds':float(wall.group(1)) if wall else None,
        'rendererAndReadbackSeconds':float(wall.group(2)) if wall else None
    }
    folder=root/'benchmarks'/folder
    folder.mkdir(exist_ok=True,parents=True)
    (folder/(name+'-movie.json')).write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print(f'{mp4.name} passed {count} decoded frames. First frame SSIM {ssim:.5f}, PSNR {psnr:.2f} dB. '
          f'Wrap {seam:.3f}, median step {statistics.median(steps):.3f}, max step {max(steps):.3f}.',flush=True)
for h in opts.size or (SIZES if winter else ['1080','1440','2160']):
    inspect(h)
