#!/usr/bin/env python3
"""check_starts.py: prove that no program of a release can start another one.

    check_starts.py LLVMBIN PATH...

Goes through each PATH (folders, and zips such as an .apk), and for every program or library in it lists what it takes
from the system (LLVMBIN's llvm-nm and llvm-readobj, for any system's). It fails on a call that starts a process, on the name of a
shell or a terminal in the program, in ASCII or in Windows' UTF-16, and on a script or a second program among the files.
"""
import io
import os
import re
import subprocess
import sys
import tempfile
import zipfile

CALLS = re.compile(r'^_?(CreateProcess\w*|ShellExecute\w*|WinExec|posix_spawnp?|v?fork|exec(l|le|lp|v|ve|vp|vpe|vP)|fexecve|'
                   r'system|_?w?system|_?w?popen|_?w?(exec|spawn)[lv]p?e?|wordexp|AllocConsole|_?OBJC_CLASS_\$_(NSTask|NSAppleScript))$')
SHELLS = [w.encode() for w in ('powershell', 'pwsh', 'cmd.exe', 'conhost', 'wscript', 'cscript', '/bin/sh', '/bin/bash', 'osascript',
                               'gnome-terminal', 'xterm')]
PROGRAM = (b'MZ', b'\x7fELF', b'\xcf\xfa\xed\xfe', b'\xca\xfe\xba\xbe')
SCRIPT = ('.sh', '.ps1', '.bat', '.cmd', '.vbs', '.command')


def files(path):
    if os.path.isdir(path):
        for d, _, names in sorted(os.walk(path)):
            for n in sorted(names):
                yield from files(os.path.join(d, n))
        return
    body = open(path, 'rb').read()
    yield path, body
    if body[:4] == b'PK\3\4':
        with zipfile.ZipFile(io.BytesIO(body)) as z:
            for n in z.namelist():
                yield path + '!' + n, z.read(n)


def taken(tools, body):
    """the names it takes from the system"""
    with tempfile.NamedTemporaryFile() as f:
        f.write(body)
        f.flush()
        run = lambda tool, *a: subprocess.run([os.path.join(tools, tool), *a, f.name], capture_output=True, text=True, check=True).stdout
        if body[:2] == b'MZ':
            names = re.findall(r'Symbol: (\S+)', run('llvm-readobj', '--coff-imports'))
        elif body[:4] == b'\x7fELF':
            names = run('llvm-nm', '-D', '--undefined-only', '-j').split()
        else:                                   # (of every processor in it)
            names = [n for n in run('llvm-nm', '--undefined-only', '-j', '--arch=all').splitlines() if n and ' ' not in n and n[-1] != ':']
    return sorted({n.split('@')[0] for n in names})


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    bad = 0
    for path in sys.argv[2:]:
        programs = []
        for name, body in files(path):
            say = []
            if name.lower().endswith(SCRIPT) or body[:2] == b'#!':
                say.append('is a script')
            if body[:4] in PROGRAM or body[:2] == b'MZ':
                programs.append(name)
                names = taken(sys.argv[1], body)
                if len(names) < 20:
                    say.append('takes only %d names from the system: not read right' % len(names))
                say += ['can call ' + n for n in names if CALLS.match(n)]
                low = body.lower().replace(b'xterminator', b'')         # (a game controller's name)
                say += ['names ' + w.decode() for w in SHELLS if w in low or w.decode().encode('utf-16-le') in low]
                print('%s: takes %d names from the system' % (os.path.basename(name), len(names)))
            for s in say:
                print('%s: %s' % (name, s))
            bad += len(say)
        where = [p.split('!')[0] if '!' in p else path for p in programs]
        if not where or len(where) != len(set(where)):
            sys.exit('check_starts: a download has one program: %s' % ', '.join(programs))
    if bad:
        sys.exit('check_starts: a release starts no other program')
    print('check_starts: nothing that starts another program')


if __name__ == '__main__':
    main()
