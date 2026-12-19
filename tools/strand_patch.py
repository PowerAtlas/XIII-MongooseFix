"""Install or undo the incremental patch over the December Steam beach pilot."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import tempfile

PLUGIN = 'system/plugins/XIIIMongooseFix.asi'
ACTORS = ['TexturesGenerated/HD/'+k+'.dds' for k in (
    '148831219FC2794F','DF95902836468A5B','80F69F0FA31A2EAB','E1F1A6B1BF08E042')]
BASE = {
    'system/XIII.exe':'b03fc295654f7cdd4e2b119fd929df2e3f8ba1e299013647b73a45697903a7d8',
    'system/Engine.dll':'92839b5036c001b267f29654930facabdeaf3ae3ebb15ac531d5c3dd0757312c',
    'system/PC/xiiipersos.u':'cc55ab995bdbe8f06ed4e6731b41a986c6a802d4a8b0c783b43bc38b3ba00ae3',
}
OLD = '506fbe74f7ebd5e1b84141d840c54367a28ad72f92d5a61dd13f20c3f121a456'

def digest(file):
    with file.open('rb') as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()

def verify(path, expected):
    if not path.is_file() or digest(path)!=expected:
        raise ValueError(f'Unexpected file version or missing file at {path}')

def replace(src, dest):
    with tempfile.NamedTemporaryFile(dir=dest.parent, delete=False) as stream:
        temp = Path(stream.name)
    try:
        shutil.copy2(src, temp)
        os.replace(temp,dest)
    finally:
        temp.unlink(missing_ok=True)

def apply(game, package, undo=False, actors=False):
    game = game.resolve(strict=True)
    backup = game/'.mongoose-strand-u31'
    for name in [*BASE,PLUGIN,*ACTORS,'.mongoose-strand-u31']:
        if (game/name).resolve() != game/name:
            raise ValueError(f'Linked path refused for {name}')
    # Restoration checks only the payload, so a Steam update cannot strand a backup.
    if not undo:
        for name, sha in BASE.items():
            verify(game/name,sha)
    hashes=json.loads((package/'payload.json').read_text())
    if set(hashes) != {PLUGIN,*ACTORS}:
        raise ValueError("Incomplete package")
    saved=backup/'original.bin'
    if undo:
        if saved.is_symlink() or (backup/'installed.json').is_symlink():
            raise ValueError("Linked backup files refused")
        verify(saved,OLD)
        files=json.loads((backup/'installed.json').read_text())
        if files not in ([PLUGIN],[PLUGIN,*ACTORS]):
            raise ValueError("Invalid backup manifest")
        for name in files:
            dest=game/name
            if not dest.exists() or (name==PLUGIN and digest(dest)==OLD):
                continue
            verify(dest,hashes[name])
        replace(saved,game/PLUGIN)
        for name in files[1:]:
            (game/name).unlink(missing_ok=True)
        (backup/'installed.json').unlink()
        saved.unlink()
        backup.rmdir()
        return
    verify(game/PLUGIN,OLD)
    files=[PLUGIN,*ACTORS] if actors else [PLUGIN]
    for name in files:
        verify(package/name,hashes[name])
        if name!=PLUGIN and (game/name).exists():
            raise ValueError(f'Existing texture at {name}')
    backup.mkdir()
    try:
        shutil.copy2(game/PLUGIN,saved)
        verify(saved,OLD)
        (backup/'installed.json').write_text(json.dumps(files))
    except BaseException:
        saved.unlink(missing_ok=True)
        (backup/'installed.json').unlink(missing_ok=True)
        backup.rmdir()
        raise
    try:
        for name in files[1:]:
            replace(package/name,game/name)
        replace(package/PLUGIN,game/PLUGIN)
    except BaseException:
        apply(game,package,undo=True)
        raise

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game',type=Path)
    opt=parser.add_mutually_exclusive_group()
    opt.add_argument('--undo',action='store_true')
    opt.add_argument('--actors',action='store_true',help='Include four experimental costume sheets')
    args=parser.parse_args()
    try:
        apply(args.game,Path(__file__).resolve().parent,args.undo,args.actors)
    except (OSError,ValueError) as error:
        parser.error(str(error))
    print('Restored' if args.undo else 'Installed')
