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
    let after = root["after"].as_str().context("No actor digest")?;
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
        if !undo || name == ACTOR {
            verify(
                &checked(game, name)?,
                if name == ACTOR && installed { after } else { h },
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
    let actor = checked(game, ACTOR)?;
    let mut data = fs::read(&actor)?;
    let patch = checked(package, "changes.bin")?;
    verify(
        &patch,
        root["delta"].as_str().context("Missing delta digest")?,
    )?;
    apply_delta(&mut data, &fs::read(patch)?)?;
    let target = if installed { &base[ACTOR] } else { after };
    ensure!(
        format!("{:x}", Sha256::digest(&data)) == target,
        "Wrong model patch"
    );
    if install || undo {
        stopped(game)?;
    }
    if install {
        for n in [
            "TexturesAI",
            "TexturesGenerated",
            "system/plugins/Backgrounds",
            LOADER,
        ] {
            ensure!(!checked(game, n)?.try_exists()?, "Existing mod: {n}");
        }
    }
    for (name, h) in &files {
        let dest = checked(game, name)?;
        if install {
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
    let mut model = NamedTempFile::new_in(actor.parent().unwrap())?;
    model.write_all(&data)?;
    model
        .as_file()
        .set_permissions(actor.metadata()?.permissions())?;
    model.as_file().sync_all()?;
    verify(model.path(), target)?;
    let mut steps = Vec::new();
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
    verify(&actor, if undo { after } else { &base[ACTOR] })?;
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
        model.persist(&actor)?;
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
