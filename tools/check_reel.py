"""Review native shot boundaries and motion in a decoded Astra film."""
from pathlib import Path
import argparse
import json
import operator
import statistics
import subprocess

root = Path(__file__).resolve().parents[1]
ap = argparse.ArgumentParser(description=__doc__)
ap.add_argument('--overwrite', action='store_true')
ap.add_argument('--scene', choices=('rt64','crystal-cavern'), default='rt64')
args = ap.parse_args()
if args.scene == 'rt64':
    from rt64_collection import FILM
else:
    from cavern_collection import FILM
folder = root/'benchmarks'/args.scene
meta = json.loads((folder/'film.json').read_bytes())
path = root/'gallery'/args.scene/meta['file']
report = folder/'film-motion.json'
if report.exists() and not args.overwrite:
    ap.error('Use --overwrite to replace film-motion.json')
if len(meta['shots']) != len(FILM) or path.stat().st_size != meta['bytes']:
    raise ValueError('Regenerate the tour with tools/flight.py --scene '+args.scene)
# Read a small area-weighted diagnostic signal. Never write it back to the film.
pixels = subprocess.check_output([
    'ffmpeg','-loglevel','error','-xerror','-nostdin','-threads','3','-filter_threads','2','-i',path,
    '-vf','scale=160:90:flags=area,format=gray','-f','rawvideo','pipe:1'], timeout=360)
area = 160*90
frames = [pixels[k:k+area] for k in range(0,len(pixels),area)]
if len(pixels)!=area*meta['decodedFrames']:
    raise ValueError('Decode length mismatch')
steps = [sum(map(abs,map(operator.sub,a,b)))/area for a,b in zip(frames,frames[1:])]
rows = []
start = 0
for shot,(camera,t,duration,opts) in zip(meta['shots'],FILM):
    if (shot['firstFrame'],shot['camera'],shot['sceneStartSecond'],shot['seconds'],shot['settings']) != (
        start,camera,t,duration,opts):
        raise ValueError('Timeline mismatch at '+camera)
    end = start + duration*meta['fps']
    motion = steps[start:end-1]
    light = [sum(frame)/area for frame in frames[start:end]]
    mean = statistics.mean(light)
    peak = max(motion)
    median = statistics.median(motion)
    if min(light)<3 or max(light)>192 or min(motion)<=0:
        raise ValueError('Uniform, clipped or repeated frame in '+camera)
    print(f'{camera:<12s} mean {mean:4.1f}, motion median {median:4.2f}, high {peak:4.2f}, cut {steps[start-1] if start else 0:5.2f}')
    rows.append(dict(camera=camera,firstFrame=start,lastFrame=end-1,minLuma=min(light),meanLuma=mean,
                     maxLuma=max(light),cutFromPrior=steps[start-1] if start else None,
                     leastChange=min(motion),medianChange=median,maxChange=peak,
                     largestStepToFrame=start+motion.index(peak)+1))
    start=end
if start!=len(frames):
    raise ValueError('Trailing frames outside the cut list')
report.write_text(json.dumps(dict(frames=len(frames),signal='160x90 area, 8-bit luma',
                                  withinShotMeanAbsoluteDifferences=rows),indent=2)+'\n',encoding='utf-8')
