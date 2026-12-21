"""Check two paced desktop runs and the accelerated RT-64 trace.

Run the measurements in docs/BUILD.md first. Keep the three frame clocks,
renderer budgets and resident sets separate.
"""
import argparse
import hashlib
import json
from pathlib import Path
import statistics
import subprocess
import tempfile

from rt64_collection import inspect_ink

root = Path(__file__).resolve().parents[1]
folder = root/'benchmarks/rt64'


def check(value, reason):
    if not value:
        raise ValueError(reason)


def sample_stats(values):
    return dict(first=values[0],last=values[-1],minimum=min(values),maximum=max(values),
                median=statistics.median(values),lastMinusFirst=values[-1]-values[0])


def continuity(report, frame, sim, resident, device, seconds=1800):
    points = report['checkpoints']
    check('RT-64' in report['scene'] and report['preset']=='wallpaper','Wrong scene')
    check(len(points)>=seconds//30,'Too few checkpoints')
    for key in (frame, sim, 'elapsedMs'):
        check(all(a[key]<b[key] for a,b in zip(points,points[1:])),f'{key} did not advance at every checkpoint')
    check(points[-1][sim] >= seconds-60, 'Incomplete simulation clock')
    check(all(p[device]>0 and p[resident]>0 for p in points), 'Missing memory measurement')
    # Drop the first two minutes for the low-to-high working set comparison.
    steady = [p for p in points if p[sim]>=120]
    check(len(steady)>=seconds//30-8, 'Too few samples after startup')
    rss = [p[resident] for p in steady]
    return dict(checkpointCount=len(points),lastSimulationSecond=points[-1][sim],
                rendererBytes=sample_stats([p[device] for p in points]),
                workingBytesAfter120s=sample_stats(rss),
                lastMinusFirstFiveMedianBytes=statistics.median(rss[-5:])-statistics.median(rss[:5]))


def paced(d, capture=False):
    width,height,seconds = (3840,2160,600) if capture else (3440,1440,1800)
    check(d['format']=='astra.presentation' and d['hidden'] and d['swapchain']=='Vulkan','Wrong presentation route')
    check((d['width'],d['height'],d['cap'],d['frames'])==(width,height,18,18*seconds+1),'Wrong presentation workload')
    check(d['samples']==d['frames']-d['warmup'],'Missing intervals')
    check(d['elapsedMs']>(seconds-10)*1000,'Paced run shorter than expected')
    summary = continuity(d,'frame','simulationSeconds','workingBytes','rendererBytes',seconds)
    # The first checkpoint is taken at first presentation. Subsequent points
    # correspond to elapsed wall-clock multiples of 30 seconds.
    points = d['checkpoints']
    block = [1000.*(b['frame']-a['frame'])/(b['elapsedMs']-a['elapsedMs']) for a,b in zip(points,points[1:])]
    summary.update(frames=d['frames'],elapsedSeconds=d['elapsedMs']/1000,rate=d['presentFPS'],
                   intervalMs=d['intervalMs'],checkpointFPS=sample_stats(block),
                   highestSampledTier=max(x['tier'] for x in points),
                   peakWorkingBytes=max(x['peakWorkingBytes'] for x in points))
    log = root/'out/rt64'/('desktop-capture-4k.log' if capture else 'desktop-quiet-30min.log')
    if log.is_file():
        raw = log.read_bytes()
        text = raw.decode('utf16' if raw.startswith(b'\xff\xfe') else 'utf-8-sig', errors='replace')
        marker = 'Vulkan swapchain vs. atlas at '
        lines = [s for s in text.splitlines() if marker in s]
        check(lines==[marker+f'{width}x{height}: 0 unequal channels']*2,'First or final atlas readback differs')
        summary['surfaceChecks'] = lines
    return summary


def verify_frame(exe):
    # The capture is from the live clock. Its actual weather varies with
    # pacing, so replay its recorded grid instead of requiring a fixed hash.
    base = root/'out/rt64/watch-frame'
    grid = base.with_suffix('.grid.json')
    data = json.loads(grid.read_bytes())
    check((data['columns'],data['rows'],data['width'],data['height'])==(640,216,3840,2160),'4K capture size')
    red = inspect_ink(data)
    check(base.with_suffix('.txt').read_text(encoding='ascii')=='\n'.join(data['text'])+'\n','4K text')
    source = base.with_suffix('.png').read_bytes()
    with tempfile.TemporaryDirectory(dir=root/'out') as folder_name:
        image = Path(folder_name)/'replay.png'
        subprocess.run([exe,'replay','--input',grid,'--output',image],check=True,timeout=90)
        check(image.read_bytes()==source,'4K replay mismatch')
    return dict(frame=6049,cells=data['columns']*data['rows'],redInks=red,bytes=len(source),
                sha256=hashlib.sha256(source).hexdigest(),exactReplay=True)


def accelerated(d):
    check(d['format']=='astra.benchmark' and d['frames']==32400,'Wrong unpaced workload')
    check(d['checkpoints'][-1]['frames']==d['frames'],'Missing final checkpoint')
    summary = continuity(d,'frames','simulatedSeconds','workingSet','allocator')
    summary.update(frames=d['frames'],elapsedSeconds=d['measurementMs']/1000,rate=d['renderFPS'],
                   checkpointFPS=sample_stats([p['blockFPS'] for p in d['checkpoints']]),
                   tierFrames=d['tierFrames'],peakWorkingBytes=d['memoryBytes']['peakWorkingSet'])
    return summary


if __name__=='__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--overwrite',action='store_true')
    parser.add_argument('--capture-exe',type=Path,help='Also check the 10-minute 4K window and replay the capture')
    args = parser.parse_args()
    output = folder/'watch-checks.json'
    if output.exists() and not args.overwrite:
        parser.error('Use --overwrite to replace watch-checks.json')
    results = dict(paced=paced(json.loads((folder/'desktop-quiet-30min.json').read_bytes())),
                   accelerated=accelerated(json.loads((folder/'gpu-soak.json').read_bytes())))
    if args.capture_exe:
        results['capture4K'] = paced(json.loads((folder/'desktop-capture-4k.json').read_bytes()),True)
        results['capture4K']['snapshot'] = verify_frame(args.capture_exe.resolve(strict=True))
    for key,result in results.items():
        print(f"{key}: {result['frames']} frames, {result['rate']:.2f} fps, {result['checkpointCount']} checkpoints")
    output.write_text(json.dumps(results,indent=2)+'\n',encoding='utf8')
