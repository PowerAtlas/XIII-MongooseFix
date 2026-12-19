//! Installer for the December Steam gallery pilot. Keep the Python backup format
//! so either implementation can undo an installation of the same payload.
use anyhow::{Context, Result, bail, ensure};
use sha2::{Digest, Sha256};
use std::collections::BTreeMap;
use std::fs::{self, File};
use std::io::{self, Write};
use std::path::{Path, PathBuf};
use tempfile::NamedTempFile;

const BASE: [(&str, &str); 3] = [
    (
        "system/XIII.exe",
        "b03fc295654f7cdd4e2b119fd929df2e3f8ba1e299013647b73a45697903a7d8",
    ),
    (
        "system/Engine.dll",
        "92839b5036c001b267f29654930facabdeaf3ae3ebb15ac531d5c3dd0757312c",
    ),
    (
        "system/PC/xiiipersos.u",
        "cc55ab995bdbe8f06ed4e6731b41a986c6a802d4a8b0c783b43bc38b3ba00ae3",
    ),
];
const OLD: &str = "506fbe74f7ebd5e1b84141d840c54367a28ad72f92d5a61dd13f20c3f121a456";
const PAYLOAD: [&str; 5] = [
    "system/plugins/XIIIMongooseFix.asi",
    "TexturesGenerated/HD/148831219FC2794F.dds",
    "TexturesGenerated/HD/DF95902836468A5B.dds",
    "TexturesGenerated/HD/80F69F0FA31A2EAB.dds",
    "TexturesGenerated/HD/E1F1A6B1BF08E042.dds",
];
const BACKUP: &str = ".mongoose-strand-u31";
const ORIGINAL: &str = "original.bin";
const RECEIPT: &str = "installed.json";
type Hashes = BTreeMap<String, String>;

mod files;
use files::{checked, digest, verify};

fn manifest(package: &Path) -> Result<Hashes> {
    let bytes = fs::read(checked(package, "payload.json")?)?;
    // build_strand.py pins the exact manifest to both shipped binaries.
    if let Some(expected) = option_env!("STRAND_PAYLOAD_SHA256") {
        ensure!(
            format!("{:x}", Sha256::digest(&bytes)) == expected,
            "Wrong payload.json for this installer"
        );
    }
    let hashes: Hashes = serde_json::from_slice(&bytes)?;
    ensure!(
        hashes.len() == PAYLOAD.len()
            && PAYLOAD.iter().all(|&key| hashes
                .get(key)
                .is_some_and(|s| s.len() == 64 && s.bytes().all(|c| c.is_ascii_hexdigit()))),
        "Incomplete package"
    );
    Ok(hashes)
}

// Stage and rehash on the destination volume before publishing the new file.
// Only the plugin replaces an existing file. Never overwrite an existing DDS.
fn copy_verified(src: &Path, dest: &Path, expected: &str, overwrite: bool) -> Result<()> {
    let mut temp = NamedTempFile::new_in(dest.parent().context("Missing parent")?)?;
    let mut source = File::open(src)?;
    io::copy(&mut source, &mut temp)?;
    let file = temp.as_file();
    #[cfg(unix)]
    file.set_permissions(source.metadata()?.permissions())?;
    file.set_modified(source.metadata()?.modified()?)?;
    file.sync_all()?;
    verify(temp.path(), expected)?;
    if overwrite {
        temp.persist(dest)?;
    } else {
        temp.persist_noclobber(dest)?;
    }
    Ok(())
}

fn install(game: &Path, package: &Path, hashes: &Hashes, actors: bool) -> Result<()> {
    for (name, sha) in BASE {
        verify(&checked(game, name)?, sha)?;
    }
    let plugin = checked(game, PAYLOAD[0])?;
    verify(&plugin, OLD)?;
    let files = if actors { &PAYLOAD[..] } else { &PAYLOAD[..1] };
    for &name in files {
        verify(&checked(package, name)?, &hashes[name])?;
        if name != PAYLOAD[0] {
            ensure!(
                !checked(game, name)?.try_exists()?,
                "Existing texture: {name}"
            );
        }
    }

    commit(game, package, hashes, files, OLD)
}

// Only called after preflight. Pass the original hash to verify the copy
// again at the actual commit point, including in the failed-write tests.
fn commit(
    game: &Path,
    package: &Path,
    hashes: &Hashes,
    files: &[&str],
    original: &str,
) -> Result<()> {
    let plugin = checked(game, PAYLOAD[0])?;
    let backup = checked(game, BACKUP)?;
    fs::create_dir(&backup).context("Cannot create backup. Already installed?")?;
    let saved = backup.join(ORIGINAL);
    let receipt = backup.join(RECEIPT);
    let mut created = Vec::new();
    let result = (|| -> Result<()> {
        copy_verified(&plugin, &saved, original, false)?;
        let mut record = File::create_new(&receipt)?;
        record.write_all(&serde_json::to_vec(files)?)?;
        record.sync_all()?;
        for &name in &files[1..] {
            let path = checked(game, name)?;
            copy_verified(&checked(package, name)?, &path, &hashes[name], false)
                .with_context(|| format!("Installing {name}"))?;
            created.push(name);
        }
        // Commit point. No fallible work after the atomic plugin swap.
        verify(&checked(game, PAYLOAD[0])?, original)?;
        copy_verified(
            &checked(package, PAYLOAD[0])?,
            &plugin,
            &hashes[PAYLOAD[0]],
            true,
        )
    })();

    if let Err(error) = result {
        let rollback = (|| -> Result<()> {
            for name in created {
                let path = checked(game, name)?;
                verify(&path, &hashes[name])?;
                fs::remove_file(path)?;
            }
            if receipt.try_exists()? {
                fs::remove_file(receipt)?;
            }
            if saved.try_exists()? {
                fs::remove_file(saved)?;
            }
            fs::remove_dir(&backup)?;
            Ok(())
        })();
        if let Err(failure) = rollback {
            bail!(
                "{error:#}. Incomplete rollback in {}: {failure:#}",
                backup.display()
            );
        }
        return Err(error);
    }
    Ok(())
}

fn undo(game: &Path, hashes: &Hashes) -> Result<()> {
    let backup = checked(game, BACKUP)?;
    let saved = checked(&backup, ORIGINAL)?;
    let receipt = checked(&backup, RECEIPT)?;
    verify(&saved, OLD)?;
    let files: Vec<String> = serde_json::from_slice(&fs::read(&receipt)?)?;
    ensure!(
        files == PAYLOAD[..1] || files == PAYLOAD,
        "Invalid backup manifest"
    );
    ensure!(
        fs::read_dir(&backup)?.count() == 2,
        "Unexpected files in backup"
    );

    // A Steam update may have replaced base files or removed some payload.
    // Preflight everything before modifying the first file. A retry is safe
    // even after an interrupted restoration of the plugin or costume sheets.
    let mut textures = Vec::new();
    for &name in &PAYLOAD[..files.len()] {
        let path = checked(game, name)?;
        if path.try_exists()? {
            let actual = digest(&path)?;
            ensure!(
                actual == hashes[name] || (name == PAYLOAD[0] && actual == OLD),
                "Refusing to overwrite modified file: {name}"
            );
            if name != PAYLOAD[0] {
                textures.push(path);
            }
        }
    }
    copy_verified(&saved, &checked(game, PAYLOAD[0])?, OLD, true)?;
    for path in textures {
        fs::remove_file(path)?;
    }
    fs::remove_file(receipt)?;
    fs::remove_file(saved)?;
    fs::remove_dir(backup)?;
    Ok(())
}

const USAGE: &str = "Usage: strand_patch <XIII game directory> [--actors | --undo]\n\
    Install over the December Steam gallery pilot. Close XIII first.\n\
    --actors   Include four experimental costume sheets\n\
    --undo     Restore the original plugin and remove installed costumes";

fn run() -> Result<()> {
    let mut dir = None;
    let (mut actors, mut restore) = (false, false);
    for arg in std::env::args_os().skip(1) {
        match arg.to_str() {
            Some("-h" | "--help") => {
                println!("{USAGE}");
                return Ok(());
            }
            Some("--actors") if !restore => actors = true,
            Some("--undo") if !actors => restore = true,
            Some(s) if s.starts_with('-') => bail!("{USAGE}"),
            _ if dir.is_none() => dir = Some(PathBuf::from(arg)),
            _ => bail!("{USAGE}"),
        }
    }
    let game = dir
        .context(USAGE)?
        .canonicalize()
        .context("Cannot open game directory")?;
    let exe = std::env::current_exe()?;
    let package = exe.parent().context("Missing package directory")?;
    for name in PAYLOAD.into_iter().chain(BASE.map(|(name, _)| name)) {
        checked(&game, name)?;
    }
    let hashes = manifest(package)?;
    if restore {
        undo(&game, &hashes)?;
        println!("Restored");
    } else {
        install(&game, package, &hashes, actors)?;
        println!("Installed");
    }
    Ok(())
}

fn main() {
    if let Err(error) = run() {
        eprintln!("strand_patch: {error:#}");
        std::process::exit(2);
    }
}

#[test]
fn failed_write_rolls_back_without_removing_a_foreign_file() -> Result<()> {
    let fixture = tempfile::tempdir()?;
    let game = fixture.path().join("game");
    let package = fixture.path().join("package");
    let mut hashes = Hashes::new();
    for name in PAYLOAD {
        for root in [&game, &package] {
            fs::create_dir_all(root.join(name).parent().unwrap())?;
        }
        let source = package.join(name);
        fs::write(&source, name)?;
        hashes.insert(name.into(), digest(&source)?);
    }
    let plugin = game.join(PAYLOAD[0]);
    fs::write(&plugin, b"old")?;
    let original = digest(&plugin)?;
    // A user file appearing after preflight forces the third persist to fail.
    let conflict = game.join(PAYLOAD[3]);
    fs::write(&conflict, b"foreign")?;
    let error = commit(&game, &package, &hashes, &PAYLOAD, &original).unwrap_err();
    assert!(error.to_string().contains(PAYLOAD[3]));
    assert_eq!(fs::read(&conflict)?, b"foreign");
    assert_eq!(fs::read(&plugin)?, b"old");
    assert!(!game.join(BACKUP).exists());
    for name in PAYLOAD[1..].iter().filter(|&&n| n != PAYLOAD[3]) {
        assert!(!game.join(name).exists());
    }
    Ok(())
}
