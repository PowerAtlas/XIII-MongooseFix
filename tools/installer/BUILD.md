# Incremental Steam pilot installers

Build on Linux with Python 3.11+, Rust 1.90, Cargo, the targets
`x86_64-unknown-linux-musl` and `x86_64-pc-windows-gnullvm`, and LLVM-MinGW
(`x86_64-w64-mingw32-clang` on PATH). Keep the test directory outside the
game. Prepare the overlays at `$work/first` using `tools/strand_export.py`.

```sh
python3 tools/build_strand.py "$work" "$asi"
```

This compiles two console installers and pins the same payload.json digest
to both. Distribute the resulting ZIP as a unit. A plain development
`cargo build` without STRAND_PAYLOAD_SHA256 only checks the on-disk manifest.
The binaries accept the same gallery pilot and backup format as
tools/strand_patch.py. The installed plugin must match the original gallery
build. This ZIP does not include subsequent local menu and model updates.

## Rehearsal

Use a separate Wine prefix with a Z: drive pointing to the Unix root. The
fixture must contain the three base files and original gallery plugin. The
rehearsal reads these four files into temporary directories and creates its
own configuration and save sentinels. It also checks compatibility with
backups made by the Python installer in both directions.

```sh
export WINEPREFIX="$work/wine"
export CARGO_TARGET_X86_64_PC_WINDOWS_GNULLVM_LINKER=x86_64-w64-mingw32-clang
export CARGO_TARGET_X86_64_PC_WINDOWS_GNULLVM_RUNNER=wine
export CARGO_TARGET_X86_64_PC_WINDOWS_GNULLVM_RUSTFLAGS='-C target-feature=+crt-static -C link-arg=-static'
cargo test --locked --manifest-path tools/installer/Cargo.toml --target x86_64-unknown-linux-musl
cargo test --locked --manifest-path tools/installer/Cargo.toml --target x86_64-pc-windows-gnullvm
python3 tools/installer/rehearse.py "$fixture" "$work/MongooseFix-Strand-U31.zip"
```

On Linux, use the native installer even when playing through Proton. Wine
does not expose every Unix file symlink as a Windows reparse point. Both
installers reject linked directories reported by the host. Keep XIII closed
and do not modify the installation while either command is running.

## RC3 offline installer (development)

Use an unmodified, licensed Steam installation of XIII – Classic for the
baseline. Keep the staging area and output outside the game and repository.
The installer needs the original executable, engine, packages and campaign
maps. SHA-256 identifies a supported build. It cannot verify a Steam account
or prove a purchase. Never distribute the stock directory or staging input.

From tools/installer, set preview to the audited staging directory with
manifest.json, model.delta, license notices and data. Set stock to the clean
game root, levels to the semicolon-delimited CSV with 34 distinct Map values,
plugin to the Win32 ASI and output to a new absolute directory. Use the same
Rust and LLVM-MinGW toolchain as above. Python is only needed during preparation.

```bash
set -eu
pin=$(python3 prepare_rc3.py "$preview" "$stock" "$levels" "$plugin" "$output")
export XIII_RC3_SHA256="$pin"
export CARGO_TARGET_DIR="$PWD/target"
export CARGO_TARGET_X86_64_PC_WINDOWS_GNULLVM_LINKER=x86_64-w64-mingw32-clang
export CARGO_TARGET_X86_64_PC_WINDOWS_GNULLVM_RUSTFLAGS='-C target-feature=+crt-static -C link-arg=-static'
cargo build --locked --release --bin rc3 --target x86_64-unknown-linux-musl
cargo build --locked --release --bin rc3 --target x86_64-pc-windows-gnullvm
cp target/x86_64-unknown-linux-musl/release/rc3 "$output/"
cp target/x86_64-pc-windows-gnullvm/release/rc3.exe "$output/"
```

Rebuild both installers whenever the manifest changes. Keep the binaries,
rc3.json, changes.bin, both license files and data together. The compiled
manifest digest detects mismatches. It does not sign the installer itself.

Close the game. On a clean disposable copy run `./rc3 "$game" inspect` to
verify the input, then `install`, `check` and `undo` with the same game path.
On Windows use rc3.exe. The install step additionally rejects conflicting mods.
Retain the matching installer for undo. Changes to the plugin INI are backed
up during removal. Keep a separate backup before testing and never interrupt
installation. Rollback handles normal I/O errors, not a power failure.

## Complete v2.3.17 · VierH

Use this procedure for the current release. The RC3 and Strand procedures above describe historical packages only. Keep the private work directory outside the clone. The public source can build the runtime and installers. It does not contain game files, artwork or the private staging tree.

- Put the clean Steam inputs listed in stock.json under `$work/Original`. Keep the eight approved modified files listed in complete.py under `$work/Modified` with the same relative paths.
- Under `$work/Complete/data`, stage the two HD directories, both MFModels packages, the x86 loader, the Backgrounds directory and `system/plugins/SSH1-Barriers.bgra` (four consecutive 768 × 576 BGRA frames). Use the audited assets. content.sha256 pins their combined names and hashes and the eight modified outputs. The packer rejects extra files. Never copy a player's system or profile directory.
- Build the Win32 plugin as described in README. Supply its path as the second argument. The script generates the release INI from the tracked template and builds both installers with the same manifest pin. Start with only data in Complete. Use a fresh release directory for each build.

```bash
tools/installer/build-complete.sh "$work" "$asi"
python3 tools/installer/pack.py "$work"
(cd "$work/public" && sha256sum -c SHA256SUMS)
```

Before packing, rehearse inspect, install, check and undo on disposable clean copies with both installers. Verify patched targets, restoration of originals and save preservation. Test the split archive before distribution. The release assets are all parts and SHA256SUMS from public. Attach them to the draft for the matching tag with the plugin-only ZIP from CI. Never push staging, extracted packages or local backups to Git.
