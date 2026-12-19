//! Read MongooseFix performance logs without starting XIII or accessing Steam.
//! Build with rustc --edition 2024 -O tools/frame_report.rs -o frame-report
#[path = "../source/d3d8to9/frame_policy.rs"]
mod policy;
use std::fs::File;
use std::io::{self, BufRead, BufReader};
use std::path::Path;

#[derive(Default, Debug)]
struct Report {
    windows: u64,
    steady: u64,
    transitions: u64,
    peak: f64,
    transition_peak: f64,
    worst_p95: f64,
    hitches: u64,
    severe: u64,
    cache: u64,
    failures: u64,
    deferred: u64,
    frames: u64,
    duration: f64,
}
fn bad() -> io::Error {
    io::Error::other("incomplete or inconsistent performance log")
}
fn read(input: impl BufRead) -> io::Result<Report> {
    let mut r = Report::default();
    let mut marker = false;
    let mut mixed = false;
    for raw in input.split(b'\n') {
        let raw = raw?;
        let line = String::from_utf8_lossy(&raw);
        if line.contains("CrashDump: exception") || line.contains("VK_ERROR_DEVICE_LOST") {
            return Err(io::Error::other("crash or device loss recorded"));
        }
        if line.contains("Texture overlay:") || line.contains("Generated overlay:") {
            if marker || r.windows > 0 {
                mixed = true;
            }
            marker = true;
        }
        let Some((_, data)) = line.split_once("Perf: frames=") else {
            continue;
        };
        let frames: u64 = data
            .split_whitespace()
            .next()
            .and_then(|v| v.parse().ok())
            .ok_or_else(bad)?;
        let value = |key: &str| {
            data.split_whitespace()
                .find_map(|s| s.strip_prefix(key))
                .ok_or_else(bad)
        };
        let number = |key: &str| {
            value(key)?
                .parse::<f64>()
                .ok()
                .filter(|v| v.is_finite() && *v > 0.)
                .ok_or_else(bad)
        };
        let count = |key: &str| value(key)?.parse::<u64>().map_err(|_| bad());
        let mean = number("mean_ms=")?;
        let p95 = number("p95_ms=")?;
        let peak = number("max_ms=")?;
        if frames == 0 || mean > peak || p95 > peak {
            return Err(bad());
        }
        let cache = count("hd_dds_bytes=")?
            .checked_add(count("generated_dds_bytes=")?)
            .ok_or_else(bad)?;
        r.cache = r.cache.max(cache);
        r.failures = r.failures.max(count("failures=")?);
        r.deferred = r.deferred.max(count("deferred=")?);
        r.windows += 1;
        r.peak = r.peak.max(peak);
        if mixed {
            mixed = false;
            r.transitions += 1;
            r.transition_peak = r.transition_peak.max(peak);
            continue;
        }
        r.steady += 1;
        r.frames = r.frames.checked_add(frames).ok_or_else(bad)?;
        r.duration += mean * frames as f64;
        if !r.duration.is_finite() {
            return Err(bad());
        }
        r.worst_p95 = r.worst_p95.max(p95);
        let class = policy::mongoose_hitch_class(peak);
        r.hitches += u64::from(class >= 1);
        r.severe += u64::from(class >= 2);
    }
    if r.windows == 0 {
        return Err(io::Error::other(
            "no Perf windows, enable MONGOOSE_PERF_LOG=1",
        ));
    }
    Ok(r)
}
fn main() -> std::process::ExitCode {
    let mut args = std::env::args_os().skip(1).peekable();
    if args.peek().is_none() {
        eprintln!("usage: frame-report LOG [LOG ...]");
        return 2.into();
    }
    let mut failed = false;
    println!(
        "log\twindows\tno_switch_windows\tno_switch_fps\tworst_no_switch_p95_ms\tno_switch_ge50ms\tno_switch_ge100ms\tswitch_windows\tswitch_peak_ms\tall_peak_ms\tpeak_cache_MiB\tfailures\tdeferred"
    );
    for arg in args {
        let path = Path::new(&arg);
        let r = match File::open(path).and_then(|f| read(BufReader::new(f))) {
            Ok(v) => v,
            Err(e) => {
                eprintln!("{}: {e}", path.display());
                failed = true;
                continue;
            }
        };
        let fps = if r.steady > 0 {
            format!("{:.2}", 1000. * r.frames as f64 / r.duration)
        } else {
            "-".into()
        };
        let ms = |v: f64| {
            if v > 0. {
                format!("{v:.2}")
            } else {
                "-".into()
            }
        };
        println!(
            "{}\t{}\t{}\t{}\t{}\t{}\t{}\t{}\t{}\t{:.2}\t{:.1}\t{}\t{}",
            path.display(),
            r.windows,
            r.steady,
            fps,
            ms(r.worst_p95),
            r.hitches,
            r.severe,
            r.transitions,
            ms(r.transition_peak),
            r.peak,
            r.cache as f64 / 1048576.,
            r.failures,
            r.deferred
        );
    }
    u8::from(failed).into()
}
#[cfg(test)]
mod tests {
    use super::*;
    const ROW: &str = "Perf: frames=90 mean_ms=16.67 p95_ms=17 max_ms=110 hd_dds_bytes=10 generated_dds_bytes=5 failures=0 deferred=3\n";
    #[test]
    fn separates_switch() {
        let text = format!(
            "Texture overlay: mode 0\n{ROW}Texture overlay: mode 1\nTexture overlay: mode 2\n{ROW}{ROW}"
        );
        let r = read(text.as_bytes()).unwrap();
        assert_eq!(
            (
                r.windows,
                r.transitions,
                r.steady,
                r.frames,
                r.hitches,
                r.severe,
                r.cache,
                r.deferred
            ),
            (3, 1, 2, 180, 2, 2, 15, 3)
        );
    }
    #[test]
    fn bad_logs() {
        for s in [
            String::new(),
            ROW.replace("110", "NaN"),
            ROW.replace("110", "9"),
            ROW.replace("frames=90", "frames=0"),
            format!("{ROW}CrashDump: exception"),
            "Perf: frames=1".into(),
        ] {
            assert!(read(s.as_bytes()).is_err())
        }
    }
}
