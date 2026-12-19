use anyhow::{Context, Result, ensure};
use sha2::{Digest, Sha256};
use std::fs::File;
use std::io;
use std::path::{Path, PathBuf};

// Callers supply constants or validated names from a pinned manifest.
// symlink_metadata also sees dangling links. Reject Windows junctions as well.
pub fn checked(root: &Path, name: &str) -> Result<PathBuf> {
    let mut path = root.to_path_buf();
    for part in name.split('/') {
        path.push(part);
        match path.symlink_metadata() {
            Ok(meta) => {
                #[cfg(windows)]
                let linked = {
                    use std::os::windows::ffi::OsStrExt;
                    use std::os::windows::fs::MetadataExt;
                    use windows_sys::Win32::Storage::FileSystem::{
                        FILE_ATTRIBUTE_REPARSE_POINT, GetFileAttributesW, INVALID_FILE_ATTRIBUTES,
                    };
                    // Wine can hide a linked directory on a handle query but
                    // report its reparse bit when asked directly by name.
                    let wide: Vec<_> = path.as_os_str().encode_wide().chain([0]).collect();
                    // SAFETY: wide is NUL terminated and remains alive for this call.
                    let attrs = unsafe { GetFileAttributesW(wide.as_ptr()) };
                    if attrs == INVALID_FILE_ATTRIBUTES {
                        return Err(io::Error::last_os_error()).context("Reading file attributes");
                    }
                    (attrs | meta.file_attributes()) & FILE_ATTRIBUTE_REPARSE_POINT != 0
                };
                #[cfg(not(windows))]
                let linked = meta.is_symlink();
                ensure!(!linked, "Linked path refused: {}", path.display());
            }
            Err(err) if err.kind() == io::ErrorKind::NotFound => (),
            Err(err) => return Err(err).with_context(|| path.display().to_string()),
        }
    }
    Ok(path)
}

pub fn digest(path: &Path) -> Result<String> {
    ensure!(
        path.is_file(),
        "Missing or invalid file: {}",
        path.display()
    );
    let mut hash = Sha256::new();
    io::copy(&mut File::open(path)?, &mut hash)?;
    Ok(format!("{:x}", hash.finalize()))
}

pub fn verify(path: &Path, expected: &str) -> Result<()> {
    ensure!(
        digest(path)? == expected,
        "Unexpected file version: {}",
        path.display()
    );
    Ok(())
}
