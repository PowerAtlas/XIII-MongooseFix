"""Rehearse Complete against a disposable partial or full copy, on Linux or Wine."""
import argparse
import json
import shutil
import subprocess
import tempfile
from pathlib import Path
from complete import digest, INI


def snapshot(root):
    return {f.relative_to(root).as_posix(): digest(f) if f.is_file() else None
            for f in root.rglob('*')}


def check(package, stock, wine, full=False):
    manifest = json.loads((package / 'rc3.json').read_text())
    with tempfile.TemporaryDirectory(prefix='XIII - Classic ', dir=package.parent) as tmp:
        game = Path(tmp)
        if full:
            if game.is_relative_to(stock.resolve()):
                raise ValueError('Keep the extraction directory outside the game')
            if any(f.is_symlink() for f in stock.rglob('*')):
                raise ValueError('Expected a standalone game directory')
            shutil.copytree(stock, game, dirs_exist_ok=True)
            before = snapshot(game)
        for key in (() if full else manifest['base']):
            (game / key).parent.mkdir(exist_ok=True, parents=True)
            shutil.copyfile(stock / key, game / key)
        save = game / 'Save/XIII.pro' if not full else None
        if save:
            save.parent.mkdir()
            save.write_bytes(b'local profile sentinel')
        cmd = ([wine, str(package / 'XIIIMongooseFix-Installer-Windows.exe'),
                'Z:' + str(game).replace('/', chr(92))] if wine else
               [str(package / 'XIIIMongooseFix-Installer-Linux'), str(game)])

        def invoke(action, succeeds=True):
            result = subprocess.run(cmd + [action])
            if (result.returncode == 0) != succeeds:
                raise RuntimeError(action)
            if save and save.read_bytes() != b'local profile sentinel':
                raise RuntimeError('Profile changed')

        invoke('inspect')
        invoke('install')
        invoke('check')
        for key, spec in manifest['patches'].items():
            if digest(game / key) != spec['after']:
                raise ValueError(key)
        if full:
            expected = {**before, **manifest['files']}
            expected.update({k: p['after'] for k, p in manifest['patches'].items()})
            actual = snapshot(game)
            if (any(k not in actual or actual[k] != h for k, h in expected.items())
                    or any(actual[k] is not None for k in actual.keys() - expected.keys())):
                raise RuntimeError('Unexpected installed contents')
            invoke('install', False)
            probe = game / 'Maps/SSH101a.unr'
            original = probe.read_bytes()
            probe.write_bytes(original + b'x')
            invoke('check', False)
            invoke('undo', False)
            if probe.read_bytes() != original + b'x':
                raise RuntimeError('Modified map overwritten')
            probe.write_bytes(original)
            invoke('undo')
            if snapshot(game) != before:
                raise RuntimeError('Original tree differs after uninstall')
            print('Full round trip OK,', len(before), 'original entries', flush=True)
            return
        ini = game / INI
        if digest(ini) != manifest['files'][INI]:
            raise ValueError(INI)
        settings = ini.read_bytes() + b'\r\n; local change\r\n'
        ini.write_bytes(settings)
        invoke('install', False)
        invoke('undo')
        for key, expected in manifest['base'].items():
            if digest(game / key) != expected:
                raise ValueError(key)
        if any((game / name).exists() for name in manifest['files']):
            raise RuntimeError('Patch files left behind')
        backups = list(game.glob('Mongoose-*.ini.bak'))
        if len(backups) != 1 or backups[0].read_bytes() != settings:
            raise RuntimeError('Settings backup failed')
        print('Round trip OK', flush=True)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('work', type=Path)
    parser.add_argument('--wine')
    parser.add_argument('--vanilla', type=Path, help='Copy and compare an entire clean game')
    args = parser.parse_args()
    check(args.work.resolve() / 'Complete', args.vanilla or args.work / 'Original',
          args.wine, full=args.vanilla is not None)
