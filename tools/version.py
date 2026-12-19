"""Stage the next numeric version, preserving unrelated worktree edits."""
from pathlib import Path
import re
import subprocess
import sys


def git(*args):
    return subprocess.check_output(['git', *args], text=True).strip()


def parse(value):
    if not re.fullmatch(r'(?:0|[1-9][0-9]*)(?:\.(?:0|[1-9][0-9]*)){2}', value):
        sys.exit('Expected VERSION in major.minor.patch format')
    numbers = tuple(map(int, value.split('.')))
    if max(numbers) > 65535:
        sys.exit('Windows version fields must fit in 16 bits')
    return numbers


def write(path, version):
    value = '.'.join(map(str, version))
    parse(value)
    Path(path).write_text(value + '\n', encoding='ascii')


def install():
    hooks = Path(git('rev-parse', '--git-path', 'hooks'))
    hooks.mkdir(parents=True, exist_ok=True)
    scripts = list(Path('.githooks').glob('pre-*'))
    for src in scripts:
        dest = hooks / src.name
        if dest.exists() and dest.read_bytes() != src.read_bytes():
            sys.exit(f'Preserve and chain your existing {dest} before installing')
    for src in scripts:
        dest = hooks / src.name
        dest.write_bytes(src.read_bytes())
        dest.chmod(0o755)
    git('config', '--local', 'merge.mongoose-version.driver',
        'python3 tools/version.py --merge "%A" "%B"')


def bump():
    if subprocess.call(['git', 'diff', '--quiet', '--', 'VERSION']):
        sys.exit('Stage or restore your VERSION edit first')
    staged = parse(git('show', ':VERSION'))
    if subprocess.call(['git', 'cat-file', '-e', 'HEAD:VERSION'], stderr=subprocess.DEVNULL):
        if staged[2]:
            sys.exit('Start the version series at patch 0')
        return
    head = parse(git('show', 'HEAD:VERSION'))
    parents = [head]
    merging = Path(git('rev-parse', '--git-path', 'MERGE_HEAD'))
    if merging.exists():
        for commit in merging.read_text().splitlines():
            if git('ls-tree', '--name-only', commit, 'VERSION'):
                parents.append(parse(git('show', commit + ':VERSION')))
    major, minor, patch = max(parents)
    if len(parents) == 1 and staged[:2] > head[:2]:
        if staged[2]:
            sys.exit('Start a new minor version at patch 0')
        return
    # Derive from the commit, not a stale staged bump after a cancelled commit.
    write('VERSION', (major, minor, patch + 1))
    git('add', '--', 'VERSION')


if __name__ == '__main__':
    if sys.argv[1:] == ['--install']:
        install()
    elif sys.argv[1:2] == ['--merge']:
        ours, theirs = sys.argv[2:]
        write(ours, max(parse(Path(p).read_text().strip()) for p in (ours, theirs)))
    else:
        bump()
