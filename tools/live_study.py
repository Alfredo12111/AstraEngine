"""Compare live RT-64 sampling budgets with the same high-quality camera cuts.

Measurements only. Every PNG comes directly from ascii-render, before encoding.
The error metric uses average Rec.709 luma per character, including its unlit
background. This catches stroke density and foreground ink jointly.
"""
from argparse import ArgumentParser
from pathlib import Path
import json
import math
import subprocess
import tempfile
from rt64_collection import inspect_ink

ROOT = Path(__file__).resolve().parents[1]
CAMERAS = dict(winter=36, trellis=10, laboratory=49, duga=77, portrait=25, motorpool=12)
REFERENCE = '--quality ultra --spp 24 --bounces 6 --air-steps 24 --full-lod'
BUDGETS = {
    'standard': '--quality quality',
    'fine': '--quality fine',
    'fine4': '--quality fine --spp 4 --air-steps 16',
    'path2': '--quality fine --integrator path --spp 2 --bounces 2 --ao 0 --air-steps 16',
    'path3': '--quality fine --integrator path --spp 3 --bounces 3 --ao 0 --air-steps 16 --local-lights 2',
    'fine4base': '--quality fine --spp 4',
    'fine6': '--quality fine --spp 6',
    'path4': '--quality fine --integrator path --spp 4 --bounces 3 --ao 0 --local-lights 2',
    'path5': '--quality fine --integrator path --spp 5 --bounces 3 --ao 0 --local-lights 2',
}
NX, NY, DX, DY = 384, 120, 5, 9


def make_frame(exe, folder, camera, label, flags):
    file = folder / (camera+'-'+label+'.png')
    cmd = [exe, 'render', '--scene', 'rt64', '--preset', camera, '--backend', 'vulkan',
           '--time', str(CAMERAS[camera]), '--width', str(NX*DX), '--height', str(NY*DY),
           '--glyph-width', str(DX), '--glyph-height', str(DY), '--metadata', '--no-loop',
           *flags.split(), '--output', file, '--overwrite']
    result = subprocess.run(cmd, cwd=ROOT, capture_output=True, timeout=180)
    if result.returncode:
        raise RuntimeError(result.stderr.decode('utf-8', errors='replace')[-800:])
    grid = json.loads(file.with_suffix('.grid.json').read_bytes())
    if (grid['columns'], grid['rows']) != (NX, NY):
        raise ValueError('Unexpected character dimensions')
    inspect_ink(grid)
    return ''.join(grid['text']), cell_luma(file)


def cell_luma(file):
    rgb = subprocess.check_output(['ffmpeg', '-loglevel', 'error', '-threads', '1', '-i', file,
                                  '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'], timeout=45)
    step = NX * DX * 3
    if len(rgb) != step*NY*DY:
        raise ValueError('Wrong decoded dimensions')
    values = []
    for i in range(0, len(rgb), step*DY):
        rows = [rgb[y:y+step] for y in range(i, i+step*DY, step)]
        for x in range(0, step, 3*DX):
            stripes = b''.join(row[x:x+3*DX] for row in rows)
            values.append((.2126*sum(stripes[::3])+.7152*sum(stripes[1::3])+
                           .0722*sum(stripes[2::3]))/(DX*DY))
    return values


def compare(reference, candidate):
    a, b = reference[1], candidate[1]
    error = sorted(abs(x-y) for x, y in zip(a, b))
    n = len(error)
    if n != NX*NY:
        raise ValueError('Missing cells')
    return dict(meanAbsolute=sum(error)/n, rms=math.sqrt(sum(x*x for x in error)/n),
                p95=error[int(.95*n)], p99=error[int(.99*n)],
                meanBias=(sum(b)-sum(a))/n,
                sameCharacter=sum(x==y for x, y in zip(reference[0], candidate[0]))/n)


def measure(args, report, folder):
    """Unpaced work at the same time in the live crossing, before presentation."""
    samples = []
    for name in ('fine4base', 'fine6', 'path3', 'path4', 'path5'):
        for width,height in ((3440,1440),(3840,2160)):
            path = folder/f'{name}-{width}.json'
            cmd = [args.exe.resolve(),'benchmark','--backend','vulkan','--scene','rt64',
                   '--preset','winter','--time','34','--fps','30','--width',str(width),
                   '--height',str(height),*BUDGETS[name].split(),'--fixed','--frames','144',
                   '--report',path,'--overwrite']
            result = subprocess.run(cmd,cwd=ROOT,capture_output=True,timeout=300)
            if result.returncode:
                raise RuntimeError(result.stderr.decode('utf8',errors='replace')[-800:])
            data = json.loads(path.read_bytes())
            if data['frames']!=144 or data['configuration']['adaptive'] or data['tierFrames'][0]!=144:
                raise ValueError('Expected 144 fixed frames at full quality')
            samples.append(dict(name=name,flags=BUDGETS[name],report=data))
            print(f"{name} {width}x{height}, {data['renderFPS']:.2f} unpaced fps",flush=True)
    report.write_text(json.dumps(samples,indent=2)+'\n',encoding='utf8')


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('--exe',type=Path,default=ROOT/'.build/release/ascii-render.exe')
    parser.add_argument('--overwrite',action='store_true')
    parser.add_argument('--timings',action='store_true',help='Measure live settings without vsync at ultrawide and 4K instead of comparing pictures')
    parser.add_argument('--keep',action='store_true',help='Keep the unedited renders for visual inspection in out/live-study')
    args = parser.parse_args()
    out = ROOT/'out'
    out.mkdir(exist_ok=True)
    report = ROOT/'benchmarks/rt64'/('live-timings.json' if args.timings else 'live-study.json')
    report.parent.mkdir(exist_ok=True, parents=True)
    if report.exists() and not args.overwrite:
        parser.error(f'Use --overwrite to refresh {report.name}')
    with tempfile.TemporaryDirectory(dir=out) as temp:
        if args.timings:
            measure(args,report,Path(temp))
            return
        folder = out/'live-study' if args.keep else Path(temp)
        if args.keep and folder.exists() and not args.overwrite:
            parser.error('Use --overwrite to refresh existing study renders')
        folder.mkdir(exist_ok=True)
        results = {}
        for camera in CAMERAS:
            ref = make_frame(args.exe.resolve(),folder,camera,'reference',REFERENCE)
            results[camera] = {}
            for name,flags in BUDGETS.items():
                values = compare(ref,make_frame(args.exe.resolve(),folder,camera,name,flags))
                results[camera][name] = values
                print(f"{camera:<12s} {name:<10s} cell MAE {values['meanAbsolute']:.3f}  RMS {values['rms']:.3f}  p99 {values['p99']:.3f}", flush=True)
    means = {key:{metric:sum(case[key][metric] for case in results.values())/len(results)
                  for metric in results['winter'][key]} for key in BUDGETS}
    data = dict(fixedTimeCuts=CAMERAS, history=False, columns=NX, rows=NY, glyph=[DX,DY],
                metric='Mean Rec.709 luma across all pixels per glyph in 0..255 encoded RGB. Errors before video encoding.',
                reference=REFERENCE, recipes=BUDGETS, byView=results, meanAcrossViews=means)
    report.write_text(json.dumps(data,indent=2)+'\n',encoding='utf8')


if __name__=='__main__':
    main()
