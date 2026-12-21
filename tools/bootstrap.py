"""Stage pure sources with a SHA-256 lock. No global installs and no runtime fetch."""
import argparse,hashlib,json,pathlib,shutil,urllib.request,zipfile,sys
root=pathlib.Path(__file__).resolve().parents[1]
deps=root/'.deps'
deps.mkdir(exist_ok=True)
args=argparse.ArgumentParser()
args.add_argument('--validation',action='store_true')
args.add_argument('--offline',action='store_true')
args.add_argument('--cpu-only',action='store_true')
opt=args.parse_args()
sources=json.loads((root/'dependencies.json').read_text())
if opt.validation: sources+=json.loads((root/'tools/validation-lock.json').read_text())
for spec in sources:
    path=deps/spec['file']
    if opt.cpu_only and path.stem in ('volk','vma','headers','glslang','glfw','imgui'): continue
    if not path.is_file():
        if opt.offline: sys.exit('Missing offline dependency: '+str(path))
        print('Fetching '+path.name,flush=True)
        with urllib.request.urlopen(spec['url'],timeout=120) as req:
            data=req.read(32*1024*1024)
        if hashlib.sha256(data).hexdigest()!=spec['sha256']:sys.exit('Source hash differs: '+path.name)
        path.write_bytes(data)
    if hashlib.sha256(path.read_bytes()).hexdigest()!=spec['sha256']:
        sys.exit('Dependency hash mismatch: '+str(path))
    if path.suffix=='.zip':
        with zipfile.ZipFile(path) as z:
            folder=deps/z.namelist()[0]
            stamp=folder/'.astra-hash'
            if not stamp.is_file() or stamp.read_text()!=spec['sha256']:
                for member in z.infolist():
                    if not (deps/member.filename).resolve().is_relative_to(folder.resolve()):
                        sys.exit('Invalid archive path '+member.filename)
                z.extractall(deps)
                stamp.write_text(spec['sha256'])
    if path.suffix=='.ttf' or path.name=='OFL.txt':
        dest=root/'assets'/'fonts'/path.name
        dest.parent.mkdir(exist_ok=True,parents=True)
        if not dest.exists() or dest.read_bytes()!=path.read_bytes():shutil.copyfile(path,dest)
print('Dependency integrity verified.')
