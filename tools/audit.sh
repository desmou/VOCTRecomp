#!/bin/sh
# SPDX-License-Identifier: GPL-3.0-only
# Checks the tracked files for what must never be committed (CONTRIBUTING.md): game files, things made
# from the game, pictures and sound, personal paths, large files; and that satrecomp/ is the copy of the
# toolkit that satrecomp/COMMIT records. Run it before pushing:  sh tools/audit.sh
# CI runs it on every push and pull request. Exits non-zero on a finding.
#
# satrecomp/ is not searched: it is another project's, kept byte for byte, and the last check covers it.
set -eu
cd "$(git rev-parse --show-toplevel)"
LIST="$(mktemp)"
trap 'rm -f "$LIST"' EXIT
git ls-files | grep -v '^satrecomp/' > "$LIST"

fail=0
check() { if [ -n "$2" ]; then echo "AUDIT FAIL: $1"; echo "$2" | head -10; fail=1; else echo "ok: $1"; fi; }
# (this script names the things it looks for, so it is not searched itself; nor are the shared launcher's copy, another
# project's kept byte for byte and checked against its record by tests/test_shared_launcher.py, and the licenses in
# release/notices/, which are kept word for word, their authors' addresses included)
grep_files() { grep -vE '^(tools/audit\.sh|src/recomp-launcher/.*|release/notices/.*)$' "$LIST" | tr '\n' '\0' | xargs -0 grep -nIE "$@" 2>/dev/null || true; }

check "no game, disc, BIOS, save or archive file types" \
    "$(grep -iE '\.(bin|cue|iso|chd|ccd|img|sub|mdf|mds|gdi|rom|bkr|sav|srm|state|str|xa|cpk|zip|7z|rar|key)$' "$LIST" || true)"
check "nothing made from the game (block lists, translated code, memory dumps)" \
    "$(grep -E '(^|/)(work|build)/|(^|/)blocks[^/]*\.txt$|blocks_[0-9]+\.cpp$|decode\.bin$|(^|/)gen(-ref)?/|\.(dump|ram)$' "$LIST" || true)"
check "no pictures, sound or video" \
    "$(grep -iE '\.(png|jpe?g|gif|bmp|ppm|webp|mp4|mov|webm|avi|wav|ogg|mp3|flac)$' "$LIST" || true)"
# (an input recording is lines of a frame number and two words of buttons, with comments)
movies=""
for file in $(grep -E '(^|/)movies/' "$LIST" || true); do
    if grep -qvE '^(#.*|[0-9]+ [0-9a-fA-F]{4} [0-9a-fA-F]{4}|)$' "$file"; then movies="$movies$file "; fi
done
check "the input recordings are button presses only" "$movies"
check "no home folder paths" "$(grep_files -e '/Users/[a-z]' -e '/home/[a-z]+/' -e 'C:\\\\Users\\\\[a-z]' -e 'C:/Users/[a-z]' || true)"
check "no private session links, mail addresses or private network addresses" \
    "$(grep_files -e 'claude\.ai/code/session' -e '[A-Za-z0-9._%+-]+@(gmail|outlook|hotmail|yahoo|icloud|proton)\.' -e '\b192\.168\.[0-9]+\.[0-9]+' || true)"
large=""
while IFS= read -r file; do
    if [ -f "$file" ] && [ "$(wc -c < "$file")" -gt 300000 ]; then large="$large$file "; fi
done < "$LIST"
check "no file over 300 kB" "$large"
if sh satrecomp/tools/sync-toolkit.sh --check > /dev/null 2>&1; then
    echo "ok: satrecomp/ is the copy its COMMIT file records"
else
    echo "AUDIT FAIL: satrecomp/ is not the copy its COMMIT file records (sh satrecomp/tools/sync-toolkit.sh --check)"
    fail=1
fi
exit $fail
