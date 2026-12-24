#!/usr/bin/env python3
"""An update being put in place (packaging/launch.sh and put.sh), in every state a power cut can leave, with a stand-in
for the app: python3 tests/put_update.py <a folder for the cases>
Each case gets a new folder of its own in there; nothing is deleted."""
import os, shutil, subprocess, sys, tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent.parent / 'packaging'
ROOT = Path(tempfile.mkdtemp(prefix='put-', dir=sys.argv[1]))
RUN = '''#!/bin/bash
D="$(cd "$(dirname "$0")" && pwd)"
echo "runs $(cat "$D/VERSION") $(cat "$D/bin/twinana") $(cat "$D/lib/libx.so") $(cat "$D/share/twinana/lang/ko.tsv") $*"
exit 7
'''
ORDER = ['bin/twinana', 'lib/libx.so', 'put.sh', 'run.sh', 'share/twinana/lang/ko.tsv', 'share/twinana/new dir/a file']
checks = failed = 0


def write(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, newline='\n')


def app(folder, version):
    write(folder / 'VERSION', version + '\n')
    write(folder / 'bin/twinana', f'program {version}\n')
    write(folder / 'lib/same.so', 'same\n')
    write(folder / 'lib/libx.so', f'lib {version}\n')
    write(folder / 'share/twinana/lang/ko.tsv', f'ko {version}\n')
    write(folder / 'share/twinana/font', 'same\n')
    write(folder / 'run.sh', RUN)
    for f in ('launch.sh', 'put.sh'): write(folder / f, (HERE / f).read_text())


# (sync waits for all the computer has to write: not needed here)
QUICK = ROOT / 'quick'
write(QUICK / 'sync', '#!/bin/sh\n')
(QUICK / 'sync').chmod(0o755)


class Case:
    def __init__(self, name, update=True, made_for='0.6.0', folder='twinana'):
        global checks
        self.name, self.d = name, ROOT / f'{checks:02}' / folder
        self.n = self.d / '.update/Twinana'
        app(self.d, '0.6.0')
        write(self.d / 'share/twinana/old.txt', 'gone in the new one\n')
        write(self.d / 'own-file', 'not the app\'s\n')
        if update:
            app(self.n, '0.6.1')
            write(self.n / 'share/twinana/new dir/a file', 'new\n')
            with open(self.n / 'launch.sh', 'a', newline='\n') as f: f.write('# newer\n')
            write(self.d / '.update/ready', made_for + '\n')

    def copied(self, files):
        for f in files:
            (self.d / f).parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(self.n / f, self.d / f)
        return self

    def see(self, version, waiting=False, says=None, path=None, files=None):
        """starts it as BananaOS does, and looks at what ran and at what is there after it"""
        global checks, failed
        checks += 1
        files = files or version
        env = dict(os.environ, PATH=':'.join(map(str, [path or QUICK, QUICK, os.environ['PATH']])))
        r = subprocess.run(['bash', str(self.d / 'launch.sh'), 'a', 'b c'], cwd='/', capture_output=True, text=True, env=env)
        there = {str(p.relative_to(self.d)) for p in self.d.rglob('*') if p.is_file() and '.update' not in p.relative_to(self.d).parts}
        want = {'VERSION', 'launch.sh', 'put.sh', 'run.sh', 'own-file', 'bin/twinana', 'lib/same.so', 'lib/libx.so', 'share/twinana/lang/ko.tsv', 'share/twinana/font'}
        want |= {'share/twinana/new dir/a file'} if files == '0.6.1' else {'share/twinana/old.txt'}
        lines = r.stdout.splitlines()
        wrong = []
        if not lines or lines[-1] != f'runs {version} program {files} lib {files} ko {files} a b c': wrong.append(f'ran: {r.stdout!r} {r.stderr!r}')
        if r.returncode != 7: wrong.append(f'ended with {r.returncode}')
        if there != want: wrong.append(f'files: {sorted(there ^ want)}')
        if (self.d / '.update').exists() != waiting: wrong.append('.update ' + ('is gone' if waiting else 'is still there'))
        if ('# newer' in (self.d / 'launch.sh').read_text()) != (files == '0.6.1'): wrong.append('launch.sh is the other version\'s')
        if says is not None and says not in r.stdout + r.stderr: wrong.append(f'did not say {says!r}: {r.stdout!r} {r.stderr!r}')
        if wrong: failed += 1
        print('BAD ' if wrong else 'ok  ', self.name, *wrong, sep='  ', flush=True)
        return self


Case('no update', update=False).see('0.6.0')
c = Case('an update').see('0.6.1', says='0.6.1 is in place')
c.name = 'the start after it'
c.see('0.6.1')
Case('a folder with a space', folder='a folder').see('0.6.1')

c = Case('a download that was cut short'); (c.d / '.update/ready').rename(c.d / '.update/x'); c.see('0.6.0', waiting=True)
c = Case('the word that it is whole is empty'); write(c.d / '.update/ready', ''); c.see('0.6.0', waiting=True)

for k in range(len(ORDER) + 1):
    c = Case(f'cut after {k} files').copied(ORDER[:k]); write(c.d / '.update/begun', ''); c.see('0.6.1')
c = Case('the program is empty').copied(ORDER); write(c.d / 'bin/twinana', ''); c.see('0.6.1')
c = Case('a library half written').copied(ORDER[:1]); write(c.d / 'lib/libx.so', 'lib'); c.see('0.6.1')
c = Case('run.sh is empty').copied(ORDER[:3]); write(c.d / 'run.sh', ''); c.see('0.6.1')
c = Case('cut before the start script\'s turn').copied(ORDER); write(c.d / 'launch.sh.new', ''); c.see('0.6.1')
Case('cut before VERSION').copied(ORDER + ['launch.sh']).see('0.6.1')
c = Case('VERSION is empty').copied(ORDER + ['launch.sh']); write(c.d / 'VERSION', ''); c.see('0.6.1')
c = Case('VERSION is zeros').copied(ORDER + ['launch.sh']); write(c.d / 'VERSION', '\0' * 6); c.see('0.6.1')
c = Case('VERSION is what was on the card before').copied(ORDER + ['launch.sh']); (c.d / 'VERSION').write_bytes(b'\x93\x00\xffq7.'); c.see('0.6.1')
c = Case('cut before VERSION has its name').copied(ORDER + ['launch.sh']); write(c.d / 'VERSION.new', ''); c.see('0.6.1')
Case('cut after VERSION').copied(ORDER + ['launch.sh', 'VERSION']).see('0.6.1')

Case('made for another version', made_for='0.5.9').see('0.6.0')
c = Case('a later one copied over it by hand'); write(c.d / 'VERSION', '0.7.0\n'); c.see('0.7.0', files='0.6.0')
c = Case('no put.sh in it'); (c.n / 'put.sh').rename(c.n / 'x'); c.see('0.6.0', waiting=True)

# a df that says how much is free: without room nothing is touched and the update goes, unless it had begun
def free(kb):
    d = ROOT / f'free{kb}'
    write(d / 'df', f'#!/bin/sh\necho "Filesystem 1024-blocks Used Available Capacity Mounted"\necho "x 100 100 {kb} 100% /"\n')
    (d / 'df').chmod(0o755)
    return d


full = free(10)
Case('no room').see('0.6.0', says='not enough space', path=full)
c = Case('no room on the way, though it is smaller in the end'); write(c.n / 'lib/same.so', 'x' * 3000000); write(c.d / 'share/twinana/font', 'x' * 8000000); c.see('0.6.0', says='not enough space', path=free(5000))
c = Case('room for that'); write(c.n / 'lib/same.so', 'x' * 3000000); write(c.d / 'share/twinana/font', 'x' * 8000000); c.see('0.6.1', path=free(8000))
c = Case('no room, but begun').copied(ORDER[:2]); write(c.d / '.update/begun', ''); c.see('0.6.1', path=full)
print(f'{checks} checks, {failed} failed')
sys.exit(failed > 0)
