"""Reassemble the beach-only overlays from the local art workspace, without changing source assets."""
import argparse
import json
from pathlib import Path
import shutil
import struct
import subprocess

try:
    from strand_patch import digest  # run as a script from tools/
except ImportError:
    from tools.strand_patch import digest  # imported as tools.strand_export; single source in strand_patch.py

def inspect_dds(file):
    with file.open("rb") as stream:
        header = stream.read(128)
    h, w, _, _, levels = struct.unpack_from("<5I", header, 12)
    block = {b"DXT1":8, b"DXT3":16, b"DXT5":16}.get(header[84:88])
    if (header[:4] != b'DDS ' or not block or max(w,h)>4096 or min(w,h)<1
            or w & (w-1) or h & (h-1) or levels>max(w,h).bit_length()):
        raise ValueError(f"Bad DDS header in {file}")
    size = 128
    for level in range(max(levels,1)):
        size += max(1, w >> (level+2))*max(1,h >> (level+2))*block
    if file.stat().st_size != size:
        raise ValueError(f"Incomplete DDS chain in {file}")
    return [w,h,max(levels,1)]

def build(root, out):
    gallery = root / 'gallery'
    ui = json.loads((gallery/'build/ui.json').read_text())
    if sorted(x for x in ui if x.startswith('storyline')) != ['storyline1image1','storyline1image2']:
        raise ValueError("Unexpected story panels")
    names = (gallery/'Backgrounds/index.txt').read_text().splitlines()
    if names != ['Major Jones','Moonlit Harbor','Brighton Pier','Last Light','Radio Room','Clouds']:
        raise ValueError("Gallery IDs changed")
    hd = out/'TexturesGenerated/HD'
    hd.mkdir(parents=True, exist_ok=False)
    for src in (root/'test2/HD').glob('*.dds'):
        shutil.copyfile(src, hd/src.name)
    for key in [*ui.values(),'318AB160747C9E1F']:
        name = key+'.dds'
        shutil.copyfile(gallery/'stage'/name,hd/name)
    reference = {p.name:digest(p) for p in (gallery/'stage').glob('*.dds')}
    if len(reference)!=197 or reference != {p.name:digest(p) for p in hd.glob('*.dds')}:
        raise ValueError('Overlay reconstruction differs from gallery baseline')
    shutil.copyfile(gallery/'stage/live.txt',hd/'live.txt')
    shutil.copytree(gallery/'Backgrounds',out/'system/plugins/Backgrounds')
    subprocess.run(['bash',Path(__file__).with_name('costumes.sh'),hd,root/'final/art'],check=True)
    records = {}
    for file in sorted(out.rglob('*')):
        if file.is_file():
            records[file.relative_to(out).as_posix()] = [digest(file),inspect_dds(file) if file.suffix=='.dds' else None]
    if len(list(hd.glob('*.dds'))) != 201:
        raise ValueError('Missing costumes')
    (out/'inventory.json').write_text(json.dumps(records,indent=2))
    print(len(records),'verified files')

if __name__ == '__main__':
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument('workspace',type=Path)
    args.add_argument('output',type=Path)
    a = args.parse_args()
    build(a.workspace,a.output)
