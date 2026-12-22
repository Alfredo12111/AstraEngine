"""Build checked distribution archives from a release build. No installation or network access."""
import argparse
import gzip
import hashlib
import io
import json
import os
from pathlib import Path, PurePosixPath
import tarfile
import tempfile
import zipfile

from rt64_collection import still_paths
from cavern_collection import still_paths as cavern_stills

ROOT = Path(__file__).resolve().parents[1]
DIST = ROOT / 'dist'
VERSION = 'Astra-2.1.0'
SOURCE = 'https://github.com/Alfredo12111/AstraEngine/blob/main/'
STAMP = (2026, 1, 1, 0, 0, 0)
WIN = ('launch.ps1', 'Apply-Wallpaper.ps1', 'Explore.cmd', 'Inspector.cmd', 'Terminal.cmd', 'Library.cmd',
       'RT-64.cmd', 'RT-64 Terminal.cmd', 'RT-64 Wallpaper.cmd', 'Selenite.cmd')
MANIFEST = 'SHA256SUMS.txt'


def sha(data):
    return hashlib.sha256(data).hexdigest()


def checksum_file(path):
    digest = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def include(items, name, source=None):
    if name in items or PurePosixPath(name).is_absolute() or '..' in PurePosixPath(name).parts:
        raise ValueError(f'Unsafe or duplicate package member {name}')
    file = ROOT / (source or name)
    if not file.resolve(strict=True).is_relative_to(ROOT) or file.is_symlink():
        raise ValueError(f'Outside distribution root: {name}')
    data = file.read_bytes()
    if name.endswith(('.cmd', '.ps1')):
        data = data.replace(b'\r\n', b'\n').replace(b'\n', b'\r\n')
    if name.endswith('.sh'):
        data = data.replace(b'\r\n', b'\n')
    items[name] = data


def collect(items, *patterns):
    for pattern in patterns:
        for path in sorted(ROOT.glob(pattern)):
            if path.is_file() and '__pycache__' not in path.parts:
                include(items, path.relative_to(ROOT).as_posix())


def shared_files():
    docs = {}
    for name in ['README.md', 'dependencies.json', 'tools/validation-lock.json',
                 'docs/DESKTOP.md', 'docs/PACKAGES.md', 'docs/START.txt', 'examples/Resonance.astra',
                 'docs/BUILD.md', 'docs/TOUR.md', 'docs/GALLERY.md', 'docs/TESTING.md', 'docs/SETTINGS.md', 'docs/SCENES.md',
                 'docs/VALIDATION.md', 'docs/ARCHITECTURE.md',
                 'docs/THIRD-PARTY.md', 'docs/WALLPAPER.md', 'benchmarks/README.md',
                 'docs/RT64.md', 'docs/CAVERN.md', 'benchmarks/rt64/README.md']:
        include(docs, name)
    include(docs, 'gallery/rt64/README.md', 'tools/rt64-gallery.md.in')
    for scene in ('meridian', 'rt64', 'selenite'):
        for ext in ('png', 'txt', 'grid.json'):
            include(docs, f'docs/frames/{scene}.{ext}')
    collect(docs, 'licenses/*.txt', 'licenses/*.md', 'assets/fonts/*.ttf', 'assets/fonts/OFL.txt',
            'assets/models/*.gltf', 'assets/library/*.json', 'assets/library/previews/*/*.agz',
            'assets/library/previews/*/scene.json', 'scenes/*.json', 'presets/*.json', 'benchmarks/*.json',
            'gallery/0*.png', 'gallery/0*.txt', 'gallery/0*.grid.json',
            'wallpaper/meridian-*.png', 'wallpaper/meridian-*.txt', 'wallpaper/meridian-*.ans',
            'wallpaper/meridian-*.grid.json', 'gallery/rt64/*.png', 'gallery/rt64/*.txt',
            'gallery/rt64/*.grid.json', 'wallpaper/rt64/*.png', 'wallpaper/rt64/*.txt',
            'wallpaper/rt64/*.ans', 'wallpaper/rt64/*.grid.json', 'benchmarks/rt64/*.json',
            'benchmarks/studio/*.json', 'benchmarks/crystal-cavern/*.json',
            'benchmarks/rt64/frames/index.json','benchmarks/rt64/frames/*.png',
            'benchmarks/rt64/frames/*.grid.json','benchmarks/rt64/frames/*.txt')
    if sum(PurePosixPath(key).parent == PurePosixPath('gallery') and key.endswith('.png') for key in docs) != 9:
        raise ValueError('Generate all nine reference frames with tools/art.py --gallery first.')
    images = {name for name in docs if name.startswith(('gallery/rt64/', 'wallpaper/rt64/')) and name.endswith('.png')}
    if images != still_paths():
        raise ValueError(f'Unexpected RT-64 release set: {images ^ still_paths()}')
    # Keep the published 2.0 gallery usable as a source. Include Selenite
    # only as a complete, replayable set of named plates. Never glob movies
    # or private render experiments into a release archive.
    prints = cavern_stills()
    files = {Path(name).with_suffix(ext).as_posix() for name in prints
             for ext in ('.png', '.txt', '.grid.json')}
    files.update(Path(name).with_suffix('.ans').as_posix() for name in prints if name.startswith('wallpaper/'))
    present = {name for name in files if (ROOT/name).is_file()}
    if present == files:
        for name in sorted(files):
            include(docs, name)
    elif present:
        print('Skipping incomplete Selenite prints. Run tools/art.py --scene crystal-cavern --gallery --stills.')
    if sum(name.startswith('assets/library/') and name.endswith('.grid.json') for name in docs) < 3:
        raise ValueError('Missing library previews')
    for name in docs:
        if name.endswith('.png'):
            for ext in ('.grid.json', '.txt'):
                if (name[:-4] + ext) not in docs:
                    raise ValueError(f'Missing {ext} for {name}')
    collect(docs, 'docs/images/*.png')
    return docs


def source_files(shared):
    items = shared.copy()
    for filename in WIN + ('.gitattributes', '.gitignore', 'CMakeLists.txt', 'CMakePresets.json',
                           'build.ps1'):
        include(items, filename)
    collect(items, 'apps/studio/*.cs', 'apps/studio/*.csproj', 'apps/studio/*.xaml', 'apps/studio/*.manifest',
            'apps/studio/*.ico', 'apps/studio/UI/*.cs', 'apps/studio/UI/*.xaml', 'apps/studio/Runtime/*.cs',
            'apps/studio/Data/*.cs', 'tests/studio/*.cs', 'tests/studio/*.csproj')
    collect(items, 'apps/**/*.hpp', 'apps/**/*.cpp', 'engine/**/*.hpp', 'engine/**/*.cpp', 'engine/**/*.inl',
            'scenes/**/*.hpp', 'scenes/**/*.cpp', 'tests/*.cpp', 'tests/*.py', 'fixtures/*',
            'cmake/*.cmake', 'shaders/*.comp', 'shaders/*.glsl', 'tools/*.py', 'tools/*.ps1',
            'tools/*.sh', 'tools/*.mk', 'tools/*.md.in', 'tools/astra-standalone.yml')
    include(items, '.github/workflows/astra-engine.yml', 'tools/astra-standalone.yml')
    for lock in ['dependencies.json', 'tools/validation-lock.json']:
        for dependency in json.loads(items[lock]):
            name = '.deps/' + dependency['file']
            include(items, name)
            if sha(items[name]) != dependency['sha256']:
                raise ValueError(f'Archive digest differs: {name}')
    return items


def add_studio(items, prefix=''):
    include(items, 'Astra.exe', '.build/publish/Astra.exe')
    if not items['Astra.exe'].startswith(b'MZ') or len(items['Astra.exe']) < 15_000_000:
        raise ValueError('Run tools/build-desktop.ps1 -Publish to bundle the runtime first.')
    for notice in ('desktop-license.txt', 'dotnet-license.txt', 'dotnet-notices.txt'):
        include(items, prefix + 'licenses/' + notice, '.build/publish/' + notice)


def portable_files(_):
    # Keep the top level easy to scan. Only the application icon, quick
    # guide, examples, checksum list and the matching engine travel here.
    data = {}
    collect(data, 'assets/fonts/*.ttf', 'assets/fonts/OFL.txt', 'assets/models/*.gltf',
            'assets/library/*.json', 'assets/library/previews/*/*.agz', 'assets/library/previews/*/scene.json',
            'scenes/*.json', 'presets/*.json', 'licenses/*.txt', 'licenses/*.md')
    for name in ('docs/THIRD-PARTY.md', 'docs/SCENES.md', 'docs/SETTINGS.md', 'docs/DESKTOP.md',
                 'docs/PACKAGES.md', 'docs/CAVERN.md', 'dependencies.json', 'tools/validation-lock.json'):
        include(data, name)
    # Guides that fall outside this small download live in the source repository.
    for key, body in data.items():
        if key.startswith('docs/') and key.endswith('.md'):
            for page in ('RT64.md', 'WALLPAPER.md', 'ARCHITECTURE.md'):
                body = body.replace(f']({page})'.encode(), f']({SOURCE}docs/{page})'.encode())
            data[key] = body
    include(data, 'Selenite.cmd')
    native(data)
    items = {'Runtime/' + key: value for key, value in data.items()}
    add_studio(items, 'Runtime/')
    include(items, 'examples/Resonance.astra')
    include(items, 'Start here.txt', 'docs/START.txt')
    cards = json.loads(data['assets/library/index.json'])['scenes']
    if [s['id'] for s in cards][:3] != ['orbital-megastructure', 'rt64', 'crystal-cavern']:
        raise ValueError('Expected all three built-in environments')
    for scene in cards:
        directory = 'assets/library/previews/' + scene['id'] + '/'
        cameras = json.loads(data[directory + 'scene.json'])['cameras']
        ids = [c['id'] for c in cameras]
        if any(camera not in ids for camera in [scene['entry'], scene['wallpaper'], *scene.get('highlights', [])]):
            raise ValueError('Library refers to an unknown camera.')
        for i in range(len(cameras)):
            if directory + f'{i:02}.agz' not in data:
                raise ValueError('Missing preview for ' + ids[i])
        if scene in cards[:3] and directory + 'motion.agz' not in data:
            raise ValueError('Missing motion preview')
    return items


def gallery_files(shared):
    files = {key: value for key, value in shared.items()
             if key.startswith(('gallery/', 'wallpaper/', 'benchmarks/rt64/frames/')) or key == 'benchmarks/rt64/checks.json'}
    # Include replay steps and the full index without a dependency on the source checkout.
    files['README.md'] = shared['docs/GALLERY.md'].replace(b'](../tools/', f']({SOURCE}tools/'.encode())
    for name in ('TOUR.md', 'RT64.md', 'CAVERN.md'):
        files['README.md'] = files['README.md'].replace(f']({name}'.encode(), f']({SOURCE}docs/{name}'.encode())
    return files


def windows_files(shared):
    items = shared.copy()
    for filename in WIN:
        include(items, filename)
    native(items)
    add_studio(items)
    return items


def native(items):
    include(items, 'ascii-render.exe', '.build/release/ascii-render.exe')
    if not items['ascii-render.exe'].startswith(b'MZ'):
        raise ValueError('Windows executable missing')
    for stage in ['trace', 'history', 'map', 'glyph', 'trace.stable', 'optics.stable', 'history.stable', 'map.stable']:
        filename = 'shaders/' + stage + '.spv'
        include(items, filename, '.build/release/' + filename)
        if not items[filename].startswith(b'\x03\x02\x23\x07'):
            raise ValueError(f'{stage} header is not SPIR-V')


def linux_files(shared):
    items = shared.copy()
    include(items, 'ascii-render', '.build/posix/ascii-render')
    if items['ascii-render'][:5] != b'\x7fELF\x02' or items['ascii-render'][18:20] != b'\x3e\x00':
        raise ValueError('Expected an x86-64 ELF executable')
    return items


def mode(name):
    return 0o755 if name == 'ascii-render' or name.endswith('.sh') else 0o644


def archive(output, label, items):
    entries = dict(sorted(items.items()))
    entries[MANIFEST] = ''.join(f'{sha(data)}  {name}\n' for name, data in entries.items()).encode()
    entries = {f'{label}/{name}': data for name, data in entries.items()}
    if output.suffix == '.zip':
        with zipfile.ZipFile(output, 'w', compression=zipfile.ZIP_DEFLATED) as writer:
            for name, data in entries.items():
                entry = zipfile.ZipInfo(name, STAMP)
                entry.create_system = 3
                entry.external_attr = (0o100000 | mode(name[len(label)+1:])) << 16
                kind = zipfile.ZIP_STORED if name.endswith('.zip') else zipfile.ZIP_DEFLATED
                writer.writestr(entry, data, compress_type=kind, compresslevel=6)
        with zipfile.ZipFile(output) as reader:
            if reader.namelist() != list(entries):
                raise RuntimeError('Incorrect ZIP manifest')
            for name, data in entries.items():
                if reader.read(name) != data:
                    raise RuntimeError(f'Round trip failed: {name}')
    else:
        with output.open('wb') as raw, gzip.GzipFile(filename='', fileobj=raw, mode='wb',
                                                    compresslevel=6, mtime=0) as stream:
            with tarfile.open(mode='w|', fileobj=stream, format=tarfile.PAX_FORMAT) as writer:
                for name, data in entries.items():
                    entry = tarfile.TarInfo(name)
                    entry.mode = mode(name[len(label)+1:])
                    entry.size = len(data)
                    writer.addfile(entry, io.BytesIO(data))
        with tarfile.open(output, 'r|gz') as reader:
            seen = []
            for entry in reader:
                seen.append(entry.name)
                if (entry.mode != mode(entry.name[len(label)+1:]) or
                        reader.extractfile(entry).read() != entries[entry.name]):
                    raise RuntimeError(f'Tar round trip failed: {entry.name}')
            if seen != list(entries):
                raise RuntimeError('Incorrect tar manifest')
    print(f'Verified {output.name}: {len(entries)} entries, {output.stat().st_size:,} bytes', flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--overwrite', action='store_true', help='Replace existing archives of this version.')
    option = parser.add_mutually_exclusive_group()
    option.add_argument('--release-only', action='store_true', help='Portable Windows app and optional gallery with one checksum file.')
    option.add_argument('--desktop-only', action='store_true', help='Portable Windows release, no separate gallery required.')
    option.add_argument('--gallery-only', action='store_true', help='All finished stills with replay data.')
    option.add_argument('--source-only', action='store_true', help='Source plus dependencies only.')
    options = parser.parse_args()
    jobs = [('Source', '.zip', source_files)]
    if options.release_only:
        jobs = [('Windows-x64', '.zip', portable_files), ('Gallery', '.zip', gallery_files)]
    elif options.desktop_only:
        jobs = [('Windows-x64', '.zip', portable_files)]
    elif options.gallery_only:
        jobs = [('Gallery', '.zip', gallery_files)]
    elif not options.source_only:
        jobs.append(('Windows-x64', '.zip', portable_files))
        jobs.append(('Windows-x64-Full', '.zip', windows_files))
        jobs.append(('Gallery', '.zip', gallery_files))
        if (ROOT / '.build/posix/ascii-render').exists():
            jobs.append(('Linux-x64-CPU', '.tar.gz', linux_files))
    DIST.mkdir(exist_ok=True)
    files = [f'{VERSION}-{name}{ext}' for name, ext, _ in jobs]
    manifest = VERSION + '-' + ((jobs[0][0] + '-') if len(jobs) == 1 else '') + MANIFEST
    for filename in files + [manifest]:
        if (DIST / filename).exists() and not options.overwrite:
            parser.error(f'{filename} exists. Use --overwrite to replace the release.')
    shared = {} if options.desktop_only else shared_files()
    with tempfile.TemporaryDirectory(dir=DIST, prefix='package-') as work:
        stage = Path(work)
        for filename, (name, _, factory) in zip(files, jobs):
            archive(stage / filename, VERSION + '-' + name, factory(shared))
        (stage / manifest).write_bytes(''.join(
            f'{checksum_file(stage / name)}  {name}\n' for name in files).encode())
        for filename in files + [manifest]:
            src, dest = stage / filename, DIST / filename
            if options.overwrite:
                os.replace(src, dest)
            elif os.name == 'nt':
                os.rename(src, dest)
            else:
                os.link(src, dest)
    print((DIST / manifest).read_text(), end='')


if __name__ == '__main__':
    main()
