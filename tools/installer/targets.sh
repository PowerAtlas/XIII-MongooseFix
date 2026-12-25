# Sourced by build-complete.sh with XIII_RC3_SHA256 and CARGO_TARGET_DIR set.
export CARGO_TARGET_X86_64_PC_WINDOWS_GNULLVM_LINKER=x86_64-w64-mingw32-clang
for target in x86_64-unknown-linux-musl x86_64-pc-windows-gnullvm; do
    flags=("--remap-path-prefix=$HOME=/builder"
           "--remap-path-prefix=$PWD=/source"
           "--remap-path-prefix=${CARGO_HOME:-$HOME/.cargo}=/cargo"
           "--remap-path-prefix=$CARGO_TARGET_DIR=/target")
    if [[ "$target" == *windows* ]]; then
        flags+=('-Ctarget-feature=+crt-static' '-Clink-arg=-static')
    fi
    printf -v encoded '%s\037' "${flags[@]}"
    CARGO_ENCODED_RUSTFLAGS="${encoded%?}" cargo build --manifest-path tools/installer/Cargo.toml \
        --locked --release --bin rc3 --target "$target"
done
