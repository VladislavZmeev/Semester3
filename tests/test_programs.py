import os
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
checks = 0


def run(name, *args, data=None, ok=True, timeout=15):
    global checks
    result = subprocess.run([str(ROOT / 'build' / name), *map(str, args)],
                            input=data, capture_output=True, timeout=timeout)
    if ok:
        assert result.returncode == 0, (name, args, result.returncode, result.stderr)
    else:
        assert result.returncode != 0, (name, args)
    checks += 1
    return result


with tempfile.TemporaryDirectory() as temp:
    folder = Path(temp)
    src, dst = folder / 'source', folder / 'dest'
    contents = os.urandom(200000)
    src.write_bytes(contents)
    empty = folder / 'empty'
    empty.touch()
    for name in ['sem 2/my_cat_a', 'sem 2/my_cat_b', 'sem 4/pcat',
                 'sem 12/scat']:
        assert run(name, src).stdout == contents
        assert run(name, empty).stdout == b''
        run(name, folder / 'missing', ok=False)
    for name in ['sem 2/my_cat_a', 'sem 2/my_cat_b']:
        assert run(name, data=contents).stdout == contents
    for n in [1, 2, 5]:
        assert run('sem 12/epcat', n, src).stdout == contents
        assert run('sem 12/epcat', n, data=contents).stdout == contents
        assert run('sem 12/epcat', n, empty).stdout == b''
        run('sem 12/epcat', n, folder / 'missing', ok=False)
    short = folder / 'signals'
    short.write_bytes(bytes(range(256)) * 4)
    assert run('sem 11/sig_pcat', short).stdout == short.read_bytes()
    assert run('sem 11/sig_pcat', empty).stdout == b''
    run('sem 11/sig_pcat', folder / 'missing', ok=False)
    run('sem 9/mmapcopy', src, dst)
    assert dst.read_bytes() == contents
    run('sem 9/mmapcopy', empty, dst)
    assert dst.read_bytes() == b''
    alias = folder / 'alias'
    os.link(src, alias)
    run('sem 9/mmapcopy', src, alias, ok=False)
    assert src.read_bytes() == contents
    run('sem 5/myls', folder)

result = run('sem 9/sharedmem', 4, 10000)
assert b'count=40000 expected=40000' in result.stdout
for _ in range(3):
    result = run('sem 7/boat', 7, 3, 2, 5)
    lines = result.stdout.decode().splitlines()
    assert len([line for line in lines if line.startswith('board ')]) == 15
    assert len([line for line in lines if line.startswith('leave ')]) == 15
    assert len([line for line in lines if line.startswith('sail ')]) == 5
for args in [(1, 1, 1, 1, 1), (4, 3, 5, 3, 17), (8, 2, 1, 1, 25), (2, 4, 10, 10, 3)]:
    result = run('sem 10/pizza', *args)
    text = result.stdout.decode()
    ready = sorted(map(int, re.findall(r'^ready (\d+) ', text, re.M)))
    delivered = sorted(map(int, re.findall(r'^delivered (\d+)$', text, re.M)))
    assert ready == delivered == list(range(1, args[-1] + 1)), text
    assert f'produced={args[-1]} delivered={args[-1]}' in text
run('sem 6/chelnock', 4, 1)
run('sem 7/semaphore', 10)
assert run('sem 4/myshell', data=b'printf abc | tr a-z A-Z | wc -c\nmyexit\n').stdout.strip() == b'3'
assert run('sem 4/myshell', data=b'seq 1 100000 | wc -l\n').stdout.strip() == b'100000'
run('sem 4/myshell', data=b'| cat\n\nmyexit\n')
run('sem 3/mytime', 'true')
run('sem 3/mytime', 'false', ok=False)
run('sem 3/mytime', 'definitely-no-such-command', ok=False)
run('sem 3/parent_child_pid')
assert run('sem 3/sleepsort', 0, 1).stdout.split() == [b'0', b'1']
print(f'OK: {checks} launches, file contents and concurrency results checked')
