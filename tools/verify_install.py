"""Smoke-test an extracted Windows or Linux distribution from an unrelated directory."""
import argparse
import gzip
from preview_library import verify as validate_stream
from cavern_collection import still_paths as cavern_stills
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess
import shutil
import tempfile


def check(value, message):
    if not value:
        raise RuntimeError(message)


def validate_ansi(data, grid):
    """Reconstruct the SGR stream independently from the printable grid."""
    check(grid['background'] == '000000', 'Expected black background')
    expected = bytearray(b'\x1b[48;2;0;0;0m')
    for line, ink in zip(grid['text'], grid['rgb'], strict=True):
        color = None
        row = bytes.fromhex(ink)
        check(len(row) == 3*len(line), 'Inconsistent RGB row')
        for i, char in enumerate(line):
            pixel = row[3*i:3*i+3]
            if char != ' ' and color != pixel:
                expected.extend(b'\x1b[38;2;%d;%d;%dm' % tuple(pixel))
                color = pixel
            expected.append(ord(char))
        expected.append(10)
    expected.extend(b'\x1b[0m')
    check(data == expected, 'ANSI stream differs from the grid')


def additional_card(base, exe, temp):
    """Prove data-only registration, keeping both installed cards untouched."""
    trial = temp/'Test library'
    for name in ('assets/fonts','assets/library','assets/models'):
        shutil.copytree(base/name,trial/name)
    (trial/'scenes').mkdir()
    shutil.copyfile(base/'scenes/resonance.json',trial/'scenes/armillary.json')
    copy = trial/exe.name
    shutil.copy2(exe,copy)

    def invoke(*args):
        job = subprocess.run([copy,*map(str,args)],cwd=temp,capture_output=True,timeout=120)
        check(job.returncode==0,'Extra library card: '+job.stderr.decode('utf8',errors='replace')[-500:])
        return job.stdout

    store = trial/'assets/library'
    # The original project and its relative model dependency are copied under
    # a fresh ID so that a hard-coded list of engine scenes cannot pass.
    grid = store/'armillary.grid.json'
    invoke('render','--backend','cpu','--scene','armillary','--preset','resonance',
           '--time',6,'--quality','compact','--width',1280,'--height',720,
           '--glyph-width',5,'--glyph-height',9,'--output',grid)
    catalogue = store/'index.json'
    data = json.loads(catalogue.read_bytes())
    data['scenes'].append(dict(id='armillary',title='Armillary',subtitle='Test scene',
                               description='Generated for this installation check',
                               thumbnail=grid.name,entry='resonance',wallpaper='resonance',seconds=36))
    catalogue.write_text(json.dumps(data),encoding='utf8')
    menu = invoke('library')
    check(b'armillary | Armillary / Test scene | resonance | 256x80 ASCII preview | 36s wallpaper' in menu
          and b'crystal-cavern |' in menu and b'rt64 |' in menu and b'orbital-megastructure |' in menu, 'Could not register an additional preview')
    check(b'resonance |' in invoke('views','--scene','armillary'),'Missing custom camera')
    exact = invoke('replay','--input',grid)
    check(exact.splitlines()==[s.encode('ascii') for s in json.loads(grid.read_bytes())['text']],
          'Additional preview replay failed')
    print('An additional library project and its ASCII preview loaded in an isolated copy.',flush=True)


def verify(directory, vulkan=False, gallery=None):
    base = directory.resolve(strict=True)
    manifest = (base / 'SHA256SUMS.txt').read_text(encoding='utf8').splitlines()
    for line in manifest:
        digest, item = line.split('  ', 1)
        path = (base / item).resolve(strict=True)
        check(path.is_relative_to(base), 'Manifest path outside release')
        check(sha256(path.read_bytes()).hexdigest() == digest, 'Digest mismatch for ' + item)
    print(f'Verified {len(manifest)} SHA-256 entries', flush=True)
    portable = (base/'Runtime/ascii-render.exe').is_file()
    if portable:
        check((base/'Astra.exe').is_file() and (base/'examples/Resonance.astra').is_file(),
              'Missing application or example package')
        base = base/'Runtime'
        check((base/'Selenite.cmd').is_file() and (base/'presets/cavern-live.json').is_file(),
              'Missing direct cavern viewer or live settings')
    exe = base / ('ascii-render.exe' if os.name == 'nt' else 'ascii-render')
    with tempfile.TemporaryDirectory(prefix='Astra isolated run ') as scratch:
        temp = Path(scratch)

        def run(*args):
            p = subprocess.run([str(exe), *map(str, args)], cwd=temp, capture_output=True, timeout=120)
            check(p.returncode == 0, ' '.join(map(str, args)) + '\n' +
                  p.stderr.decode('utf8', errors='replace')[-1500:])
            return p.stdout

        run('help')
        run('devices')
        library=run('library')
        check(b'orbital-megastructure' in library and b'rt64' in library and b'crystal-cavern' in library and library.count(b'ASCII preview')>=3,
              'Missing catalogue entry or thumbnail')
        cards = json.loads((base/'assets/library/index.json').read_bytes())['scenes']
        all_views = {}
        for card in cards:
            listing = run('views','--scene',card['id'])
            identifiers = {line.split(b' | ',1)[0] for line in listing.splitlines()}
            for key in ('entry','wallpaper'):
                check(card[key].encode('ascii') in identifiers,'Unknown library camera: '+card[key])
            all_views[card['id']] = listing
            if portable or (base/'assets/library/previews').is_dir():
                directory = base/'assets/library/previews'/card['id']
                descriptor = json.loads((directory/'scene.json').read_bytes())
                native = json.loads(run('describe', '--scene', card['id']))
                check(descriptor == native, f"Stale descriptor for {card['id']}")
                for index, camera in enumerate(descriptor['cameras']):
                    data = gzip.decompress((directory/f'{index:02}.agz').read_bytes())
                    validate_stream(data, 1)
                    if camera['id'] == card['entry']:
                        clip = gzip.decompress((directory/'motion.agz').read_bytes())
                        check(validate_stream(clip, 120) == data, 'Poster and motion preview differ')
                print(f"Validated {len(descriptor['cameras'])} cameras and opening clip for {card['title']}.", flush=True)
        additional_card(base,exe,temp)
        cavern=all_views['crystal-cavern']
        check(len(cavern.splitlines())>=24 and all(name+b' |' in cavern
              for name in [b'confluence',b'forest',b'spring',b'passage',b'drift',b'tide',b'race']),
              'Missing cavern views')
        lake=run('terminal','--scene','cavern','--backend','cpu','--detail',0,'--single-frame','--no-color',
                 '--columns',124,'--rows',48,'--preset','submerged','--mist',.81).splitlines()
        check(len(lake)==48 and all(len(line)==124 and all(32<=ch<=126 for ch in line) for line in lake)
              and len(set(b''.join(lake)))>8, 'Invalid Selenite terminal output')
        views=all_views['rt64']
        check(b'barrow |' in views and b'turboprop |' in views and len(views.splitlines())>=30, 'Missing views')
        winter=run('terminal','--scene','rt64','--backend','cpu','--time',36,'--single-frame','--no-color',
                   '--columns',150,'--rows',52).splitlines()
        check(len(winter)==52 and all(len(line)==150 and all(32<=ch<=126 for ch in line) for line in winter),
              'Invalid RT-64 terminal output')
        data = run('terminal', '--single-frame', '--no-color', '--columns', 140, '--rows', 50,
                   '--backend', 'cpu').splitlines()
        check(len(data) == 50 and all(len(line) == 140 for line in data), 'Wrong terminal size')
        check(all(32 <= n <= 126 for line in data for n in line) and
              any(ch != 32 for line in data for ch in line), 'Invalid character output')
        run('validate', '--scene', base/'scenes/meridian.json', '--backend', 'cpu', '--columns', 104, '--rows', 40)
        if vulkan:
            run('validate', '--scene', 'crystal-cavern', '--backend', 'vulkan', '--columns', 144, '--rows', 54)
            run('validate', '--scene', 'rt64', '--backend', 'vulkan', '--columns', 144, '--rows', 54)
            run('validate', '--backend', 'vulkan', '--columns', 144, '--rows', 54)
        for i, project in enumerate(('resonance', base/'scenes/dial.json', base/'assets/models/crystal.gltf')):
            run('render', '--scene', project, '--quality', 'compact', '--backend', 'cpu',
                '--width', 448, '--height', 264, '--output', temp/f'scene-{i}.png', '--metadata')
            check((temp/f'scene-{i}.png').stat().st_size > 256, 'Missing model render')
        for preset in sorted((base/'presets').glob('*.json')):
            run('render', '--config', preset, '--backend', 'cpu', '--quality', 'compact',
                '--width', 400, '--height', 240, '--output', temp/(preset.stem + '.txt'))
        if portable and not gallery:
            print("Portable installation, terminal, presets and models passed.")
            return
        if gallery:
            base = gallery.resolve(strict=True)
        cavern_plates = cavern_stills()
        if any((base/name).is_file() for name in cavern_plates):
            for name in cavern_plates:
                check((base/name).is_file(), 'Missing gallery plate ' + name)
        count = 0
        streams = 0
        live = 'benchmarks/rt64/frames'
        index = json.loads((base/live/'index.json').read_bytes())
        check(set(index)=={'live-capture','watch-frame'}, 'Missing playback records')
        checked_live = set()
        for subset in ('gallery', 'wallpaper', live):
            for png in sorted((base/subset).rglob('*.png')):
                meta = png.with_suffix('.grid.json')
                grid = json.loads(meta.read_bytes())
                check(all(len(row) == grid['columns'] and all(32 <= ord(c) <= 126 for c in row)
                          for row in grid['text']), 'Corrupt text grid')
                check(png.with_suffix('.txt').read_text(encoding='ascii') ==
                      '\n'.join(grid['text']) + '\n', 'Grid and text mismatch')
                if subset==live:
                    record = index[png.stem]
                    raw = png.read_bytes()
                    check(record['sha256']==sha256(raw).hexdigest() and record['bytes']==len(raw),
                          'Playback image differs from capture')
                    for field in ('width','height','columns','rows'):
                        check(record[field]==grid[field],'Wrong playback grid shape')
                    check(record['glyphKinds']==len(set(''.join(grid['text']))),'Wrong playback alphabet')
                    ink = bytes.fromhex(''.join(grid['rgb']))
                    seen = [(r,g,b) for r,g,b in zip(ink[::3],ink[1::3],ink[2::3],strict=True) if r!=g or g!=b]
                    check(len(seen)==record['inkAccents'] and all(r>g>=b and g<r*.23 and b<r*.2 for r,g,b in seen),
                          'Wrong playback ink colors')
                    checked_live.add(png.stem)
                    del raw
                # Bound temporary storage to one raster and one ANSI stream.
                # Both are created in this verifier's private scratch folder.
                proof = temp / 'proof.png'
                run('replay', '--input', meta, '--output', proof)
                check(png.read_bytes() == proof.read_bytes(), f'Raster mismatch in {png.name}')
                if subset == 'wallpaper':
                    source = png.with_suffix('.ans').read_bytes()
                    validate_ansi(source, grid)
                    ansi = proof.with_suffix('.ans')
                    run('replay', '--input', meta, '--output', ansi, '--color', 'truecolor')
                    check(ansi.read_bytes() == source, f'ANSI mismatch in {png.name}')
                    ansi.unlink()
                    streams += 1
                proof.unlink()
                count += 1
        check(checked_live==set(index), 'A real-time capture is missing')
        check(count >= 42 and streams >= 7, 'Release gallery missing')
        evidence = json.loads((base/'benchmarks/rt64/checks.json').read_bytes())['exactReplays']
        for item in evidence:
            plate = (base/item['path']).resolve(strict=True)
            check(plate.is_relative_to(base) and sha256(plate.read_bytes()).hexdigest()==item['sha256'],
                  'Gallery differs from the validated RT-64 set')
        check(len({item['path'] for item in evidence}) >= 28, 'RT-64 set incomplete')
        print(f'Valid launch, terminal, model imports, presets and {count} byte-identical grid replays with {streams} ANSI streams.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('directory', type=Path, help='Extracted package folder containing ascii-render')
    parser.add_argument('--vulkan', action='store_true')
    parser.add_argument('--gallery', type=Path, help='Extracted separate art collection to replay.')
    options = parser.parse_args()
    verify(options.directory, options.vulkan, options.gallery)
