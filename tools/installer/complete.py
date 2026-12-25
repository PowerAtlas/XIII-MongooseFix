"""Stage Complete from verified private inputs. Never walk the player's game for packaging."""
import argparse
import hashlib
import json
import re
import shutil
import struct
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
PLUGIN = 'system/plugins/XIIIMongooseFix.asi'
INI = 'system/plugins/XIIIMongooseFix.ini'
ART = 'system/plugins/SSH1-Barriers.bgra'
PATCHES = ('system/PC/xiiipersos.u', 'Maps/SSH101a.unr', 'Maps/USA01.unr',
           'TexturesPC/XIIICamp.utx', 'StaticMeshes/SSH1_Pack.usx',
           'StaticMeshes/StatiCamp.usx', 'StaticMeshes/StaticAdmin.usx',
           'StaticMeshes/StaticExplosifs.usx')
CONTENT = re.compile(
    r'TexturesAI/HD/(?:overlay\.txt|[A-F0-9]{16}\.dds)|'
    r'TexturesGenerated/HD/(?:(?:Banque01/)?[A-F0-9]{16}\.dds|Icons/(?:[1-9]|10)\.dds|live\.txt)|'
    r'system/(?:MFModelsG?\.u|dinput8\.dll)|system/plugins/Backgrounds/(?:index\.txt|'
    r'(?:pause|dossier|dossier-hover)\.dds|[0-9]+/(?:[1-4]|pause|preview)\.dds)')


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def delta(before, after):
    """XOR runs with zero extension for packages that change length."""
    size = max(len(before), len(after))
    diff = (int.from_bytes(before, 'little') ^ int.from_bytes(after, 'little')).to_bytes(size, 'little')
    start = 0
    for gap in re.finditer(rb'\x00{9,}', diff):
        if gap.start() > start:
            yield struct.pack('<II', start, gap.start() - start)
            yield diff[start:gap.start()]
        start = gap.end()
    if start < size:
        yield struct.pack('<II', start, size - start)
        yield diff[start:]


def configuration():
    data = (REPO / 'data' / INI).read_bytes()
    for field, value in dict(GraphicsProfile=5, TextureMax=4096, TexturePack=2,
                             MSAA=4, Shader=8, ProfileBackground=8, MaxFrameRate=240,
                             HudSize=60, SkipIntro=1, AllowCheats=0).items():
        data, n = re.subn(rb'(?m)^(' + field.encode() + rb' *= *)[0-9]+',
                          rb'\g<1>' + str(value).encode(), data)
        if n != 1:
            raise ValueError(field)
    return data


def finish(work, plugin):
    root = work / 'Complete'
    data = root / 'data'
    base = json.loads((HERE / 'stock.json').read_text())
    for name, expected in base.items():
        if digest(work / 'Original' / name) != expected:
            raise ValueError(f'Unsupported original: {name}')
    for name in (PLUGIN, INI, ART):
        if (data / name).resolve() != data / name:
            raise ValueError(name)
    shutil.copyfile(plugin, data / PLUGIN)
    (data / INI).write_bytes(configuration())
    files = {}
    for path in sorted(data.rglob('*')):
        if path.resolve() != path:
            raise ValueError(path)
        if path.is_dir():
            continue
        name = path.relative_to(data).as_posix()
        if not CONTENT.fullmatch(name) and name not in (PLUGIN, INI, ART):
            raise ValueError(name)
        files[name] = digest(path)
    patches = {}
    for i, name in enumerate(PATCHES):
        original = work / 'Original' / name
        final = work / 'Modified' / name
        path = root / f'patch-{i}.bin'
        path.write_bytes(b''.join(delta(original.read_bytes(), final.read_bytes())))
        patches[name] = dict(file=path.name, digest=digest(path), after=digest(final),
                             before_size=original.stat().st_size, after_size=final.stat().st_size)
    # Pin all non-build assets, including the loader and the targets of the patches.
    assets = {k: v for k, v in files.items() if k not in (INI, PLUGIN)}
    assets.update({n: p['after'] for n, p in patches.items()})
    pin = hashlib.sha256(json.dumps(assets, sort_keys=True).encode()).hexdigest()
    if pin != (HERE / 'content.sha256').read_text().strip():
        raise ValueError(f'Content differs from approved set: {pin}')
    version = (REPO / 'VERSION').read_text().strip()
    out = root / 'rc3.json'
    out.write_text(json.dumps(dict(version=version, base=base, files=files, patches=patches),
                              sort_keys=True, indent=2))
    print(digest(out))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('work', type=Path)
    parser.add_argument('plugin', type=Path)
    args = parser.parse_args()
    finish(args.work.resolve(), args.plugin.resolve())
