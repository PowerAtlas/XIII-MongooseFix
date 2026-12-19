"""Rehearse both packaged executables against copies of the gallery pilot, on Linux."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import strand_patch as reference


def snapshot(root):
    return {f.relative_to(root).as_posix(): reference.digest(f)
            for f in root.rglob('*') if f.is_file()}


def rehearse(fixture, archive, windows):
    with tempfile.TemporaryDirectory() as temp:
        game = Path(temp) / 'Küste XIII'
        package = Path(temp) / 'Update'
        for name in [*reference.BASE, reference.PLUGIN]:
            target = game / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(fixture / name, target)
        (game / 'TexturesGenerated/HD').mkdir(parents=True)
        for name in ['Save/local.sav', 'system/XIII.ini', 'system/plugins/XIIIMongooseFix.ini']:
            sentinel = game / name
            sentinel.parent.mkdir(exist_ok=True)
            sentinel.write_bytes(b'preserve me')
        with zipfile.ZipFile(archive) as z:
            assert z.testzip() is None
            assert not any(name.endswith('.py') for name in z.namelist())
            z.extractall(package)
        binary = package / ('strand_patch.exe' if windows else 'strand_patch')
        binary.chmod(0o755)
        command = (['wine', str(binary), 'Z:' + str(game).replace('/', chr(92))]
                   if windows else [str(binary), str(game)])

        def invoke(*args, reject=False):
            p = subprocess.run([*command, *args], capture_output=True, timeout=60)
            assert p.returncode == (2 if reject else 0), (command, args, p)
            if reject:
                assert b'strand_patch:' in p.stderr, p

        original = snapshot(game)
        backup = game / '.mongoose-strand-u31'
        plugin = game / reference.PLUGIN
        first = game / reference.ACTORS[0]
        manifest = package / 'payload.json'
        encoded = manifest.read_bytes()
        hashes = json.loads(encoded)
        assert set(hashes) == {reference.PLUGIN, *reference.ACTORS}
        assert original[reference.PLUGIN] == reference.OLD
        for actors in (False, True):
            flags = ['--actors'] if actors else []
            expected = original | (hashes if actors else {reference.PLUGIN: hashes[reference.PLUGIN]})
            invoke(*flags)
            assert snapshot(game) == expected | {
                '.mongoose-strand-u31/original.bin': reference.OLD,
                '.mongoose-strand-u31/installed.json': reference.digest(backup / 'installed.json'),
            }
            assert json.loads((backup / 'installed.json').read_text()) == (
                [reference.PLUGIN, *reference.ACTORS] if actors else [reference.PLUGIN])
            invoke(*flags, reject=True)
            invoke('--undo')
            assert snapshot(game) == original and not backup.exists()
            # Prove both old backup directions, including optional actor lists.
            reference.apply(game, package, actors=actors)
            invoke('--undo')
            assert snapshot(game) == original
            invoke(*flags)
            reference.apply(game, package, undo=True)
            assert snapshot(game) == original

        invoke('--actors', '--undo', reject=True)
        for target in [game / 'system/XIII.exe', plugin, package / reference.PLUGIN, manifest]:
            data = target.read_bytes()
            target.write_bytes(data + b'!')
            invoke(reject=True)
            assert target.read_bytes() == data + b'!' and not backup.exists()
            target.write_bytes(data)
        # Replacing a file and editing its hash must fail against the pinned manifest.
        source = package / reference.PLUGIN
        data = source.read_bytes()
        source.write_bytes(b'wrong version')
        manifest.write_text(json.dumps(hashes | {reference.PLUGIN: reference.digest(source)}))
        invoke(reject=True)
        source.write_bytes(data)
        manifest.write_bytes(encoded)
        first.write_bytes(b'user')
        invoke('--actors', reject=True)
        assert first.read_bytes() == b'user'
        first.unlink()
        for directory in [plugin.parent, first.parent]:
            relocated = directory.with_name('elsewhere')
            directory.rename(relocated)
            directory.symlink_to(relocated)
            invoke('--actors', reject=True)
            directory.unlink()
            relocated.rename(directory)
        if not windows:  # Wine hides POSIX links to individual files from Win32.
            plugin.rename(game / 'foreign')
            plugin.symlink_to(game / 'foreign')
            invoke(reject=True)
            plugin.unlink()
            (game / 'foreign').rename(plugin)
        assert snapshot(game) == original
        invoke('--actors')
        for target in [first, plugin, backup / 'installed.json', backup / 'original.bin']:
            data = target.read_bytes()
            target.write_bytes(b'user')
            changed = snapshot(game)
            invoke('--undo', reject=True)
            assert snapshot(game) == changed
            target.write_bytes(data)
        saved = game / 'saved'
        backup.rename(saved)
        backup.symlink_to(saved)
        invoke('--undo', reject=True)
        backup.unlink()
        saved.rename(backup)
        plugin.unlink()
        first.unlink()
        (game / 'system/XIII.exe').write_bytes(b'Steam update')
        invoke('--undo')
        shutil.copyfile(fixture / 'system/XIII.exe', game / 'system/XIII.exe')
        assert snapshot(game) == original and not backup.exists()
        print(binary.name, 'round trips, Python compatibility and failure cases passed', flush=True)


if __name__ == '__main__':
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument('fixture', type=Path, help='December pilot with original gallery plugin')
    args.add_argument('archive', type=Path)
    opt = args.parse_args()
    if not __debug__:
        args.error('Tests require Python assertions')
    for windows in [False, True]:
        rehearse(opt.fixture, opt.archive, windows)
