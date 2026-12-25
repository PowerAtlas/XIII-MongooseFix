"""Pack only approved release files. Run after install/check/undo on a disposable game."""
from pathlib import Path
import argparse
import json
import subprocess
from complete import REPO, digest


def pack(work):
    root = work / 'Complete'
    version = (REPO / 'VERSION').read_text().strip()
    manifest = json.loads((root / 'rc3.json').read_text())
    if manifest['version'] != version:
        raise ValueError('Wrong manifest version')
    expected = {'data/' + name: h for name, h in manifest['files'].items()}
    expected.update({p['file']: p['digest'] for p in manifest['patches'].values()})
    docs = ['README.md', 'LICENSE', 'LICENSE-Loader.txt', 'CHANGELOG.md',
            'standalone/steamdeck/README.md', 'tools/installer/BUILD.md']
    docs += [str(p.relative_to(REPO)) for p in (REPO / 'docs/screenshots').glob('*.png')]
    expected.update({n: digest(REPO / n) for n in docs})
    for n in ['rc3.json', 'XIIIMongooseFix-Installer-Linux', 'XIIIMongooseFix-Installer-Windows.exe']:
        expected[n] = digest(root / n)
    for p in root.rglob('*'):
        if p.resolve() != p or (not p.is_dir() and str(p.relative_to(root)) not in expected):
            raise ValueError(p)
    for n, h in expected.items():
        if digest(root / n) != h:
            raise ValueError(n)
    out = work / 'public'
    out.mkdir()
    listing = work / 'archive-files.txt'
    listing.write_text(''.join(f'Complete/{k}\n' for k in sorted(expected)))
    archive = out / f'XIII-MongooseFix-Complete-v{version}.7z'
    subprocess.run(['7z', 'a', '-t7z', '-mx=1', '-mmt=8', '-v1900m',
                    str(archive), '@' + str(listing)], cwd=work, check=True)
    subprocess.run(['7z', 't', str(archive) + '.001'], check=True)
    sums = ''.join(f'{digest(f)}  {f.name}\n' for f in sorted(out.iterdir()))
    (out / 'SHA256SUMS').write_text(sums)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('work', type=Path)
    pack(parser.parse_args().work.resolve())
