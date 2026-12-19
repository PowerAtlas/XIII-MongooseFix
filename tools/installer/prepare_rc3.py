"""Prepare the private RC3 patch payload from an audited preview and stock Steam data."""
from pathlib import Path
import argparse, csv, hashlib, json, re, shutil, struct, zlib


def sha(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def allowed(name):
    return re.fullmatch(
        r'(?:Textures(?:Generated|AI)/HD/[A-F0-9]{16}\.dds|TexturesGenerated/HD/live\.txt|'
        r'TexturesGenerated/HD/Icons/(?:[1-9]|10)\.dds|'
        r'system/dinput8\.dll|system/plugins/(?:XIIIMongooseFix\.(?:asi|ini)|'
        r'Backgrounds/(?:index\.txt|pause\.dds|[0-9]+/(?:[1-4]|preview)\.dds)))', name)


def prepare(src, game, levels, plugin, dest):
    m = json.loads((src/'manifest.json').read_text())
    actor = 'system/PC/xiiipersos.u'
    base = m['base']
    if set(base) != {actor, 'system/XIII.exe', 'system/Engine.dll'}:
        raise ValueError('Wrong Steam baseline')
    for key, digest in base.items():
        if sha(game/key) != digest:
            raise ValueError(key)
    maps = {r['Map'] for r in csv.DictReader(levels.open(), delimiter=';')}
    if len(maps) != 34 or not all(re.fullmatch('[a-zA-Z0-9]+', n) for n in maps):
        raise ValueError('Expected the 34 campaign levels')
    paths = ['system/Core.dll', 'system/xiii.u', 'system/PC/xidinterf.u']
    paths.extend('Maps/'+n+'.unr' for n in sorted(maps))
    textures = sorted((game/'TexturesPC').glob('*.utx'))
    if len(textures) != 41:
        raise ValueError('Wrong Steam texture set')
    paths.extend('TexturesPC/'+p.name for p in textures)
    base.update({name:sha(game/name) for name in paths})
    delta = src/'model.delta'
    if sha(delta) != m['delta']:
        raise ValueError('Wrong actor delta')
    # The installer only needs offsets and nonzero XOR bytes. Never ship a base package.
    diff = zlib.decompress(delta.read_bytes())
    original = (game/actor).read_bytes()
    if hashlib.sha256(bytes(x^y for x,y in zip(original,diff,strict=True))).hexdigest()!=m['after']:
        raise ValueError('Incompatible actor delta')
    sparse = b''.join(struct.pack('<II',r.start(),len(r[0]))+r[0] for r in re.finditer(rb'[^\x00]+',diff))
    if not 0 < len(sparse) < len(original)//4:
        raise ValueError('Expected a sparse change')
    if not all(allowed(k) for k in m['files']):
        raise ValueError('Unexpected payload path')
    dest.mkdir(parents=True,exist_ok=False)
    (dest/'changes.bin').write_bytes(sparse)
    m['delta'] = sha(dest/'changes.bin')
    for k,h in m['files'].items():
        p = src/'data'/k
        if p.resolve()!=p.absolute() or sha(p)!=h:
            raise ValueError(k)
        if k=='system/plugins/XIIIMongooseFix.asi':
            p=plugin
            m['files'][k]=sha(p)
        out=dest/'data'/k
        out.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(p,out)
    for name in ['LICENSE-Loader.txt','LICENSE-Mongoose.txt']:
        shutil.copyfile(src/name,dest/name)
    manifest=dest/'rc3.json'
    manifest.write_text(json.dumps(m,sort_keys=True,indent=2))
    print(sha(manifest))


if __name__ == '__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ('preview','stock','levels','plugin','output'):
        parser.add_argument(key,type=Path)
    prepare(*(p.resolve() for p in vars(parser.parse_args()).values()))
