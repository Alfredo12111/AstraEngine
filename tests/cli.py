"""Black-box CLI and project tests. No drivers or display needed."""
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

EXE = Path(sys.argv[1]).resolve()
DATA = EXE.parent

def run(*args, fail=False):
    p = subprocess.run([EXE, *args], capture_output=True, timeout=60)
    assert p.returncode == (1 if fail else 0), (args, p.returncode, p.stderr[-1000:])
    if fail:
        assert b'ascii-render:' in p.stderr, p.stderr[-1000:]
    return p

def write(path, data):
    path.write_text(json.dumps(data, ensure_ascii=False), encoding='utf-8')

with tempfile.TemporaryDirectory(prefix='Astra cli ') as folder:
    tmp=Path(folder)/'Orbites \u03a9 \u65e5'
    tmp.mkdir()
    for flags in (['--frames','4'], ['--output',tmp/'x.png'], ['--output',tmp/'x.png','--frames','2']):
        assert b'--capture-frame needs' in run('desktop','--capture-frame','3',*flags, fail=True).stderr
    assert b'--capture-frame needs' in run('terminal','--capture-frame','1','--output',tmp/'x.png',
                                            '--frames','2',fail=True).stderr
    config=tmp/'options \u03c6.json'
    a=tmp/'first \u03be.png'
    b=tmp/'next \u03b1.png'
    project=tmp/'scene \u03b2.json'
    settings={'format':'astra.settings', 'version':1,'scene':'resonance',
              'render':{'width':300,'height':168,'glyphWidth':6,'glyphHeight':12,
                        'backend':'cpu','quality':'performance','seed':54}}
    write(config, settings)
    # Saved projects use relative asset paths. Windows runners may install the
    # engine on D: and use C: for TEMP. Stage a portable fixture, then save into
    # a *different* directory to exercise the serializer's path rebasing.
    fixture = tmp/'starter'
    (fixture/'scenes').mkdir(parents=True)
    (fixture/'assets/models').mkdir(parents=True)
    model = fixture/'assets/models/crystal.gltf'
    entry = fixture/'scenes/resonance.json'
    shutil.copyfile(DATA/'assets/models/crystal.gltf',model)
    shutil.copyfile(DATA/'scenes/resonance.json',entry)
    if DATA.drive.lower() != tmp.drive.lower():
        cross = tmp/'other-drive.json'
        clash = run('render','--config',config,'--output',tmp/'cross.png','--save-scene',cross,fail=True)
        assert b'same volume' in clash.stderr and not cross.exists(), clash.stderr
    run('render','--config',config,'--scene',entry,'--metadata','--output',a,'--save-scene',project)
    saved = json.loads(project.read_bytes())
    files = [Path(item['file']) for item in saved['assets'] if 'file' in item]
    assert len(files)==1 and not files[0].is_absolute() and (project.parent/files[0]).samefile(model)
    report=json.loads(a.with_suffix('.grid.json').read_bytes())
    assert report['columns']==50 and report['rows']==14
    run('render','--backend','cpu','--scene',project,'--output',b)
    assert a.read_bytes()==b.read_bytes(), 'project save/load changed image'
    run('render','--config',config,'--width','360','--output',b,'--overwrite','--metadata')
    assert json.loads(b.with_suffix('.grid.json').read_bytes())['columns']==60
    source=tmp/'raw \u6a21\u578b.gltf'
    shutil.copyfile(DATA/'assets/models/crystal.gltf',source)
    base=['terminal','--single-frame','--no-color','--columns','64','--rows','23']
    text=run(*base,'--backend','cpu','--scene',source).stdout
    assert any(ch>32 for ch in text)
    for key,value in [('version',0),('loopHistory',65),('spps',1),('glyphHeight',2000),('samples',5),('aspect',.01),
                      ('palette','unknown'),('ramp','x\t!'),('fov',1),('seed',-5),('width',154.5)]:
        data=json.loads(json.dumps(settings))
        (data if key=='version' else data['render'])[key]=value
        write(config,data)
        assert key.encode() in run(*base,'--config',config,fail=True).stderr, key
    for bad,key in [({'base':'invalid'},'base'),({'generator':{'sectors':15}},'sectors'),
                    ({'edits':{'bogus':{}}},'bogus'),({'assets':[{'id':'broken','type':'oops'}]},'oops')]:
        data={'format':'astra.scene','version':1,'base':'studio',**bad}
        write(project,data)
        err=run(*base,'--backend','cpu','--scene',project,fail=True).stderr
        assert key.encode() in err, err
    config.write_bytes(b'{"format":]')
    assert b'parse' in run(*base,'--config',config,fail=True).stderr
    for failure in [['--quality','orange'],['--spp','NaN'],['--aspect','inf'],['--eye','0,0,x'],
                    ['--rows','-1'],['--loop-history','65'],['--test-export-dir',str(tmp)],['--no-such-argument'],['--width'],['--scale','1.2junk']]:
        run(*base,'--backend','cpu',*failure,fail=True)
    cpu=run(*base,'--scene','studio','--backend','cpu').stdout
    # The adapter override cannot be satisfied on an ordinary workstation.
    # Check both strict and automatic backend selection.
    strict=run(*base,'--scene','studio','--adapter','32','--backend','vulkan',fail=True)
    fallback=run(*base,'--scene','studio','--adapter','32','--backend','auto')
    assert fallback.stdout==cpu and b'\x1b' not in fallback.stdout
    for profile in sorted((DATA/'presets').glob('*.json')):
        run(*base,'--config',profile,'--backend','cpu','--quality','compact')
    assert len(list((DATA/'presets').glob('*.json')))>=7
    # Outdoor settings, material edits, actual Library data and motion.
    library=run('library').stdout
    assert b'orbital-megastructure' in library and b'rt64' in library
    assert library.count(b'ASCII preview')>=2
    paths=run('views','--scene','rt64').stdout.splitlines()
    assert len(paths)>=30 and any(p.startswith(b'turboprop |') for p in paths)
    out=tmp/'snow.png'
    clone=tmp/'snow-again.png'
    changed=tmp/'winter.json'
    run('render','--scene','rt64','--wallpaper-mode','--fps','24','--preset','trellis','--backend','cpu',
        '--quality','performance','--width','480','--height','270',
        '--snow','1.3','--fog','1.52','--visibility','501','--wind','.25',
        '--cloud-base','201','--air-steps','7','--daylight','.83',
        '--interval','242','--no-traffic','--no-beacons','--no-tracking','--no-vegetation',
        '--forest','.36','--metadata','--output',out,'--save-scene',changed)
    data=json.loads(changed.read_bytes())
    assert data['base']=='rt64' and data['preset']=='trellis'
    assert data['render']['fps']==24 and data['render']['wallpaperMode'] and data['render']['quiet']
    wt=data['environment']['weather']
    assert abs(wt['snow']-1.3)<.0001 and abs(wt['fog']-1.52)<.0001 and wt['wind']==.25
    assert wt['steps']==7 and wt['interval']==242 and wt['visibility']==501 and wt['cloudBase']==201
    assert not any(wt[k] for k in ('beacons','vegetation','tracking','traffic'))
    assert abs(data['generator']['forest']-.36)<.0001
    grid=json.loads(out.with_suffix('.grid.json').read_bytes())
    assert grid['background']=='000000'
    assert len(grid['text'])==len(grid['rgb'])==grid['rows']
    for line,color in zip(grid['text'],grid['rgb']):
        assert len(line)==grid['columns'] and len(color)==6*len(line)
        assert all(32<=ord(ch)<=126 for ch in line)
        assert all(color[i:i+2]*3==color[i:i+6] for i in range(0,len(color),6))
    run('render','--scene',changed,'--backend','cpu','--output',clone)
    assert out.read_bytes()==clone.read_bytes(),'weather or rendering changed on project load'
    for option,value in [('--fog','nan'),('--snow','5'),('--visibility','59'),('--air-steps','60'),
                         ('--forest','0'),('--interval','30'),('--wind','-2')]:
        run(*base,'--scene','rt64',option,value,fail=True)
    run(*base,'--scene','meridian','--snow','2',fail=True)
    assert not list(tmp.rglob('*.partial-*'))
print('CLI validation, overrides, recovery, UTF-8 paths, fallback and shipped presets passed.')
