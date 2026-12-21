"""Measure Windows console writes with the real ConPTY regression harness."""
import argparse
import json
from pathlib import Path
import sys

root = Path(__file__).resolve().parents[1]
if sys.platform != 'win32':
    sys.exit('Windows ConPTY only. Use terminal --report inside a Linux terminal instead.')
sys.path.insert(0, str(root / 'tests'))
from console import run

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--exe', type=Path, default=root/'.build/release/ascii-render.exe')
parser.add_argument('--overwrite', action='store_true')
parser.add_argument('--cpu-only', action='store_true')
parser.add_argument('--scene', choices=('meridian','rt64'), default='meridian')
args = parser.parse_args()
folder = root / 'benchmarks' / ('rt64' if args.scene=='rt64' else '')
folder.mkdir(exist_ok=True, parents=True)
cases = [
    ('vulkan', 'truecolor', 140, 50),
    ('cpu', 'mono', 140, 50),
    ('vulkan', 'truecolor', 160, 60),
    ('cpu', 'truecolor', 160, 60)
]
if args.scene=='rt64':
    cases.append(('vulkan','truecolor',210,72))
for backend, color, cols, rows in cases:
    if args.cpu_only and backend != 'cpu':
        continue
    report = folder / f'conpty-{backend}-{cols}.json'
    if report.exists() and not args.overwrite:
        parser.error(f'{report.name} exists. Use --overwrite to refresh it.')
    flags = ['--backend', backend, '--quality', 'compact', '--columns', str(cols), '--rows', str(rows),
             '--color', color, '--aspect', '1.9', '--fps', '30', '--frames', '99', '--report', str(report)]
    if args.scene=='rt64':
        if cols==210:
            flags[2:4]=['--config',str(root/'presets/rt64-terminal.json')]
        flags.extend(['--scene','rt64','--time','34'])
    if args.overwrite:
        flags.append('--overwrite')
    run(flags, executable=args.exe.resolve(), dimensions=(cols+1, rows), profile=True)
    result = json.loads(report.read_bytes())
    assert result['frames'] == 99 and result['samples'] == 91 and result['swapchain'] == 'terminal'
    assert result['color'] == color and (result['columns'], result['rows']) == (cols, rows)
    assert result['presentFPS'] > 0 and result['intervalMs']['p95'] > 0
    print(f"{report.name}   {result['presentFPS']:.2f} fps, p95 {result['intervalMs']['p95']:.2f} ms", flush=True)
