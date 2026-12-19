# Frame timing diagnostics

Use a Rust toolchain supporting edition 2024. From the repository root, build and test the offline reader on a 64-bit host.

```sh
rustc --edition 2024 --test tools/frame_report.rs -o report-test
./report-test
rustc --edition 2024 -O tools/frame_report.rs -o frame-report
./frame-report before.log after.log > report.tsv
```

Set MONGOOSE_PERF_LOG=1 for the game process. Save one XIIIMongooseFix.log per run. Use the same scene, frame cap, resolution, AA and texture limit. The reader works locally and prints input paths in the TSV. Check stderr and the exit code before comparing results.

The first overlay marker establishes the initial mode before the first sample. Additional markers flag the next Perf window as a transition. Multiple switches can share a window. Other loading and menu activity can still appear in the remaining windows. FPS is weighted by frames and elapsed time. The p95 column takes the worst reported window p95. Hitch columns count windows reaching 50 or 100 ms, including the latter in both counts. Cache size is the largest sampled sum of both DDS counters. It excludes other graphics allocations. Failures and deferred loads are counter maxima.

## Optional in-game policy

On the Windows build host with Rust on PATH, run the following and build the generated Win32 solution. Rebuild after editing the Rust source so the pre-build event runs.

```bat
rustup target add i686-pc-windows-msvc
premake5.exe --with-frame-policy vs2022
```

The ASI links a no_std object with three scalar C ABI calls. No extra DLL or Rust installation is needed on players' systems. The installed base game is required. Omitting the option preserves immediate generated-cache release and the existing benchmark advice.

With a frame cap, the high-resolution timer leaves 300 microseconds for final timing correction when available. Older systems retain the Sleep fallback.

When leaving Generated, the render thread may hold inactive textures for 6 or 10 seconds. It releases them immediately above 384 MiB, below 768 MiB of free address space, below a 128 MiB contiguous region or on a failed memory query. A failed Present during the grace period cancels retention. This does not change texture selection. The F10 benchmark recommends a repeat after a peak of at least 50 ms when it would otherwise recommend keeping current settings.
