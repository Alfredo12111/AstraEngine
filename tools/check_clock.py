"""Sample the live outdoor clock around sign changes and at long offsets.

This is a fixed-cut test without temporal history. It complements, and cannot
replace, the paced desktop test in check_watch.py.
"""
import argparse
import json
from pathlib import Path
import statistics
import subprocess
import tempfile

from rt64_collection import inspect_ink


ROOT = Path(__file__).resolve().parents[1]
# Exactly representable through one week, even in single precision.
DT = 1 / 16
OFFSETS = [0, 1800, 86400, 604800]
WINDOWS = [900, 1800]
STEP_POSITIONS = [-2, -1, 0, 1, 2]


def compare(a, b):
    glyphs, ink = a
    glyphs2, ink2 = b
    delta = [abs(p-q) for p,q in zip(ink,ink2,strict=True)]
    return dict(
        differingGlyphs=sum(x!=y for x,y in zip(glyphs,glyphs2,strict=True)),
        differingInks=sum(d>0 for d in delta),
        inkMAE=statistics.mean(delta),
        maxInkStep=max(delta),
    )


def sample(executable, backend):
    # Keep the cloud, steam, low mist and flake motion. Other groups have
    # independent periods and must stay still for this comparison.
    args = ['render','--scene','rt64','--preset','wallpaper','--backend',backend,
            '--threads','2','--quality','quality','--no-loop','--fixed-noise',
            '--no-tracking','--no-vegetation','--no-traffic','--no-beacons',
            '--width','960','--height','540','--glyph-width','5','--glyph-height','9']
    moments = {t+i*DT for t in WINDOWS for i in STEP_POSITIONS}
    moments.update(t+u for t in OFFSETS for u in (0,DT,900))
    moments.update((450, 2700))
    result = {}
    with tempfile.TemporaryDirectory(prefix='Astra weather ') as folder:
        for index, t in enumerate(sorted(moments)):
            grid = Path(folder) / f'{index}.grid.json'
            run = subprocess.run([executable,*args,'--time',str(t),'--output',grid],
                                 cwd=ROOT,capture_output=True,timeout=120)
            if run.returncode:
                raise RuntimeError(run.stderr.decode('utf-8', errors='replace')[-1200:])
            info = json.loads(grid.read_bytes())
            if inspect_ink(info) or info['columns']!=192 or info['rows']!=60:
                raise ValueError(f'Unexpected grid size or colored ink at {t}')
            result[t] = (''.join(info['text']), bytes.fromhex(''.join(info['rgb']))[::3])
    return result, args


def measure(backend, samples, args):
    comparisons = []
    for start in (0,DT,900):
        for offset in OFFSETS[1:]:
            end = start+offset
            diff = compare(samples[start], samples[end])
            # At odd half cycles, std::remainder can choose either signed
            # representation of pi. The continuous limit is the same.
            if diff['differingGlyphs']>15 or diff['inkMAE']>.05:
                raise ValueError(f'{backend} clock lost precision between {start} and {end}: {diff}')
            comparisons.append(dict(t1=start,t2=end,**diff))
    control = compare(samples[0], samples[450])
    if control['differingGlyphs']<100 or control['inkMAE']<1:
        raise ValueError('Air did not change in the 450-second control')
    checks = []
    for t in WINDOWS:
        values = [compare(samples[t+i*DT],samples[t+(i+1)*DT]) for i in STEP_POSITIONS[:-1]]
        baseline = statistics.mean((values[0]['inkMAE'],values[3]['inkMAE']))
        if baseline==0 or not all(0.5*baseline < x['inkMAE'] < 1.6*baseline for x in values[1:3]):
            raise ValueError(f'{backend} weather step discontinuity at {t}: {values}')
        checks.append(dict(time=t,steps=values,controlInkMAE=baseline))
    return dict(backend=backend,arguments=args,rows=60,columns=192,sampleCount=len(samples),
                stepSeconds=DT,windows=checks,samePhase=comparisons,controlAt450=control)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('executable', type=Path)
    parser.add_argument('--backend', choices=('cpu','vulkan'), default='cpu')
    parser.add_argument('--output', type=Path)
    parser.add_argument('--overwrite',action='store_true')
    options = parser.parse_args()
    target = options.output or ROOT / f'benchmarks/rt64/clock-{options.backend}.json'
    if target.exists() and not options.overwrite:
        parser.error(f'Use --overwrite to replace {target}')
    samples, args = sample(options.executable.resolve(strict=True),options.backend)
    record = measure(options.backend,samples,args)
    target.parent.mkdir(exist_ok=True,parents=True)
    target.write_text(json.dumps(record,indent=2)+'\n',encoding='utf8')
    print(f"{options.backend}: {len(samples)} samples, {len(record['samePhase'])} pairs, "
          f"{len(record['windows'])} boundary checks, {len(samples[0][0])} cells")


if __name__ == '__main__':
    main()
