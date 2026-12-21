"""Check the visible response of individual cavern settings in packed ASCII cells."""
import argparse
import json
import subprocess
import tempfile
from pathlib import Path

# Each move changes one control, keeping the geometry, camera, time and sampling fixed.
STUDIES = {
    'forest': [('--sparkle', '0'), ('--transparency', '0'), ('--interfaces', '1')],
    'confluence': [('--no-reflections',), ('--ripples', '0'), ('--water-visibility', '800')],
    'plunge': [('--flow', '0'), ('--falls', '0')],
    'submerged': [('--caustics', '0'), ('--particles', '0')],
    'vault': [('--mist', '0'), ('--mist-steps', '3')],
    'foxfire': [('--biology', '0')],
}
ROOT = Path(__file__).resolve().parents[1]


def unpack(path):
    data = json.loads(path.read_bytes())
    cols, rows = data['columns'], data['rows']
    if (cols, rows) != (384, 120) or data['background'] != '000000':
        raise RuntimeError('Unexpected grid or background')
    if (len(data['text']) != rows or len(data['rgb']) != rows or
            any(len(row) != cols for row in data['text']) or
            any(len(row) != 6 * cols for row in data['rgb'])):
        raise RuntimeError('Malformed cell data')
    glyphs = ''.join(data['text']).encode('ascii')
    if min(glyphs) < 32 or max(glyphs) > 126:
        raise RuntimeError('Non-printable glyph')
    rgb = bytes.fromhex(''.join(data['rgb']))
    # Blank cells, whatever their assigned ink, emit no foreground.
    return [(c, rgb[3*i:3*i+3] if c != 32 else bytes(3)) for i, c in enumerate(glyphs)]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--exe', type=Path, default=ROOT/'.build/release/ascii-render.exe')
    p.add_argument('--backend', choices=('vulkan', 'cpu'), default='vulkan')
    p.add_argument('--report', type=Path)
    p.add_argument('--overwrite', action='store_true')
    args = p.parse_args()
    exe = args.exe.resolve(strict=True)
    if args.report and args.report.exists() and not args.overwrite:
        p.error('Choose a fresh report or use --overwrite.')
    flags = ['--scene', 'crystal-cavern', '--backend', args.backend, '--quality', 'fine',
             '--width', '1920', '--height', '1080', '--time', '26', '--spp', '5']
    result = {'settings': flags, 'columns': 384, 'rows': 120, 'baselinesRepeated': True, 'tests': []}
    with tempfile.TemporaryDirectory(prefix='Astra controls ') as temp:
        def render(view, change=(), suffix=''):
            name = view + ''.join(change) + suffix
            path = Path(temp)/(name+'.json')
            subprocess.run([exe, 'render', *flags, '--preset', view, *change, '--output', path],
                           check=True, timeout=420, stdout=subprocess.DEVNULL)
            return unpack(path)

        for view, changes in STUDIES.items():
            before = render(view)
            if render(view, suffix='-repeat') != before:
                raise RuntimeError(f'Unstable baseline in {view} at fixed time')
            for change in changes:
                after = render(view, change)
                glyphs = sum(a[0] != b[0] for a, b in zip(before, after))
                changed = sum(a != b for a, b in zip(before, after))
                bright = sum(a[0] != b[0] or max(abs(x-y) for x, y in zip(a[1], b[1])) >= 8
                             for a, b in zip(before, after))
                result['tests'].append(dict(camera=view, override=list(change), changedCells=changed,
                                            changedGlyphs=glyphs, glyphOrChannelDelta8=bright))
                print(f"{view:12} {' '.join(change):25} {changed:5} cells, {glyphs:5} glyphs, {bright:5} glyph or RGB step of 8+",
                      flush=True)
    for row in result['tests']:
        if not row['glyphOrChannelDelta8']:
            raise RuntimeError(f"No visible change with {row['override']} in {row['camera']}")
    if args.report:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        with args.report.open('w' if args.overwrite else 'x', encoding='utf8', newline='\n') as f:
            f.write(json.dumps(result, indent=2)+'\n')


if __name__ == '__main__':
    main()
