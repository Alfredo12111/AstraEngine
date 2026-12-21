"""Collect hard checks from one Astra validation run. Keep each measurement separate."""
from pathlib import Path
from argparse import ArgumentParser
import json
import re
import subprocess
import tempfile
import hashlib
import os

from rt64_collection import inspect_ink, still_paths

root = Path(__file__).resolve().parents[1]
dest = root/'benchmarks/rt64'
parser = ArgumentParser(description=__doc__)
parser.add_argument('--exe',type=Path,default=root/'.build/release/ascii-render.exe')
parser.add_argument('--overwrite',action='store_true')
parser.add_argument('--capture',action='store_true',help='Run the Windows GPU comparison and the RT-64 validator before reading the logs')
args = parser.parse_args()
report = dest/'checks.json'
if report.exists() and not args.overwrite:
    parser.error('Use --overwrite to replace checks.json')


def check(value,message):
    if not value:
        raise RuntimeError(message)
    return value


def capture():
    """Capture fresh logs using only the validation files staged by build.ps1."""
    executable = args.exe.resolve(strict=True)
    layers = root/'.build/validation/bin'
    check((layers/'VkLayer_khronos_validation.json').is_file(),'First run build.ps1 -Preset release -Validation')
    folder = root/'out'
    folder.mkdir(exist_ok=True)
    env = dict(os.environ, VK_LAYER_PATH=str(layers), PATH=str(layers)+os.pathsep+os.environ['PATH'],
               VK_LAYER_ENABLES='VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT')
    for name,command in (
        ('rt-gpu-check.log',[executable.with_name('astra-gpu-tests.exe'),executable.parent/'shaders','--validation']),
        ('rt64-routes.log',[executable,'validate','--backend','vulkan','--scene','rt64']),
    ):
        log = folder/name
        if log.exists() and not args.overwrite:
            parser.error(f'Use --overwrite to replace {log}')
        print(f'Running {command[0].name}, writing {log.name}',flush=True)
        with log.open('wb') as stream:
            subprocess.run(command,env=env,stdout=stream,stderr=subprocess.STDOUT,cwd=root,check=True,timeout=600)


def read_log(name):
    data = (root/'out'/name).read_bytes()
    # PowerShell 5 and 7 can write different encodings when redirecting.
    return data.decode('utf16' if data.startswith(b'\xff\xfe') else 'utf-8-sig',errors='replace')


def routes():
    data = read_log('rt64-routes.log')
    check('PASS: all cells printable, finite camera samples' in data,'Route checks did not finish')
    dimensions = re.search(r'(\d+) instances, (\d+) unique triangles',data)
    bounds = {view:float(distance) for view,distance in
              re.findall(r'([\w-]+) \| sampled clearance >= ([\d.]+) metres',data)}
    check(len(bounds)==30 and min(bounds.values())>.11,'Unexpected camera clearance')
    return dict(instances=int(dimensions[1]),uniqueTriangles=int(dimensions[2]),paths=len(bounds),
                sampledClearanceLowerBoundsMetres=bounds)


def lighting():
    data = read_log('rt-gpu-check.log')
    check('GPU and CPU comparison passed' in data and 'VUID-' not in data,'Vulkan comparison')
    detail = {}
    for key,bad,n,difference,match in re.findall(
        r'RT-64 / (\S+)\s+Mismatched surfaces (\d+)/(\d+), relative HDR L1 (\S+), matched ASCII (\S+)',data):
        detail[key] = dict(cells=int(n),differentPrimary=int(bad),relativeHDRL1=float(difference),
                           equalGlyphFraction=float(match))
    check(len(detail)==14,'Expected 14 matched views')
    roll = []
    for mode,t,all_cells,sky,mean,delta in re.findall(
        r'(Independent|Stabilized) / t=(\S+) turnover (\S+), upper sky (\S+), mean coverage (\S+), coverage delta (\S+)',data):
        roll.append(dict(mode=mode,seconds=float(t),changedGlyphFraction=float(all_cells),
                         skyChangedGlyphFraction=float(sky),meanCoverage=float(mean),coverageDelta=float(delta)))
    check(len(roll)==3 and roll[1]['changedGlyphFraction']<roll[0]['changedGlyphFraction'],'Temporal sample checks')
    cuts = re.findall(r'Independent circular samples at (\d+x\d+) agree',data)
    check(len(cuts)==4 and 'Vulkan material edit and undo restored all 46080 cells' in data,'Loop and undo comparisons')
    return dict(cpuVsGpu=detail,temporal=roll,independentCuts=cuts,materialEditUndoCells=46080)


def gallery():
    pictures = []
    with tempfile.TemporaryDirectory(dir=root/'out') as tmp:
        for kind in ('gallery','wallpaper'):
            for file in sorted((root/kind/'rt64').glob('*.png')):
                data = file.with_suffix('.grid.json')
                grid = json.loads(data.read_bytes())
                red = inspect_ink(grid)
                text = '\n'.join(grid['text'])+'\n'
                check(all(32<=ord(c)<=126 or c=='\n' for c in text),file)
                check(file.with_suffix('.txt').read_text('ascii') == text,file)
                target = Path(tmp)/file.name
                subprocess.run([args.exe.resolve(),'replay','--input',data,'--output',target],cwd=root,check=True,timeout=120)
                pixels = file.read_bytes()
                check(pixels==target.read_bytes(),file)
                pictures.append(dict(path=file.relative_to(root).as_posix(),columns=grid['columns'],rows=grid['rows'],
                                     redCells=red,distinctCharacters=len(set(text)-{'\n'}),sha256=hashlib.sha256(pixels).hexdigest()))
    check({item['path'] for item in pictures}==still_paths(),'Gallery and wallpaper sets must match their recipes')
    return pictures


if __name__=='__main__':
    if args.capture:
        capture()
    info=dict(geometry=routes(),render=lighting(),exactReplays=gallery())
    report.write_text(json.dumps(info,indent=2)+'\n',encoding='utf-8')
    print(f"Camera, backend, cuts, stability, palette and {len(info['exactReplays'])} exact replays verified.")
