"""Check the Windows MP4 fallback with a process-local, empty FFmpeg search path."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('renderer', type=Path)
parser.add_argument('--hd', action='store_true', help='Also check 1080p, ultrawide and 4K using Vulkan.')
args = parser.parse_args()
exe = args.renderer.resolve(strict=True)
if os.name != 'nt':
    raise SystemExit('Requires Media Foundation on Windows.')
ffmpeg, ffprobe = shutil.which('ffmpeg'), shutil.which('ffprobe')


def render(command, dest, options, ok=True):
    result = subprocess.run([exe, command, *options, '--output', dest],
                            capture_output=True, timeout=120,
                            env={**os.environ, 'PATH': os.path.join(os.environ['SystemRoot'], 'System32')})
    assert (result.returncode == 0) == ok, result.stderr[-1000:]
    return result.stderr


def first(path):
    return subprocess.check_output([ffmpeg, '-v', 'error', '-i', path, '-frames:v', '1',
                                    '-pix_fmt', 'rgb24', '-f', 'rawvideo', 'pipe:1'], timeout=40)


def test(folder, scene, w, h, fps, codec='h264'):
    movie = folder / f'{scene} {w} (test).mp4'
    opts = ['--scene', scene, '--width', str(w), '--height', str(h), '--preset', 'wallpaper',
            '--frames', '12', '--fps', str(fps), '--quality', 'quality', '--codec', codec,
            '--backend', 'vulkan' if args.hd else 'cpu', '--loop', '--loop-history', '2']
    log = render('export', movie, opts)
    assert b'Windows Media Foundation' in log and b'Verified periodic endpoint' in log, log
    with movie.open('rb') as stream:
        assert stream.read(8)[4:] == b'ftyp'
    if ffmpeg and ffprobe:
        track, = json.loads(subprocess.check_output(
            [ffprobe, '-v', 'error', '-show_streams', '-count_frames', '-of', 'json', movie],
            timeout=30))['streams']
        assert track['codec_name'] == 'h264' and track['pix_fmt'] == 'yuv420p'
        assert (track['width'], track['height']) == (w, h) and int(track['nb_read_frames']) == 12
        assert abs(float(track['duration']) - 12 / fps) < 0.002
        still = movie.with_suffix('.png')
        render('render', still, opts)
        reference, encoded = first(still), first(movie)
        assert len(reference) == len(encoded) == w*h*3
        samples = range(0, len(reference), 17)
        delta = sum(abs(reference[i]-encoded[i]) for i in samples) / len(samples)
        assert delta < 10, f'Unexpected decoded image error {delta}'
        print(f'{scene} {w} x {h}, H.264, {fps} fps, 12 frames, mean channel error {delta:.3f}', flush=True)
    else:
        print(f'{scene} {w} x {h} encoded. Install FFmpeg and FFprobe to enable independent decode.')


with tempfile.TemporaryDirectory(prefix='Astra movie ') as name:
    work = Path(name)
    test(work, 'orbital-megastructure', 432, 252, 24)
    test(work, 'rt64', 480, 270, 30, 'win-h264')
    test(work, 'crystal-cavern', 480, 270, 24)
    if args.hd:
        test(work, 'rt64', 1920, 1080, 24)
        test(work, 'orbital-megastructure', 3440, 1440, 24)
        test(work, 'rt64', 3840, 2160, 24)
        test(work, 'crystal-cavern', 1920, 1080, 30)
        test(work, 'crystal-cavern', 3440, 1440, 24)
        test(work, 'crystal-cavern', 3840, 2160, 24)
    output = work / 'existing.mp4'
    output.write_bytes(b'preserve')
    common = ['--backend', 'cpu', '--frames', '2', '--width', '481', '--height', '270', '--overwrite']
    for codec in ('h264', 'lossless'):
        render('export', output, [*common, '--codec', codec], ok=False)
        assert output.read_bytes() == b'preserve' and not list(work.glob('*.partial-*'))
    print('Windows video fallback and output preservation passed.')
