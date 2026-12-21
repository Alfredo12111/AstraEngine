"""Exercise a real Linux pseudo-terminal, including resize while paused."""
import fcntl
import json
import tempfile
from pathlib import Path
import os
import pty
import re
import select
import signal
import struct
import subprocess
import sys
import termios
import time

def resize(tty, width, height):
    fcntl.ioctl(tty, termios.TIOCSWINSZ,struct.pack('HHHH',height,width,width*9,height*18))

def exercise(color, interrupt, report):
    master, terminal=pty.openpty()
    resize(terminal,113,40)
    original=termios.tcgetattr(terminal)
    exe=Path(sys.argv[1]).resolve()
    p=subprocess.Popen([exe,'terminal','--backend','cpu','--hud','--fps','24','--color',color,
                        '--report',str(report),'--metadata'],cwd=report.parent,
          stdin=terminal, stdout=terminal, stderr=subprocess.PIPE, env={**os.environ,'TERM':'xterm-256color'})
    data=bytearray()
    def wait(needle):
        start=time.monotonic()
        while needle not in data:
            if select.select([master],[],[],.1)[0]:
                data.extend(os.read(master,65536))
            if time.monotonic()-start>15 or (p.poll() is not None and needle not in data):
                raise AssertionError((p.poll(),needle,data[-200:]))
    try:
        wait(b'112x38')
        os.write(master,b' ')
        wait(b'HOLD')
        resize(terminal,137,49)
        wait(b'136x47')
        os.write(master,b'3')
        wait(b'Axial Abyss')
        if not interrupt:
            os.write(master,b'b')
            wait(b'[1 Meridian]')
            os.write(master,b'2')
            wait(b'The long winter')
            os.write(master,b'\nk')
            wait(b'Saved astra-')
            grid,=report.parent.glob('astra-*.grid.json')
            info=json.loads(grid.read_bytes())
            assert (info['columns'],info['rows'])==(136,47)
            proof=report.parent/'replay.png'
            subprocess.run([exe,'replay','--input',grid,'--output',proof],check=True,timeout=30)
            assert grid.with_suffix('').with_suffix('.png').read_bytes()==proof.read_bytes()
            os.write(master,b',')
            wait(b'An arc around')
            os.write(master,b'cj')
            wait(b'High passage')
            os.write(master,b'b1')
            wait(b'   Axial Abyss')
        if interrupt:
            p.send_signal(signal.SIGINT)
        else:
            os.write(master,b'\x1b')
        wait(b'\x1b[?1049l')
        assert p.wait(timeout=5)==0, p.stderr.read()
        stats=json.loads(report.read_bytes())
        assert stats['swapchain']=='terminal' and stats['color']==color
        assert stats['columns']==136 and stats['rows']==47 and stats['frames']>=3
        assert termios.tcgetattr(terminal)==original
        assert b'\x1b[?25h' in data and b'\x1b[?25l' in data
        assert data.count(b'\x1b[2J')<=(5 if interrupt else 11)
        assert (b'\x1b[38;2;' in data)==(color=='truecolor')
        assert not re.search(rb'[^\x20-\x7e\x1b\r\n]',data)
    finally:
        if p.poll() is None:
            p.terminate()
            p.wait(timeout=5)
        os.close(master)
        os.close(terminal)

with tempfile.TemporaryDirectory() as directory:
    exercise('mono',True,Path(directory)/'mono.json')
    exercise('truecolor',False,Path(directory)/'color.json')
print('POSIX PTY resize, colors, pause, library, camera switch, signals and termios restoration passed.')
