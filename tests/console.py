"""Real, windowless Windows ConPTY resize and terminal-state regression."""
import sys,subprocess,shutil,tempfile,pathlib,json
import ctypes as c, ctypes.wintypes as w, threading, os, time, re
k=c.WinDLL("kernel32",use_last_error=True)
P=c.c_void_p
D=w.DWORD
H=w.HANDLE
class PI(c.Structure): _fields_=[("handle",H),("thread",H),("pid",D),("tid",D)]
class SI(c.Structure):
    _fields_=[("cb",D),("lpReserved",P),("desktop",P),("title",P),('flags',D*8),('show',w.WORD),('res',w.WORD),('p2',P),('io',H*3),('attrs',P)]
def fn(name,ret,*args):
    f=getattr(k,name);f.argtypes=args;f.restype=ret;return f
pipe=fn("CreatePipe",w.BOOL,P,P,P,D)
con=fn("CreatePseudoConsole",c.c_long,D,H,H,D,P)
init=fn("InitializeProcThreadAttributeList",w.BOOL,P,D,D,P)
setattrlist=fn("UpdateProcThreadAttribute",w.BOOL,P,D,c.c_size_t,P,c.c_size_t,P,P)
start=fn("CreateProcessW",w.BOOL,w.LPCWSTR,w.LPWSTR,P,P,w.BOOL,D,P,w.LPCWSTR,P,P)
resize=fn("ResizePseudoConsole",c.c_long,H,D)
wait=fn("WaitForSingleObject",D,H,D)
close=fn("CloseHandle",w.BOOL,H)
end=fn("ClosePseudoConsole",None,H)
drop=fn("DeleteProcThreadAttributeList",None,P)
read=fn("ReadFile",w.BOOL,H,P,D,P,P)
write=fn("WriteFile",w.BOOL,H,P,D,P,P)
exitcode=fn("GetExitCodeProcess",w.BOOL,H,P)
def check(v):
    if not v: raise c.WinError(c.get_last_error())
def run(args,cancel=None,*,executable=None,dimensions=(160,48),profile=False,shots=None):
    ir,iw,orr,ow,hpc=[H() for _ in range(5)]
    check(pipe(c.byref(ir),c.byref(iw),None,0));check(pipe(c.byref(orr),c.byref(ow),None,0))
    cols,rows=dimensions
    hr=con((rows<<16)|cols,ir,ow,0,c.byref(hpc));assert hr==0,hr
    close(ir);close(ow)
    size=c.c_size_t();init(None,1,0,c.byref(size))
    buf=c.create_string_buffer(size.value)
    check(init(buf,1,0,c.byref(size)))
    check(setattrlist(buf,0,0x00020016,hpc,c.sizeof(H),None,None))
    si=SI();si.cb=c.sizeof(si);si.attrs=c.addressof(buf)
    pi=PI()
    path=os.path.abspath(executable or sys.argv[1])
    params=[path,"terminal","--hud","--duration","60","--fps","20",*args]
    if shots is not None:params.append("--metadata")
    if profile:
        if "--frames" not in args: raise ValueError("Finite frame count required")
        params=[path,"terminal",*args]
    if cancel is not None:
        params=[path,"export","--backend","cpu","--width","480","--height","270",
            "--quality","compact","--scene","studio","--duration","120","--fps","30",
            "--output",str(cancel),"--overwrite"]
    cmd=c.create_unicode_buffer(subprocess.list2cmdline(params))
    output=bytearray()
    def drain():
        b=c.create_string_buffer(65536);n=D()
        while read(orr,b,len(b),c.byref(n),None):
            output.extend(b.raw[:n.value])
    thread=threading.Thread(target=drain,daemon=True);thread.start()
    def keys(keys):
        n=D();check(write(iw,keys,len(keys),c.byref(n),None));assert n.value==len(keys)
    def waitfor(text, offset=0, seconds=4):
        until=time.monotonic()+seconds
        while time.monotonic()<until and wait(pi.handle,0)==258:
            if text in output[offset:]:return
            time.sleep(.025)
        assert text in output[offset:],(text,bytes(output[-350:]))
    try:
        getstd=fn("GetStdHandle",H,D)
        setstd=fn("SetStdHandle",w.BOOL,D,H)
        std={i:getstd(i) for i in (-10,-11,-12)}
        try:
            for i in std:setstd(i,None)
            check(start(path,cmd,None,None,False,0x80000,None,shots,c.byref(si),c.byref(pi)))
        finally:
            for i in std:setstd(i,std[i])
        close(pi.thread)
        if cancel is not None:
            waitfor(b'Exporting 3600',seconds=15)
            time.sleep(.35)
            keys(b'\x03')
            assert wait(pi.handle,8000)==0,'encoder did not cancel'
            code=D();exitcode(pi.handle,c.byref(code))
            assert code.value==130,(code.value,bytes(output[-240:]))
            assert cancel.read_bytes()==b'keep' and not list(cancel.parent.glob('*.partial-*'))
            print('Cancelled the live FFmpeg encoder and preserved the previous target.')
            return
        if profile:
            assert wait(pi.handle,45000)==0, 'profile timeout'
            code=D();check(exitcode(pi.handle,c.byref(code)))
            assert code.value==0,(code.value,bytes(output[-520:]))
            assert b'1049h' in output and len(output)>2000,'No frame output to ConPTY'
            return
        waitfor(b'159x46',seconds=15)
        pos=len(output);keys(b' ');waitfor(b'HOLD',pos)
        time.sleep(.25);pause=len(output);time.sleep(.25)
        assert len(output)-pause < 150, 'pause is redrawing'
        pos=len(output);keys(b'4');waitfor(b'Exterior',pos)
        pos=len(output);keys(b'\x1b[C');time.sleep(.25)
        assert len(output)>pos, 'arrow did not redraw'
        pos=len(output);keys(b'2');waitfor(b'Crossing',pos)
        pos=len(output);assert resize(hpc,(39<<16)|110)==0
        waitfor(b'109x37',pos)
        pos=len(output);keys(b'1');waitfor(b'Inside',pos)
        pos=len(output);keys(b'b');waitfor(b'Meridian',pos)
        pos=len(output);keys(b'2');waitfor(b'The long winter',pos,14)
        pos=len(output);keys(b'\r');waitfor(b'HOLD',pos)
        if shots is not None:
            pos=len(output);keys(b'k');waitfor(b'Saved astra-',pos,12)
            grid,=pathlib.Path(shots).glob('astra-*.grid.json')
            snapshot=json.loads(grid.read_bytes())
            assert (snapshot['columns'],snapshot['rows'])==(109,37)
            original=grid.with_suffix('').with_suffix('.png')
            proof=grid.parent/'replay.png'
            subprocess.run([path,'replay','--input',grid,'--output',proof],check=True,timeout=30)
            assert proof.read_bytes()==original.read_bytes()
            assert not list(grid.parent.glob('*.partial-*'))
        pos=len(output);keys(b',');waitfor(b'An arc around',pos)
        pos=len(output);keys(b'cj');waitfor(b'High passage',pos,9)
        pos=len(output);keys(b'b1');waitfor(b'Inside',pos,14)
        pos=len(output);keys(b'b');waitfor(b'HOLD',pos)
        keys(b' ');time.sleep(.21)
        keys(b'\x03' if '--mono' in args else b'\x1b')
        assert wait(pi.handle,4500)==0,'terminal did not exit'
        code=D();exitcode(pi.handle,c.byref(code));assert code.value in (0,130),code.value
    finally:
        if pi.handle:
            if wait(pi.handle,0)==258:
                keys(b'\x1b')
                wait(pi.handle,24000)
            close(pi.handle)
        close(iw);end(hpc);thread.join(2);close(orr);drop(buf)
    text=bytes(output)
    for marker in (b'1049h',b'1049l',b'?25h',b'?25l'):
        assert marker in text,(marker,text[:80],text[-90:])
    print('Passed ConPTY',args,len(output),'bytes, pause, paths, library round trip, resize, state restoration')
if __name__=='__main__':
    for options in (['--backend','cpu','--mono'],
                    ['--backend',sys.argv[2] if len(sys.argv)>2 else 'auto','--color','truecolor']):
        with tempfile.TemporaryDirectory(prefix="Astra live capture ") as shots:
            run(options,shots=shots)
    if shutil.which("ffmpeg"):
        with tempfile.TemporaryDirectory(prefix="Astra cancellation ") as temp:
            sentinel=pathlib.Path(temp)/"movie.mp4"
            sentinel.write_bytes(b'keep')
            run([],cancel=sentinel)
