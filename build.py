from pathlib import Path
import os
import re
import shlex
import subprocess
import sys

root = Path(__file__).resolve().parent
compiler = shlex.split(os.environ.get('CC', 'gcc'))
flags = shlex.split(os.environ.get('CFLAGS', '-std=c11 -O2 -Wall -Wextra -Wpedantic'))
headers = list((root / 'common').glob('*.h'))
for folder in sorted(root.iterdir()):
    if not folder.is_dir() or not re.fullmatch(r'sem [1-9][0-9]*', folder.name):
        continue
    for source in sorted(folder.glob('*.c')):
        target = root / 'build' / folder.name / source.stem
        if '--clean' in sys.argv:
            if target.is_file():
                target.unlink()
            continue
        if target.exists() and target.stat().st_mtime >= max(p.stat().st_mtime for p in [source, *headers]):
            continue
        target.parent.mkdir(parents=True, exist_ok=True)
        libraries = ['-pthread']
        if source.name == 'epcat.c':
            libraries += shlex.split(subprocess.check_output(
                ['pkg-config', '--cflags', '--libs', 'libuv'], text=True))
        subprocess.run([*compiler, '-D_DEFAULT_SOURCE', '-D_POSIX_C_SOURCE=200809L',
                        *flags, str(source), '-o', str(target), *libraries], check=True)
