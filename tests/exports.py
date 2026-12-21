"""Exercise native exports and independently decode them through FFmpeg."""
import json
import pathlib
import shutil
import subprocess
import sys
import tempfile

exe = pathlib.Path(sys.argv[1]).resolve()
backend = sys.argv[2] if len(sys.argv) > 2 else 'cpu'
def app(*args, ok=True, timeout=90):
    p = subprocess.run([exe, *args, '--backend', backend], capture_output=True, timeout=timeout)
    assert (p.returncode == 0) == ok, (args, p.returncode, p.stderr[-1024:])
    return p

def decode(p):
    return subprocess.check_output(['ffmpeg','-hide_banner','-loglevel','error','-i',p,
                                    '-f','rawvideo','-pix_fmt','rgb24','pipe:1'],timeout=30)

with tempfile.TemporaryDirectory(prefix='Astra verify ') as tmp:
    base = pathlib.Path(tmp)
    sizes = ['--width','432','--height','252','--glyph-width','8','--glyph-height','14']
    opts = ['--scene','orbital-megastructure','--preset','wallpaper','--quality','performance',*sizes]
    image = base/'art.png'
    app('render',*opts,'--metadata','--output',image)
    metadata = image.with_suffix('.grid.json')
    cells = json.loads(metadata.read_bytes())
    assert cells['rows']==18 and cells['columns']==54
    assert all(32<=ord(ch)<=126 for row in cells['text'] for ch in row)
    assert '\n'.join(cells['text'])+'\n'==image.with_suffix('.txt').read_text()
    replica = base/'rebuilt.png'
    app('replay','--input',metadata,'--output',replica)
    assert image.read_bytes()==replica.read_bytes()
    app('render',*opts,'--output',image,ok=False)
    assert image.read_bytes()==replica.read_bytes()
    cells['text'][0]='\t'+cells['text'][0][1:]
    invalid=base/'invalid.json'
    invalid.write_text(json.dumps(cells))
    app('replay','--input',invalid,'--output',base/'bad.png',ok=False)
    plain=app('terminal','--single-frame','--no-color','--columns','84','--rows','34').stdout
    assert len(plain.splitlines())==34 and all(len(row)==84 for row in plain.splitlines())
    assert all(c in (10,13) or 32<=c<=126 for c in plain) and b'\x1b' not in plain
    if not (shutil.which('ffmpeg') and shutil.which('ffprobe')):
        print('Grid, integrity, overwrite, redirect passed. Skipped optional codec tests.')
        sys.exit(0)
    encoders=subprocess.check_output(['ffmpeg','-hide_banner','-encoders'],stderr=subprocess.STDOUT,timeout=10)
    for codec,encoder,kind,pix in [
        ('h264','libx264','h264','yuv420p'),
        ('h264-444','libx264','h264','yuv444p'),
        ('rgb','libx264rgb','h264','gbrp'),
        ('vp9','libvpx-vp9','vp9','yuv444p')
    ]:
        if encoder.encode() not in encoders.split():
            print('Skipping optional encoder',encoder)
            continue
        movie=base/(codec+('.webm' if codec=='vp9' else '.mp4'))
        run=app('export',*opts,'--codec',codec,'--frames','5','--fps','10','--output',movie)
        assert b'Verified periodic endpoint' in run.stderr
        streams=json.loads(subprocess.check_output(['ffprobe','-loglevel','error','-show_streams',
                           '-of','json',movie],timeout=15))['streams']
        assert len(streams)==1 and streams[0]['codec_name']==kind and streams[0]['pix_fmt']==pix, streams
        assert len(decode(movie))==432*252*3*5
        print('Decoded 5 frames',codec,pix)
    if b'libx264rgb' not in encoders.split():
        print('Skipping RGB lossless check because FFmpeg lacks libx264rgb.')
        sys.exit(0)
    path=base/'loop & capsule (test).mp4'
    result=app('export',*opts,'--codec','lossless','--duration','1','--fps','8','--output',path)
    assert b'Verified periodic endpoint' in result.stderr, result.stderr
    info=json.loads(subprocess.check_output(['ffprobe','-loglevel','error','-show_streams','-of','json',path]))
    stream=info['streams'][0]
    assert len(info['streams'])==1 and stream['codec_name']=='h264'
    assert stream['width']==432 and stream['height']==252 and float(stream['duration'])==1
    assert stream['nb_frames']=='8'
    frame=decode(image)
    movie=decode(path)
    assert len(movie)==8*len(frame) and frame==movie[:len(frame)], 'Decoded RGB differs from the source grid'
    assert frame!=movie[-len(frame):], 'Duplicate terminal frame'
    original=path.read_bytes()
    app('export',*opts,'--codec','bad','--output',path,'--overwrite',ok=False)
    assert path.read_bytes()==original and not list(base.glob('*.partial-*'))
    print('Exact grid, redirect, malformed input, overwrite, video dimensions, count, duration, periodicity, lossless RGB passed')
    # The start must be reproducible even with history from the end of a loop.
    cyclic=['--scene','rt64','--preset','wallpaper','--loop','--duration','2','--fps','12',
            '--width','480','--height','270','--glyph-width','5','--glyph-height','9',
            '--quality','wallpaper','--loop-history','7','--codec','lossless']
    winter=base/'winter.mp4'
    first=base/'onset.png'
    app('render',*cyclic,'--output',first)
    result=app('export',*cyclic,'--output',winter)
    assert b'Circular pre-roll of 7 frames' in result.stderr, result.stderr
    assert b'Verified periodic endpoint across 2880 cells' in result.stderr, result.stderr
    frame=decode(first)
    movie=decode(winter)
    assert len(movie)==24*len(frame) and frame==movie[:len(frame)], 'Cyclic pre-roll differs from the reference grid'
    assert frame!=movie[-len(frame):], 'Stalled animation at the wrap'
    print('RT-64 circular history, exact first frame and RGB loop passed')
