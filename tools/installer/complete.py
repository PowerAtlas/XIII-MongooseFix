"""Finish an audited graphics staging area with the matching Win32 release ZIP."""
from pathlib import Path
import argparse
import hashlib
import json
import re
import zipfile


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def finish(work, binary):
    root = work / 'Complete'
    version = (Path(__file__).resolve().parents[2] / 'VERSION').read_text().strip()
    if binary.name != f'XIIIMongooseFix-v{version}.zip':
        raise ValueError('Wrong plugin version')
    if digest(binary) != binary.with_suffix('.zip.sha256').read_text().split()[0]:
        raise ValueError('Wrong plugin checksum')
    manifest = json.loads((work / 'staged.json').read_text())
    files = manifest['files']
    if digest(root / 'changes.bin') != manifest['delta']:
        raise ValueError('Wrong character patch')
    for key in files:
        if not re.fullmatch(
                r'(?:TexturesAI/HD/(?:overlay\.txt|[A-F0-9]{16}\.dds)|'
                r'TexturesGenerated/HD/(?:(?:Banque01/)?[A-F0-9]{16}\.dds|Icons/(?:[1-9]|10)\.dds|live\.txt)|'
                r'system/MFModelsG?\.u|system/plugins/Backgrounds/(?:index\.txt|(?:pause|dossier|dossier-hover)\.dds|'
                r'[0-9]+/(?:[1-4]|pause|preview)\.dds))', key):
            raise ValueError(key)
    expected = {'TexturesAI/HD/': 2880, 'TexturesGenerated/HD/': 3099,
                'TexturesGenerated/HD/Banque01/': 15, 'TexturesGenerated/HD/Icons/': 10}
    for prefix, total in expected.items():
        if sum(k.startswith(prefix) and '/' not in k[len(prefix):] and k.endswith('.dds')
               for k in files) != total:
            raise ValueError(prefix)
    if len(files) != 6235:
        raise ValueError('Incomplete graphics set')
    with zipfile.ZipFile(binary) as archive:
        for key in ['system/plugins/XIIIMongooseFix.asi', 'system/dinput8.dll',
                    'system/plugins/XIIIMongooseFix.ini']:
            data = archive.read(key)
            if key.endswith('.ini'):
                for field, value in [('TexturePack', 2), ('GraphicsProfile', 4),
                                     ('TextureMax', 2048), ('Shader', 8)]:
                    data, count = re.subn(rb'(?m)^(' + field.encode() + rb' *= *)[0-9]+',
                                          rb'\g<1>' + str(value).encode(), data)
                    if count != 1:
                        raise ValueError(field)
            dest = root / 'data' / key
            dest.write_bytes(data)
            files[key] = digest(dest)
        for key in ['LICENSE', 'LICENSE-Loader.txt', 'README.md', 'CHANGELOG.md']:
            (root / key).write_bytes(archive.read(key))
    actual = {f.relative_to(root / 'data').as_posix() for f in (root / 'data').rglob('*') if f.is_file()}
    if actual != files.keys():
        raise ValueError('Unexpected files in staging area')
    for key, value in files.items():
        src = root / 'data' / key
        if src.resolve() != src.absolute() or digest(src) != value:
            raise ValueError(key)
    out = root / 'rc3.json'
    out.write_text(json.dumps(manifest, sort_keys=True, indent=2))
    print(digest(out))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('work', type=Path)
    parser.add_argument('binary', type=Path)
    args = parser.parse_args()
    finish(args.work.resolve(), args.binary.resolve())
