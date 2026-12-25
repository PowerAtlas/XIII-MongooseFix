//! Offline companion patch. Local hashes identify supported game data, not account ownership.
mod files;
use anyhow::{Context, Result, bail, ensure};
use files::{checked, digest, verify};
use sha2::{Digest, Sha256};
use std::collections::{BTreeMap, BTreeSet};
use std::fs;
use std::io::Write;
use std::path::{Path, PathBuf};
use tempfile::{NamedTempFile, tempdir_in};

type Hashes = BTreeMap<String, String>;
const ACTOR: &str = "system/PC/xiiipersos.u";
const INI: &str = "system/plugins/XIIIMongooseFix.ini";
const LOADER: &str = "system/dinput8.dll";
const PLUGIN: &str = "system/plugins/XIIIMongooseFix.asi";
const USAGE: &str = "XIIIMongooseFix-Installer <Steam game directory> inspect|install|check|undo";

fn safe(name: &str) -> bool {
    !name.is_empty()
        && name.split('/').all(|c| {
            !matches!(c, "" | "." | "..")
                && c.bytes()
                    .all(|v| v.is_ascii_alphanumeric() || b"._-".contains(&v))
        })
}
fn allowed(name: &str) -> bool {
    if !safe(name) {
        return false;
    }
    if matches!(
        name,
        INI | LOADER
            | PLUGIN
            | "TexturesAI/HD/overlay.txt"
            | "system/plugins/SSH1-Barriers.bgra"
            | "system/MFModels.u"
            | "system/MFModelsG.u"
            | "system/plugins/Backgrounds/dossier.dds"
            | "system/plugins/Backgrounds/dossier-hover.dds"
            | "TexturesGenerated/HD/live.txt"
            | "system/plugins/Backgrounds/index.txt"
            | "system/plugins/Backgrounds/pause.dds"
    ) {
        return true;
    }
    if let Some(icon) = name.strip_prefix("TexturesGenerated/HD/Icons/") {
        return icon.strip_suffix(".dds").is_some_and(|id| {
            matches!(
                id,
                "1" | "2" | "3" | "4" | "5" | "6" | "7" | "8" | "9" | "10"
            )
        });
    }
    if let Some(t) = name.strip_prefix("system/plugins/Backgrounds/") {
        return t.split_once('/').is_some_and(|(n, f)| {
            n.bytes().all(|v| v.is_ascii_digit())
                && matches!(
                    f,
                    "1.dds" | "2.dds" | "3.dds" | "4.dds" | "preview.dds" | "pause.dds"
                )
        });
    }
    [
        "TexturesAI/HD/",
        "TexturesGenerated/HD/",
        "TexturesGenerated/HD/Banque01/",
    ]
    .iter()
    .any(|prefix| {
        name.strip_prefix(prefix)
            .and_then(|v| v.strip_suffix(".dds"))
            .is_some_and(|v| v.len() == 16 && v.bytes().all(|c| c.is_ascii_hexdigit()))
    })
}

fn apply_delta(data: &mut [u8], mut diff: &[u8]) -> Result<()> {
    let mut end = 0;
    while !diff.is_empty() {
        ensure!(diff.len() >= 8, "Truncated change header");
        let offset = u32::from_le_bytes(diff[..4].try_into()?) as usize;
        let n = u32::from_le_bytes(diff[4..8].try_into()?) as usize;
        diff = &diff[8..];
        ensure!(offset >= end && n != 0 && n <= diff.len(), "Invalid change");
        end = offset.checked_add(n).context("Offset overflow")?;
        for (x, y) in data
            .get_mut(offset..end)
            .context("Change outside model")?
            .iter_mut()
            .zip(diff)
        {
            *x ^= *y;
        }
        diff = &diff[n..];
    }
    Ok(())
}

#[cfg(target_os = "linux")]
fn stopped(game: &Path) -> Result<()> {
    for entry in fs::read_dir("/proc")?.flatten() {
        if !entry
            .file_name()
            .as_encoded_bytes()
            .iter()
            .all(u8::is_ascii_digit)
        {
            continue;
        }
        let dir = entry.path();
        let Ok(name) = fs::read_to_string(dir.join("comm")) else {
            continue;
        };
        if name.trim().eq_ignore_ascii_case("XIII.exe") {
            let cwd = fs::read_link(dir.join("cwd"));
            let cmd = fs::read(dir.join("cmdline")).unwrap_or_default();
            let cmd = String::from_utf8_lossy(&cmd).replace('\\', "/");
            ensure!(
                cwd.is_ok_and(|p| !p.starts_with(game))
                    && !cmd.contains(game.to_str().context("Game path encoding")?)
                    && cmd.to_ascii_lowercase().contains("/system/xiii.exe"),
                "Close XIII first"
            );
        }
    }
    Ok(())
}
#[cfg(windows)]
fn stopped(game: &Path) -> Result<()> {
    use std::os::windows::fs::OpenOptionsExt;
    fs::OpenOptions::new()
        .read(true)
        .write(true)
        .share_mode(0)
        .open(game.join("system/XIII.exe"))
        .context("Close XIII and check write access")?;
    Ok(())
}

fn changed_config(path: &Path) -> Result<Option<NamedTempFile>> {
    if !path.try_exists()? {
        return Ok(None);
    }
    let bytes = fs::read(path)?;
    let mut clean = Vec::new();
    for line in bytes.split_inclusive(|v| *v == b'\n') {
        if !line
            .trim_ascii()
            .eq_ignore_ascii_case(br"paths=..\texturesai\*.utx")
        {
            clean.extend(line);
        }
    }
    if clean == bytes {
        return Ok(None);
    }
    let mut temp = NamedTempFile::new_in(path.parent().unwrap())?;
    temp.write_all(&clean)?;
    temp.as_file()
        .set_permissions(path.metadata()?.permissions())?;
    Ok(Some(temp))
}

fn run(package: &Path, game: &Path, mode: &str) -> Result<()> {
    ensure!(
        !package.starts_with(game) && !game.starts_with(package),
        "Keep package and game separate"
    );
    let install = mode == "install";
    let undo = mode == "undo";
    ensure!(
        matches!(mode, "inspect" | "check" | "install" | "undo"),
        USAGE
    );
    let installed = undo || mode == "check";
    let pin =
        option_env!("XIII_RC3_SHA256").context("Build the installer with a pinned manifest")?;
    let raw = fs::read(checked(package, "rc3.json")?)?;
    ensure!(
        format!("{:x}", Sha256::digest(&raw)) == pin,
        "Wrong package manifest"
    );
    let root: serde_json::Value = serde_json::from_slice(&raw)?;
    let base: Hashes = serde_json::from_value(root["base"].clone())?;
    let files: Hashes = serde_json::from_value(root["files"].clone())?;
    // Legacy packages have a single character delta. Complete also patches
    // maps, meshes and a texture package without shipping stock archives.
    let mut patches = root["patches"].as_object().cloned().unwrap_or_default();
    if patches.is_empty() {
        patches.insert(
            ACTOR.into(),
            serde_json::json!({
                "after": root["after"], "digest": root["delta"], "file": "changes.bin"
            }),
        );
    }
    ensure!(
        patches.contains_key(ACTOR)
            && patches.keys().all(|n| {
                base.contains_key(n)
                    && matches!(
                        n.as_str(),
                        ACTOR
                            | "Maps/SSH101a.unr"
                            | "Maps/USA01.unr"
                            | "StaticMeshes/SSH1_Pack.usx"
                            | "StaticMeshes/StatiCamp.usx"
                            | "StaticMeshes/StaticAdmin.usx"
                            | "StaticMeshes/StaticExplosifs.usx"
                            | "TexturesPC/XIIICamp.utx"
                    )
            }),
        "Unsupported patch target"
    );
    ensure!(
        [
            "system/XIII.exe",
            "system/Engine.dll",
            "system/Core.dll",
            "system/xiii.u",
            "system/PC/xidinterf.u",
            ACTOR
        ]
        .iter()
        .all(|k| base.contains_key(*k))
            && base
                .keys()
                .filter(|n| n.starts_with("Maps/") && n.ends_with(".unr"))
                .count()
                == 34
            && base
                .keys()
                .filter(|n| n.starts_with("TexturesPC/") && n.ends_with(".utx"))
                .count()
                == 41,
        "Incomplete game requirements"
    );
    ensure!(
        files.keys().all(|n| allowed(n))
            && [LOADER, PLUGIN, INI].iter().all(|n| files.contains_key(*n)),
        "Invalid patch file list"
    );
    for (name, h) in &base {
        ensure!(safe(name), "Invalid base path");
        // Allow recovery if an unrelated level has been deleted since installation.
        if !undo || patches.contains_key(name) {
            verify(
                &checked(game, name)?,
                if installed && patches.contains_key(name) {
                    patches[name]["after"].as_str().context("Missing digest")?
                } else {
                    h
                },
            )?;
        }
    }
    // A stable stock file anchors the OS lock across replacement of the actor.
    // Releasing the handle also releases the lock after an interrupted process.
    let _guard = if install || undo {
        let handle = fs::File::open(checked(game, "system/Core.dll")?)?;
        handle
            .try_lock()
            .context("Cannot lock game. Check for another installer")?;
        Some(handle)
    } else {
        None
    };
    let mut replacements = Vec::new();
    for (name, spec) in &patches {
        let path = checked(game, name)?;
        let after = spec["after"].as_str().context("Missing target digest")?;
        let file = spec["file"].as_str().context("Missing patch file")?;
        ensure!(safe(file), "Invalid patch path");
        let patch = checked(package, file)?;
        verify(
            &patch,
            spec["digest"].as_str().context("Missing delta digest")?,
        )?;
        let mut data = fs::read(&path)?;
        let length = spec[if installed {
            "before_size"
        } else {
            "after_size"
        }]
        .as_u64()
        .unwrap_or(data.len() as u64);
        ensure!(length <= 128 * 1024 * 1024, "Bad output length");
        data.resize(data.len().max(length as usize), 0);
        apply_delta(&mut data, &fs::read(patch)?)?;
        data.truncate(length as usize);
        let target = if installed { &base[name] } else { after };
        ensure!(
            format!("{:x}", Sha256::digest(&data)) == target,
            "Wrong patch for {name}"
        );
        if install || undo {
            replacements.push((
                name,
                path,
                data,
                target,
                if undo { after } else { &base[name] },
            ));
        }
    }
    if install || undo {
        stopped(game)?;
    }
    if install || mode == "inspect" {
        for n in [
            "TexturesAI",
            "TexturesGenerated",
            "system/plugins/Backgrounds",
            LOADER,
            "system/plugins/XIIISteamDeckFix.asi",
        ] {
            ensure!(!checked(game, n)?.try_exists()?, "Existing mod: {n}");
        }
    }
    for (name, h) in &files {
        let dest = checked(game, name)?;
        if !installed {
            ensure!(!dest.try_exists()?, "Existing file: {name}");
        }
        if installed {
            if name != INI {
                verify(&dest, h)?;
            } else {
                ensure!(dest.is_file(), "Missing configuration");
            }
        } else if !install {
            verify(&checked(package, &format!("data/{name}"))?, h)?;
        }
    }
    if !install && !undo {
        return Ok(());
    }
    let scratch = tempdir_in(game)?;
    let mut steps = Vec::new();
    for (name, path, data, target, _) in &replacements {
        let tmp = scratch.path().join("patched").join(name);
        let original = scratch.path().join("original").join(name);
        fs::create_dir_all(tmp.parent().unwrap())?;
        fs::create_dir_all(original.parent().unwrap())?;
        fs::write(&tmp, data)?;
        fs::set_permissions(&tmp, path.metadata()?.permissions())?;
        verify(&tmp, target)?;
        steps.push((path.clone(), original));
        steps.push((tmp, path.clone()));
    }
    let mut dirs = BTreeSet::new();
    let mut modified_ini = false;
    for (name, h) in &files {
        let dest = game.join(name);
        let holding = scratch.path().join(name);
        fs::create_dir_all(holding.parent().unwrap())?;
        if install {
            let source = checked(package, &format!("data/{name}"))?;
            fs::copy(source, &holding)?;
            verify(&holding, h)?;
        } else if name == INI {
            modified_ini = digest(&dest)? != *h;
        }
        for dir in dest.parent().unwrap().ancestors() {
            if dir == game || dir == game.join("system") {
                break;
            }
            if undo || !dir.try_exists()? {
                dirs.insert(dir.to_owned());
            }
        }
        steps.push(if undo {
            (dest, holding)
        } else {
            (holding, dest)
        });
    }
    let loader = game.join(LOADER);
    steps.sort_by_key(|(from, to)| if undo { from != &loader } else { to == &loader });
    let mut configs = Vec::new();
    // Independent overlays do not install UTX paths. Preserve existing settings.
    if undo && !files.contains_key("TexturesAI/HD/overlay.txt") {
        for n in ["system/XIII.ini", "system/Default.ini"] {
            let p = checked(game, n)?;
            if let Some(tmp) = changed_config(&p)? {
                steps.push((p.clone(), scratch.path().join(n)));
                steps.push((tmp.path().to_owned(), p));
                configs.push(tmp);
            }
        }
    }
    stopped(game)?;
    for (_, path, _, _, expected) in &replacements {
        verify(path, expected)?;
    }
    if modified_ini {
        let mut backup = tempfile::Builder::new()
            .prefix("Mongoose-")
            .suffix(".ini.bak")
            .tempfile_in(game)?;
        backup.write_all(&fs::read(game.join(INI))?)?;
        let (_, path) = backup.keep()?;
        println!("Settings backup {}", path.display());
    }
    let mut completed = 0;
    let result = (|| -> Result<()> {
        if install {
            for dir in &dirs {
                fs::create_dir(dir)?;
            }
        }
        for (from, to) in &steps {
            ensure!(!to.try_exists()?, "Conflict: {}", to.display());
            fs::rename(from, to).with_context(|| from.display().to_string())?;
            completed += 1;
        }
        for (_, path, _, target, _) in &replacements {
            verify(path, target)?;
        }
        Ok(())
    })();
    if result.is_err() {
        for (from, to) in steps[..completed].iter().rev() {
            if from.exists() || fs::rename(to, from).is_err() {
                bail!("Recovery required. Retained {}", scratch.keep().display());
            }
        }
    }
    if undo == result.is_ok() {
        for dir in dirs.iter().rev() {
            let _ = fs::remove_dir(dir);
        }
    }
    result
}

fn main() -> Result<()> {
    let args: Vec<_> = std::env::args_os().collect();
    ensure!(args.len() == 3, USAGE);
    let game = PathBuf::from(&args[1]).canonicalize()?;
    let mode = args[2].to_str().context(USAGE)?;
    let package = std::env::current_exe()?.canonicalize()?;
    run(package.parent().context(USAGE)?, &game, mode)?;
    println!("{mode} OK");
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn allowlist() {
        for p in [
            "system/XIII.exe",
            "system/Engine.dll",
            "system/PC/xiiipersos.u",
            "Maps/Plage00.unr",
            "TexturesPC/XIIIPlage.utx",
            "../system/dinput8.dll",
            "system/plugins/../XIII.exe",
            "system/plugins/Backgrounds/2/evil.exe",
            "system/MFModelsBackup.u",
            "TexturesGenerated/HD/Banque01/ABCDEFGHIJKLMNOZ.dds",
            "TexturesGenerated/HD/Maps/0123456789ABCDEF.dds",
            "TexturesGenerated/HD/Icons/0.dds",
            "TexturesGenerated/HD/Icons/11.dds",
            "TexturesGenerated/HD/Icons/1.exe",
            "TexturesAI/HD/../../game.dds",
            "C:/system/dinput8.dll",
            "system/plugins/Backgrounds/1/1.dds:bad",
        ] {
            assert!(!allowed(p), "{p}");
        }
        for p in [
            PLUGIN,
            LOADER,
            INI,
            "TexturesGenerated/HD/Icons/10.dds",
            "TexturesGenerated/HD/0123456789ABCDEF.dds",
            "system/plugins/Backgrounds/2/preview.dds",
            "system/plugins/Backgrounds/18/pause.dds",
            "system/plugins/Backgrounds/dossier.dds",
            "system/plugins/Backgrounds/dossier-hover.dds",
            "system/MFModels.u",
            "system/MFModelsG.u",
            "TexturesAI/HD/overlay.txt",
            "TexturesGenerated/HD/Banque01/0123456789ABCDEF.dds",
        ] {
            assert!(allowed(p));
        }
    }
    #[test]
    fn reversible() {
        let mut bytes = [1, 2, 3];
        let diff = [1, 0, 0, 0, 2, 0, 0, 0, 5, 4];
        apply_delta(&mut bytes, &diff).unwrap();
        assert_eq!(bytes, [1, 7, 7]);
        apply_delta(&mut bytes, &diff).unwrap();
        assert_eq!(bytes, [1, 2, 3]);
        for invalid in [
            &diff[..1],
            &diff[..9],
            &[3, 0, 0, 0, 1, 0, 0, 0, 1][..],
            &[diff, diff].concat()[..],
        ] {
            assert!(apply_delta(&mut bytes, invalid).is_err());
        }
    }
}
