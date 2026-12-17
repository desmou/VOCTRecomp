#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# First-run worker for Linux: makes sure the build tools are on this machine, puts them on PATH and runs
# build_game.py with their Python. Arguments are passed on to build_game.py as they are:
#   scripts/prepare_linux.sh --game "/path/to/Virtual On - Cyber Troopers (USA).cue" --build-root ~/Games/VirtualOn
#
# The tools are one pinned pack, cmake-clang-v1 of retcomm-toolchains (clang with its own system root, CMake,
# Ninja, Python, SDL 3 and zlib; about 830 MB to download, 2.6 GB unpacked). Nothing from the distribution's
# packages is needed: no compiler, no SDL, no Python. It is looked for, in this order:
#   1. RETCOMM_TOOLCHAIN_DIR                    a pack you name yourself (any version: your own business);
#                                               passed over, with a line saying so, if no pack is there
#   2. the tool cache                           VOCT_TOOL_CACHE, else ~/.local/share/Virtual On Cyber Troopers Recomp/Tools
#   3. the cache other recomp projects share    ~/.local/share/retcomm/toolchains/cmake-clang-v1, a pack
#                                               there of exactly the pinned version
#   4. downloaded from its publisher, checked against the pinned SHA-256 and unpacked into the tool cache
#      (VOCT_TOOL_ARCHIVES names a folder that already has the zip: it is taken from there, and checked the same)
# Downloading needs curl or wget, and unpacking unzip, bsdtar or python3: one of each is on nearly every system.
set -u
pack=cmake-clang-v1
version=1.0.14
name="$pack-linux-x64.zip"
digest=597c8d343a3cf02ba6f6b2ae7cf6fe2fef125dde8feff62a144e8dd3da3d484e
url="https://github.com/TechnicallyComputers/retcomm-toolchains/releases/download/v$version/$name"
size_mb=833
here="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
managed=0
for arg in "$@"; do [ "$arg" = --managed ] && managed=1; done

say() { printf '%s\n' "$*"; }
progress() { if [ $managed = 1 ]; then say "progress $1 $2"; else say "$2 ..."; fi; }
fail() { say "Setup: $*"; exit 1; }

# (a pack: its programs are there; pinned: it says it is the pinned version, for Linux)
test_pack() {
    local root="$1" pinned="$2"
    [ -n "$root" ] && [ -x "$root/bin/cmake" ] && [ -x "$root/bin/clang++" ] && [ -x "$root/python/bin/python3" ] || return 1
    [ "$pinned" = 1 ] || return 0
    [ -f "$root/retcomm-toolchain.json" ] || return 1
    grep -Eq "\"version\"[[:space:]]*:[[:space:]]*\"$version\"" "$root/retcomm-toolchain.json" &&
        grep -Eq '"os"[[:space:]]*:[[:space:]]*"linux-x64"' "$root/retcomm-toolchain.json"
}

find_pack() {
    if [ -n "${RETCOMM_TOOLCHAIN_DIR:-}" ]; then
        if test_pack "$RETCOMM_TOOLCHAIN_DIR" 0; then (cd "$RETCOMM_TOOLCHAIN_DIR" && pwd); return 0; fi
        say "RETCOMM_TOOLCHAIN_DIR ($RETCOMM_TOOLCHAIN_DIR) holds no $pack pack: passed over." >&2
    fi
    local own="$cache/${digest:0:16}" child
    if test_pack "$own" 1; then say "$own"; return 0; fi
    for child in "${XDG_DATA_HOME:-$HOME/.local/share}/retcomm/toolchains/$pack"/*/; do
        child="${child%/}"
        if [ -d "$child" ] && test_pack "$child" 1; then (cd "$child" && pwd -P); return 0; fi
    done
    return 1
}

# The zip, unpacked with what this system has. (Python's own unpacking keeps no file modes: they are set after.)
unpack() {
    local archive="$1" tree="$2" python
    if command -v unzip >/dev/null 2>&1; then
        unzip -q "$archive" -d "$tree" || fail "Unpacking $name failed (unzip)."
    elif command -v bsdtar >/dev/null 2>&1; then
        bsdtar -xf "$archive" -C "$tree" || fail "Unpacking $name failed (bsdtar)."
    else
        python="$(command -v python3 || true)"
        [ -n "$python" ] || fail "Nothing here unpacks a zip: install unzip (or bsdtar, or python3) and run the setup again."
        "$python" -I -c '
import os, sys, zipfile
with zipfile.ZipFile(sys.argv[1]) as z:
    for item in z.infolist():
        path = z.extract(item, sys.argv[2])
        mode = item.external_attr >> 16 & 0o777
        if mode and not item.is_dir():
            os.chmod(path, mode)
' "$archive" "$tree" || fail "Unpacking $name failed (python3)."
    fi
}

install_pack() {
    local home16="$cache/${digest:0:16}" stage archive tree root inner free_kb
    free_kb="$(df -Pk "$cache" 2>/dev/null | awk 'NR == 2 { print $4 }')"
    if [ -n "$free_kb" ] && [ "$free_kb" -lt $((4 * 1024 * 1024)) ]; then
        fail "The build tools need about 4 GB of free space while they are unpacked, and $cache has $((free_kb / 1024)) MB."
    fi
    stage="$(mktemp -d "$cache/pack-XXXXXXXX")" || fail "Cannot write in $cache."
    trap 'rm -rf "$stage"' EXIT
    archive="$stage/$name"
    if [ -n "${VOCT_TOOL_ARCHIVES:-}" ]; then
        cp "$VOCT_TOOL_ARCHIVES/$name" "$archive" || fail "$name is not in VOCT_TOOL_ARCHIVES ($VOCT_TOOL_ARCHIVES)."
    else
        say "Downloading the build tools ($name, about $size_mb MB) from their publisher"
        local fetch
        if command -v curl >/dev/null 2>&1; then
            # (HTTP/1.1: release downloads are now and then refused part-way under HTTP/2)
            curl -fsSL --http1.1 --retry 4 --retry-delay 3 -o "$archive" "$url" & fetch=$!
        elif command -v wget >/dev/null 2>&1; then
            wget -q --tries=4 -O "$archive" "$url" & fetch=$!
        else
            fail "Neither curl nor wget is here to download the build tools: install one and run the setup again."
        fi
        # (how far it is, every two seconds, while it runs)
        while kill -0 "$fetch" 2>/dev/null; do
            sleep 2
            local got=0
            [ -f "$archive" ] && got=$(( $(stat -c %s "$archive" 2>/dev/null || echo 0) / 1048576 ))
            [ $managed = 1 ] && say "progress 0.004 Downloading the build tools ($got of $size_mb MB)"
        done
        wait "$fetch" || fail "The download of $name failed. Check the network and run the setup again."
    fi
    local got
    got="$(sha256sum "$archive" | awk '{ print $1 }')"
    [ "$got" = "$digest" ] || fail "SHA-256 mismatch for $name. Run the setup again for a fresh copy."
    progress 0.008 "Unpacking the build tools"
    tree="$stage/files"
    mkdir -p "$tree"
    unpack "$archive" "$tree"
    rm -f "$archive"
    # (the pack's files are at the zip's top, or in one folder there)
    root="$tree"
    if ! test_pack "$root" 1; then
        root=""
        for inner in "$tree"/*/; do
            inner="${inner%/}"
            if test_pack "$inner" 1; then [ -z "$root" ] || fail "$name is not the $pack pack, version $version."; root="$inner"; fi
        done
        [ -n "$root" ] || fail "$name is not the $pack pack, version $version."
    fi
    rm -rf "$home16"
    mv "$root" "$home16" || fail "Cannot move the build tools into $cache."
    rm -rf "$stage"
    trap - EXIT
    tools="$home16"
}

[ "$(uname -s)" = Linux ] && [ "$(uname -m)" = x86_64 ] || fail "This setup is for 64-bit x64 Linux."
cache="${VOCT_TOOL_CACHE:-${XDG_DATA_HOME:-$HOME/.local/share}/Virtual On Cyber Troopers Recomp/Tools}"
mkdir -p "$cache" || fail "Cannot make the tool cache: $cache"
cache="$(cd "$cache" && pwd)"
progress 0.002 "Looking for the build tools"
# (one setup at a time looks for the tools or fetches them; another that is only looking is done in a moment)
if command -v flock >/dev/null 2>&1; then
    exec 9>"$cache/tools.lock"
    flock -w 5 9 || fail "Another setup is getting the build tools. Wait for it to finish."
fi
tools="$(find_pack)" || tools=""
if [ -z "$tools" ]; then
    progress 0.004 "Downloading the build tools (about $size_mb MB)"
    install_pack
fi
exec 9>&-
say "Build tools: $tools"

# As the pack's own env.sh sets them. (Its clang has its system root in its own configuration files.)
export PATH="$tools/bin:$tools/python/bin:$PATH"
export CC="$tools/bin/clang" CXX="$tools/bin/clang++" AR="$tools/bin/llvm-ar" RANLIB="$tools/bin/llvm-ranlib"
export LD_LIBRARY_PATH="$tools/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export LDFLAGS="-fuse-ld=lld --rtlib=compiler-rt"
export RETCOMM_TOOLCHAIN_DIR="$tools" ZLIB_ROOT="$tools/deps" SDL3_DIR="$tools/deps/lib/cmake/SDL3"
unset PYTHONHOME PYTHONPATH
export PYTHONNOUSERSITE=1

exec "$tools/python/bin/python3" -I -X utf8 -B -u "$here/build_game.py" "$@"
