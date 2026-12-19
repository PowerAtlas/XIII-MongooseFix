"""Bundle the December pilot delta with standalone x86-64 Linux and Windows installers."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile
from strand_patch import PLUGIN, ACTORS, digest


def installers(repo, dest):
    manifest = repo / 'tools/installer/Cargo.toml'
    target_dir = Path(os.environ.get('CARGO_TARGET_DIR', manifest.parent / 'target'))
    env = dict(os.environ, STRAND_PAYLOAD_SHA256=digest(dest / 'payload.json'))
    env.setdefault('CARGO_TARGET_X86_64_PC_WINDOWS_GNULLVM_LINKER', 'x86_64-w64-mingw32-clang')
    # Link libunwind statically. A stock Windows machine has no LLVM-MinGW DLLs.
    env['CARGO_TARGET_X86_64_PC_WINDOWS_GNULLVM_RUSTFLAGS'] = '-C target-feature=+crt-static -C link-arg=-static'
    notices = {}
    for target, name in [('x86_64-unknown-linux-musl', 'strand_patch'),
                         ('x86_64-pc-windows-gnullvm', 'strand_patch.exe')]:
        subprocess.run(['cargo', 'build', '--manifest-path', manifest, '--release', '--locked',
                        '--target-dir', target_dir, '--target', target], check=True, env=env)
        shutil.copy2(target_dir / target / 'release' / name, dest / name)
        yield name
        metadata = subprocess.check_output(
            ['cargo', 'metadata', '--format-version', '1', '--manifest-path', manifest,
             '--filter-platform', target, '--locked'], env=env)
        for crate in json.loads(metadata)['packages']:
            if not crate['source']:
                continue
            root = Path(crate['manifest_path']).parent
            notice = next((root / n for n in ('LICENSE-MIT', 'license-mit', 'LICENSE')
                           if (root / n).is_file()), None)
            label = f"{crate['name']} {crate['version']}"
            if not notice or 'MIT' not in crate['license']:
                raise ValueError(f"Review license for {label}")
            notices[label] = notice.read_text(encoding='utf-8')
    (dest / 'Installer-Licenses.txt').write_text(
        '\n'.join(f"{key}\n{body}\n" for key, body in sorted(notices.items())), encoding='utf-8')
    yield 'Installer-Licenses.txt'


def package(work, binary):
    dest = work / 'package'
    repo = Path(__file__).resolve().parents[1]
    files = {PLUGIN: binary, **{name: work / 'first' / name for name in ACTORS},
             'LICENSE': repo / 'LICENSE', 'README.md': repo / 'README.md'}
    for name, file in files.items():
        target = dest / name
        target.parent.mkdir(exist_ok=True, parents=True)
        shutil.copy2(file, target)
    hashes = {name: digest(dest / name) for name in [PLUGIN, *ACTORS]}
    (dest / 'payload.json').write_bytes(json.dumps(hashes, indent=2).encode())
    entries = [*files, 'payload.json', *installers(repo, dest)]
    archive = work / 'MongooseFix-Strand-U31.zip'
    # Do not publish a partial ZIP or a stale plugin if a concurrent build finishes.
    with tempfile.TemporaryDirectory(dir=work) as temp:
        partial = Path(temp) / archive.name
        with zipfile.ZipFile(partial, 'w', zipfile.ZIP_DEFLATED) as z:
            for name in entries:
                # Keep ZIP metadata stable and the Linux installer executable.
                entry = zipfile.ZipInfo(name)
                entry.create_system = 3
                entry.external_attr = (0o100755 if name == 'strand_patch' else 0o100644) << 16
                z.writestr(entry, (dest / name).read_bytes(), compress_type=zipfile.ZIP_DEFLATED)
        with zipfile.ZipFile(partial) as z:
            if z.testzip() or z.read(PLUGIN) != binary.read_bytes():
                raise ValueError("Bundle mismatch")
        partial.replace(archive)
    print(archive, digest(archive))


if __name__ == '__main__':
    package(*map(Path, sys.argv[1:]))
