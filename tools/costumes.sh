#!/bin/bash
set -euo pipefail
out=$1
mkdir -p "$out"
temp=$(mktemp -d)
trap 'rm -f "$temp/bake"; rmdir "$temp"' EXIT
rustc -O "$(dirname "$0")/strand_uv.rs" -o "$temp/bake"
# Same four actor hashes as ACTORS in strand_patch.py; tests/test_shared_constants.py
# fails if the two lists drift apart.
declare -A hashes=([2]=148831219FC2794F [3]=DF95902836468A5B [4]=80F69F0FA31A2EAB [6]=E1F1A6B1BF08E042)
for actor in 2 3 4 6; do
    magick "$2/extra$actor.png" -resize '1254x1254!' -depth 8 rgb:- |
        "$temp/bake" "$actor" |
        magick -size 4096x4096 -depth 8 rgb:- -define dds:compression=dxt1 -define dds:mipmaps=12 "$out/${hashes[$actor]}.dds"
done
