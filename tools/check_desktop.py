"""Exercise real Astra windows without showing them. Requires a Windows desktop and FFmpeg."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--exe', type=Path, default=ROOT/'.build/release/ascii-render.exe')
parser.add_argument('--report-dir', type=Path, default=ROOT/'benchmarks/rt64', help='Write results to a separate QA directory')
parser.add_argument('--overwrite', action='store_true')
parser.add_argument('--validation', action='store_true', help='Require synchronization validation on Vulkan')
parser.add_argument('--extended', action='store_true', help='Include forty alternating transitions and both OpenGL presenters')
parser.add_argument('--stress-library', action='store_true', help='Run 100 alternating Vulkan transitions in isolation')
args = parser.parse_args()
exe = args.exe.resolve(strict=True)
if args.validation:
    layer = ROOT/'.build/validation/bin'
    if (layer/'VkLayer_khronos_validation.dll').exists():
        os.environ['VK_LAYER_PATH'] = str(layer)
        os.environ['PATH'] = str(layer) + os.pathsep + os.environ['PATH']
    os.environ['VK_LAYER_ENABLES'] = 'VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT'
out = ROOT/'out'
out.mkdir(exist_ok=True)
folder = args.report_dir
folder.mkdir(exist_ok=True, parents=True)
report = folder/('library-stress.json' if args.stress_library else 'desktop-checks.json')
if report.exists() and not args.overwrite:
    parser.error('Use --overwrite to replace the desktop report.')


def check(ok, message):
    if not ok:
        raise ValueError(message)


def desktop(label, flags, frames, *options):
    print(label, flush=True)
    log = out/('desktop-' + label + '.log')
    with log.open('wb') as stream:
        run = subprocess.run([exe, 'desktop', '--hidden', '--resize-test', '--diagnostics', '--frames', str(frames),
                              *flags, *options], stdout=stream, stderr=subprocess.STDOUT, cwd=ROOT, timeout=480)
    s = log.read_text(encoding='utf-8', errors='replace')
    check(run.returncode == 0 and f'Presented {frames} frames' in s, s[-990:])
    check('VUID-' not in s and 'Validation Error' not in s, 'Validation reports in '+str(log))
    native = re.findall(r'Vulkan swapchain vs. atlas at (\d+x\d+): (\d+) unequal channels', s)
    gl = re.findall(r'Backbuffer vs. glyph atlas: maximum channel difference (\d+), excess ink (\d+)', s)
    info = dict(id=label, frames=frames, args=flags, device=s.splitlines()[0])
    if '--gl' in flags:
        check(len(gl) == frames and all(int(d) <= 1 and int(x) == 0 for d, x in gl), 'OpenGL readback')
        info.update(checkedFrames=len(gl), maxChannelError=max(int(d) for d, x in gl), excessInk=0)
    else:
        check(len(native) == frames and all(int(d) == 0 for size,d in native), 'Vulkan readback')
        info.update(checkedFrames=len(native), sizes=sorted(set(size for size,d in native)), unequalChannels=0)
    return info, s


def editor(label, flags, scene='rt64'):
    with tempfile.TemporaryDirectory(dir=out) as tmp:
        work = Path(tmp)
        info, log = desktop('inspector-'+label, flags, 18, '--scene',scene,'--width','960','--height','540',
                            '--test-inspector','--fullscreen','--test-export-dir',work,
                            '--capture-frame','3','--metadata','--hud','--output',work/'shot.png')
        # At frame three the resize has taken effect and the next editor
        # operation will replace this atlas. The saved image must be clean.
        shot = json.loads((work/'shot.grid.json').read_bytes())
        check((shot['width'],shot['height'])==(1043,587),'Wrong live capture frame')
        check('B library' not in ''.join(shot['text']), 'HUD in live capture')
        subprocess.run([exe,'replay','--input',work/'shot.grid.json','--output',work/'proof.png'],
                       check=True,timeout=60,cwd=ROOT)
        check((work/'shot.png').read_bytes()==(work/'proof.png').read_bytes(), 'Live capture replay')
        check(not list(work.glob('*.partial-*')), 'Unfinished capture')
        info.update(liveCapture='1043x587, frame three, before HUD')
        for part in ['Inspector restore and rebuild','Inspector pages','Inspector still, circular export',
                     'Borderless fullscreen and window restore','Verified periodic endpoint across 2880 cells']:
            check(part in log, part)
        png, grid, movie = work/'inspector.png', work/'inspector.grid.json', work/'loop.mp4'
        src = json.loads(grid.read_bytes())
        check((src['columns'],src['rows']) == (640,216), '4K glyph density')
        replay = work/'copy.png'
        subprocess.run([exe,'replay','--input',grid,'--output',replay],check=True,timeout=60,cwd=ROOT)
        original = png.read_bytes()
        check(original == replay.read_bytes(), '4K editor replay')
        check(int.from_bytes(original[16:20],'big') == 3840 and int.from_bytes(original[20:24],'big') == 2160,
              '4K editor dimensions')
        meta = json.loads(subprocess.check_output(['ffprobe','-v','error','-show_streams','-count_frames',
                                                   '-of','json',movie],timeout=45))['streams']
        track = meta[0]
        check(len(meta)==1 and track['codec_name']=='h264' and int(track['nb_read_frames'])==12 and
              track['width']==480 and track['height']==270 and track['r_frame_rate']=='12/1','Editor movie')
        info.update(restore=True, environmentUndoRedo=True, scene=scene, fullscreenRoundTrip=True, stillReplay='3840x2160',
                    sha256=hashlib.sha256(original).hexdigest(), movie='480x270 H.264, 12 frames at 12 fps',
                    exactLoopCellsCompared=2880, returnedToLive=True)
        return info


def switching(label, flags, n):
    info, log = desktop('library-'+label,flags,2*n+2,'--width','1280','--height','720','--test-library',str(n))
    check(f'Library switch and checkpoint checks passed ({n} transitions)' in log,'Library checkpoints')
    visits = re.findall(r'Visit (\d+) / (\S+) / (\d+) triangles',log)
    memory = re.findall(r'Scene memory / (\S+) / working (\d+) / high (\d+) / device (\d+) bytes',log)
    check(len(visits)==len(memory)==n+1,'Missing memory checkpoints')
    ids = [card['id'] for card in json.loads((ROOT/'assets/library/index.json').read_bytes())['scenes']]
    result = []
    for i, ((no,scene,tri),(name,working,peak,device)) in enumerate(zip(visits,memory)):
        check(i==int(no) and scene==name==ids[i%len(ids)], 'Scene identity')
        result.append(dict(scene=name,triangles=int(tri),workingBytes=int(working),peakWorkingBytes=int(peak),
                           rendererBytes=int(device)))
    for offset in range(len(ids)):
        # Ignore the first visit to each at startup and during the resize.
        stable = {item['rendererBytes'] for item in result[len(ids)+offset::len(ids)]}
        check(len(stable)==1,'Inconsistent per-scene allocations '+str(stable))
    info.update(transitions=n,visits=result)
    return info


vk = ['--backend','vulkan']
proof = [*vk, '--validation'] if args.validation else vk
if args.stress_library:
    checks = [switching('stress',proof,100)]
else:
    checks = [editor('vulkan',proof), editor('cavern',proof,'crystal-cavern'), switching('vulkan',proof,12)]
if args.extended and not args.stress_library:
    checks.append(switching('long',vk,40))
    for backend in ('vulkan','cpu'):
        args_gl = ['--backend',backend,'--gl']
        checks.extend([editor(backend+'-gl',args_gl),switching(backend+'-gl',args_gl,6)])
report.write_text(json.dumps(dict(runs=checks),indent=2)+'\n',encoding='utf-8')
print(f'{len(checks)} desktop tests passed. {sum(i["checkedFrames"] for i in checks)} atlas comparisons.')
