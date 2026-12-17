# SPDX-License-Identifier: GPL-3.0-only
"""Checks a release folder made by launcher/package.py before anything is uploaded: that RecompLauncher picks
exactly one intended file for each system and processor, that each file is what its name says, and that what the
launcher runs is in it.

    python launcher/release_check.py FOLDER [--systems windows,linux]   the files package.py made (it runs this too)
    python launcher/release_check.py --self-test                         the rules below against known cases
    python launcher/release_check.py --live [FOLDER]                     RecompLauncher's live catalog entry, read and
                                                                         compared (needs the network; not a gate)

RecompLauncher picks a release's file for a PC in src-tauri/src/assets.rs (`pick`, `choices`), from the words in the
file names, or, when the game's catalog entry has one, from that entry's `assets.<system>` pattern. A pattern that
matches nothing in a release means "no build for this system in it": the launcher falls back to an older release, or
says there is no version for the system. So a Linux file packed one way (.tar.gz) while the catalog's pattern names
another (.zip) is never installed, though the release looks current. The rules here are a port of that file at
elripalda/RecompLauncher 87a643135dd8b728278515a7f212109e6c9d1b91 (2026-12-13): words, kind, score, pick, choices and
the pattern matching, as far as release files of this kind need them. If RecompLauncher changes them, port the change
and move LAUNCHER_COMMIT. The catalog's patterns live on recomplauncher.com, not in this repository: SELECTORS records
what --live last saw, and docs/LAUNCHER.md says how to check it by hand.
"""
import argparse
import hashlib
import io
import json
import re
import sys
import tarfile
import urllib.request
import zipfile
from pathlib import Path

LAUNCHER_COMMIT = "87a643135dd8b728278515a7f212109e6c9d1b91"
REPO = "desmou/VOCTRecomp"
CATALOG = "https://recomplauncher.com/pc-catalog.json"

# What each system's file is called: one naming scheme, the system and processor in every name. The Windows program
# keeps one name in every release: the update feed and RecompLauncher's catalog both name it.
WINDOWS_EXE = "Virtual-On-Cyber-Troopers-Recomp-Windows-x64.exe"
LINUX_PROGRAM = "Virtual-On-Cyber-Troopers-Recomp-Linux-x64"
PROFILE = "recomplauncher.json"
NAMES = {
    "windows-exe": lambda v: WINDOWS_EXE,
    "windows-zip": lambda v: f"Virtual-On-Cyber-Troopers-Recomp-v{v}-Windows-x64.zip",
    "linux-tar": lambda v: f"Virtual-On-Cyber-Troopers-Recomp-v{v}-Linux-x64.tar.gz",
}
EXTRAS = {"SHA256SUMS", "appcast.xml"}  # (never taken for a build: no build ending, or a checksum)
TARGETS = (("windows", "x64"), ("linux", "x64"))  # (what this project releases; stable releases only, no other lane)

# RecompLauncher's catalog patterns for this game (`assets` in its entry of pc-catalog.json), as last seen by --live:
# None is no pattern (the launcher guesses from the file names). These are the launcher's, kept on its site. The game
# is not in the catalog yet: these are the patterns of Mega Man 8 Recomp's entry (github.com/desmou/MM8Recomp), whose
# files are named the same way, and the ones to ask for.
SELECTORS = {"windows": WINDOWS_EXE, "linux": "Virtual-On-Cyber-Troopers-Recomp-*-Linux-x64.tar.gz"}
SEEN = "2026-12-14: not in the catalog"
# The Linux pattern to ask for once a release has a Linux file: this format and no other.
PROPOSED = {"linux": "Virtual-On-Cyber-Troopers-Recomp-v*-Linux-x64.tar.gz"}


class Problem(Exception):
    pass


# ---- RecompLauncher's rules (assets.rs at LAUNCHER_COMMIT) ----

OS_WORDS = (
    ("windows", ("windows", "win", "win64", "win32", "win10", "msvc", "pc")),
    ("linux", ("linux", "appimage", "ubuntu", "debian", "steamdeck", "deck", "x86_64")),
    ("macos", ("macos", "mac", "osx", "darwin", "apple", "dmg", "universal")),
)
ARM64 = ("arm64", "aarch64", "arm")
ARM32 = ("armhf", "armhfp", "armel", "armv6", "armv7", "armv7l", "armv7hl")
X64 = ("x64", "x86_64", "amd64", "win64", "64bit")
KINDS = ((".tar.gz", "tar.gz"), (".tgz", "tar.gz"), (".tar.xz", "tar.xz"), (".txz", "tar.xz"), (".tar.zst", "tar.zst"),
         (".tzst", "tar.zst"), (".zip", "zip"), (".7z", "7z"), (".rar", "rar"), (".appimage", "appimage"), (".exe", "exe"),
         (".msi", "msi"), (".dmg", "dmg"))
PLATFORM_TAGS = ("switch", "switch2", "nx", "nsp", "xci", "nro", "android", "apk", "aab", "ios", "ipa", "ps4", "ps5",
                 "vita", "psp", "3ds", "wiiu", "wii", "xbox", "vpk")
PLATFORM_ENDS = (".apk", ".ipa", ".nsp", ".xci", ".nro", ".vpk", ".pkg")
TOOL_WORDS = ("config", "configure", "settings", "setting", "options", "xlate", "translate", "translator", "shader",
              "shaders", "compiler", "compile", "deps", "patcher", "patch", "extractor", "extract", "converter",
              "convert", "dumper", "packer", "unpacker", "server", "dedicated", "benchmark", "configurator", "devtool",
              "bktr", "keygen")
DEP_TOOLS = ("llvm-mingw", "mingw-w64", "msys2-", "w64devkit", "vulkansdk", "vulkan-sdk", "fidelityfx-sdk", "dxsdk",
             "winlibs-", "clang+llvm-")


class Asset:
    def __init__(self, name, size=0, digest=None):
        self.name, self.size, self.digest = name, size, digest

    def __repr__(self):
        return self.name


def words(name):
    n = name.lower().replace("x86_64", "x64").replace("x86-64", "x64")
    return [w for w in re.split(r"[^a-z0-9]", n) if w]


def kind(name):
    n = name.lower()
    return next((k for end, k in KINDS if n.endswith(end)), None)


def usable(os_, k):
    return k in {"windows": ("zip", "7z", "rar", "exe", "msi"),
                 "linux": ("appimage", "tar.gz", "tar.xz", "tar.zst", "zip", "7z", "rar"),
                 "macos": ("zip", "dmg", "rar", "7z")}.get(os_, ())


def usable_file(os_, name):
    k = kind(name)
    if k and usable(os_, k):
        return True
    return k in ("tar.gz", "tar.xz", "tar.zst") and os_ == "windows" and \
        any(w in ("windows", "win", "win64", "win32") for w in words(name))


def dependency(n, w):
    versioned = lambda tool: n.startswith(tool) and n[len(tool):][:1].isdigit()
    ninja = n.startswith("ninja-") and any(n[6:].startswith(s) for s in ("linux", "win", "mac"))
    return any(n.startswith(p) for p in DEP_TOOLS) or versioned("llvm-") or versioned("cmake-") or ninja or \
        any(x in ("devel", "toolchain", "toolchains") for x in w)


def not_a_build(name):
    w, n = words(name), name.lower()
    return n.endswith((".sha256", ".sig", ".asc", ".pdb")) or \
        any(x in ("symbols", "pdb", "debug", "dbg", "source", "sources", "src") for x in w) or dependency(n, w)


def tool_build(name, assets):
    builds = [words(a.name) for a in assets if kind(a.name) and not not_a_build(a.name)]
    return any(w in TOOL_WORDS and not all(w in b for b in builds) for w in words(name))


def guessable(assets):
    return [a for a in assets if not tool_build(a.name, assets)]


def for_other_platform(name):
    n = name.lower()
    if n.endswith(PLATFORM_ENDS):
        return True
    m = re.search(r"(?:^|[^a-z0-9])v?\d+(?:\.\d+)+|(?:^|[^a-z0-9])v\d+", n)
    return bool(m) and any(w in PLATFORM_TAGS for w in words(n[m.end():]))


def other_arch(name, arch):
    w = words(name)
    has = lambda lst: any(x in lst for x in w)
    if has(ARM32):
        return True
    return has(X64) and not has(ARM64) if arch == "arm64" else has(ARM64) and not has(X64)


def other_os(name, os_):
    w = words(name)
    return any(o != os_ and any(x in lst and not (o == "linux" and x == "x86_64") for x in w) for o, lst in OS_WORDS) \
        and not any(o == os_ and any(x in lst for x in w) for o, lst in OS_WORDS)


def says_os(name, os_):
    by_kind = (os_, kind(name) or "") in (("windows", "exe"), ("linux", "appimage"), ("macos", "dmg"))
    return by_kind or any(o == os_ and any(x in lst for x in words(name)) for o, lst in OS_WORDS)


MIN = -(2 ** 31)


def score(name, os_, arch):
    k = kind(name)
    if not (k and usable_file(os_, name)):
        return MIN
    if not_a_build(name) or other_arch(name, arch) or other_os(name, os_) or for_other_platform(name):
        return MIN
    w = words(name)
    s = 0
    if any(x in dict(OS_WORDS)[os_] for x in w):
        s += 50
    if any(x in (ARM64 if arch == "arm64" else X64) for x in w):
        s += 20
    if "flatpak" in w:
        s -= 40
    if any(x in ("setup", "installer", "install") for x in w):
        s -= 15
    if "playtest" in w:
        s -= 5
    s += {("windows", "zip"): 12, ("windows", "7z"): 10, ("windows", "exe"): 6, ("windows", "msi"): 2,
          ("linux", "appimage"): 14, ("linux", "tar.gz"): 12, ("linux", "tar.xz"): 12, ("linux", "tar.zst"): 12,
          ("linux", "zip"): 8, ("macos", "zip"): 12, ("macos", "dmg"): -20}.get((os_, k), 4)
    if any(x in ("server", "dedicated", "srv", "editor", "tools", "toolkit", "sdk", "modkit", "devkit") for x in w):
        s -= 60
    return s + 1000


def wild(pattern, name):
    p, n = pattern.lower(), name.lower()
    pi = ni = mark = 0
    star = None
    while ni < len(n):
        if pi < len(p) and (p[pi] == "?" or p[pi] == n[ni]):
            pi += 1
            ni += 1
        elif pi < len(p) and p[pi] == "*":
            star, mark = pi, ni
            pi += 1
        elif star is not None:
            pi = star + 1
            mark += 1
            ni = mark
        else:
            return False
    while pi < len(p) and p[pi] == "*":
        pi += 1
    return pi == len(p)


def seps(s):
    return "".join("-" if c in "._ " else c for c in s)


def same_shape(a, b):
    def parts(s):
        out = []
        for c in s.lower():
            d = c.isdigit()
            if out and out[-1][0] == d:
                out[-1][1] += c
            else:
                out.append([d, c])
        return out
    x, y = parts(a), parts(b)
    return len(x) == len(y) and all(dx == dy and (dx or tx == ty) for (dx, tx), (dy, ty) in zip(x, y))


def matching(assets, p):
    exact = [a for a in assets if wild(p, a.name)]
    if exact:
        return exact
    loose = [a for a in assets if wild(seps(p), seps(a.name))]
    if loose or "*" in p or "?" in p or not any(c.isdigit() for c in p):
        return loose
    return [a for a in assets if same_shape(p, a.name)]


def named(assets, p):
    found = matching(assets, p)
    games = [a for a in found if not tool_build(a.name, assets)]
    return games or found


def is_version(part):
    part = part[1:] if part[:1] in ("v", "V") else part
    return any(c.isdigit() for c in part) and all(c.isdigit() or c == "." for c in part)


def unversioned(name):
    return "-".join(w for w in re.split(r"[-_ ]", name) if not is_version(w)).lower()


def names_a_version(name):
    return any(is_version(w) for w in re.split(r"[-_ ]", name))


def same_file(a, b):
    if a.digest and b.digest:
        return a.digest == b.digest
    return a.size == b.size and names_a_version(a.name) != names_a_version(b.name) and \
        unversioned(a.name) == unversioned(b.name)


def without_copies(lst):
    out = []
    for a in lst:
        i = next((i for i, b in enumerate(out) if same_file(a, b)), None)
        if i is None:
            out.append(a)
        elif len(a.name) > len(out[i].name):
            out[i] = a
    return out


def best_by(lst, key):
    if not lst:
        return None
    top = max(key(a) for a in lst)
    return without_copies([a for a in lst if key(a) == top])[-1]


def pick(assets, os_, arch, pattern=None):
    """The file RecompLauncher installs from this release on this system, or None (no build for it here)."""
    if pattern and pattern.strip():
        found = named(assets, pattern)
        ok = [a for a in found if not other_arch(a.name, arch) and not not_a_build(a.name)
              and not for_other_platform(a.name) and usable_file(os_, a.name)]
        best = best_by(ok, lambda a: max(score(a.name, os_, arch), 0))
        if best:
            return best
        if not found:
            return None
    builds = [a for a in guessable(assets) if score(a.name, os_, arch) > 0]
    return best_by(builds, lambda a: score(a.name, os_, arch))


def pool(assets, arch, pattern):
    if not (pattern and pattern.strip()):
        return guessable(assets)
    found = named(assets, pattern)
    if found and all(other_arch(a.name, arch) for a in found):
        return guessable(assets)
    return found


def choices(assets, os_, arch, pattern=None):
    """The files equally best for this PC: more than one and the player is asked which."""
    p = pool(assets, arch, pattern)
    best = max((score(a.name, os_, arch) for a in p), default=MIN)
    if best <= 0:
        return []
    return without_copies([a for a in p if score(a.name, os_, arch) == best])


def os_new_pick(assets, os_, arch):
    """The catalog's entry doesn't list this system yet: Linux and macOS go by the files that name the system."""
    return pick([a for a in assets if says_os(a.name, os_)], os_, arch, None)


# ---- this project's release ----

def selected(assets, os_, arch, pattern, systems_listed):
    """What the launcher would install, as lib.rs decides it: a pattern for the system, or (Linux and macOS, when the
    entry doesn't list the system) the files that name it, or the guess. Returns (asset or None, how, ties)."""
    if pattern is None and os_ != "windows" and os_ not in systems_listed:
        a = os_new_pick(assets, os_, arch)
        named_ = [x for x in assets if says_os(x.name, os_)]
        return a, "files that name the system", choices(named_, os_, arch, None)
    how = f"pattern {pattern}" if pattern else "file names"
    return pick(assets, os_, arch, pattern), how, choices(assets, os_, arch, pattern)


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def is_pe(data):
    return data[:2] == b"MZ"


def is_elf64(data):
    return data[:5] == b"\x7fELF\x02" and data[18:20] == b"\x3e\x00"  # (64-bit, x86-64)


def check_profile(data, where):
    try:
        profile = json.loads(data.decode("utf-8"))
    except (UnicodeDecodeError, ValueError) as exc:
        raise Problem(f"{where}: {PROFILE} isn't valid JSON ({exc})")
    if profile.get("repo") != REPO:
        raise Problem(f"{where}: {PROFILE} names repo {profile.get('repo')!r}, not {REPO}")
    return profile


def runs_listed(profile, members, os_, where, kind_of):
    """RecompLauncher runs, of the programs `start.program` and `prepare.program` list that are in the folder, the
    first made for the build (profile.rs listed_program): one of this system's kind has to be there."""
    for step in ("start", "prepare"):
        names = profile.get(step, {}).get("program", [])
        names = [names] if isinstance(names, str) else names
        present = [n for n in names if n in members]
        if not present:
            raise Problem(f"{where}: none of {step}.program {names} is in it")
        if not any(kind_of(n) == os_ for n in present):
            raise Problem(f"{where}: {step}.program lists no {os_} program that is in it ({present})")


def check_windows_exe(path):
    data = path.read_bytes()
    if not is_pe(data):
        raise Problem(f"{path.name}: not a Windows program")
    return {}


def check_windows_zip(path, exe_bytes):
    where = path.name
    try:
        with zipfile.ZipFile(path) as z:
            bad = z.testzip()
            if bad:
                raise Problem(f"{where}: {bad} fails its CRC")
            members = {i.filename: i for i in z.infolist() if not i.is_dir()}
            for m in members:
                if m.startswith("/") or ".." in m.split("/"):
                    raise Problem(f"{where}: unsafe path {m}")
            if WINDOWS_EXE not in members:
                raise Problem(f"{where}: no {WINDOWS_EXE} in it")
            exe = z.read(WINDOWS_EXE)
            if not is_pe(exe):
                raise Problem(f"{where}: {WINDOWS_EXE} in it isn't a Windows program")
            if exe_bytes is not None and exe != exe_bytes:
                raise Problem(f"{where}: its {WINDOWS_EXE} differs from the release's own")
            if PROFILE not in members:
                raise Problem(f"{where}: no {PROFILE} in it")
            profile = check_profile(z.read(PROFILE), where)
            kinds = {m: ("windows" if is_pe(z.read(m)[:2]) else "other") for m in members}
    except zipfile.BadZipFile as exc:
        raise Problem(f"{where}: not a valid zip ({exc})")
    runs_listed(profile, members, "windows", where, lambda n: kinds.get(n))


def check_linux_tar(path):
    where = path.name
    if not path.name.endswith(".tar.gz"):
        raise Problem(f"{where}: the Linux package is a .tar.gz")
    try:
        with tarfile.open(path, "r:gz") as t:
            infos = t.getmembers()
            files = {}
            for i in infos:
                if i.name.startswith("/") or ".." in i.name.split("/"):
                    raise Problem(f"{where}: unsafe path {i.name}")
                if not (i.isfile() or i.isdir()):
                    raise Problem(f"{where}: {i.name} is a link or device, not a file")
                if i.isfile():
                    files[i.name] = (i, t.extractfile(i).read())
    except (tarfile.TarError, OSError, EOFError) as exc:
        raise Problem(f"{where}: not a valid .tar.gz ({exc})")
    if LINUX_PROGRAM not in files:
        raise Problem(f"{where}: no {LINUX_PROGRAM} in it")
    info, program = files[LINUX_PROGRAM]
    if not is_elf64(program):
        raise Problem(f"{where}: {LINUX_PROGRAM} in it isn't an x86-64 Linux program")
    if info.mode & 0o111 != 0o111:
        raise Problem(f"{where}: {LINUX_PROGRAM} in it isn't executable (mode {info.mode:o})")
    if PROFILE not in files:
        raise Problem(f"{where}: no {PROFILE} in it")
    profile = check_profile(files[PROFILE][1], where)
    kinds = {n: ("linux" if is_elf64(d) and i.mode & 0o111 else "windows" if is_pe(d) else "other")
             for n, (i, d) in files.items()}
    runs_listed(profile, files, "linux", where, lambda n: kinds.get(n))


def check_sums(folder, names):
    sums_path = folder / "SHA256SUMS"
    if not sums_path.is_file():
        raise Problem("no SHA256SUMS")
    listed = {}
    for line in sums_path.read_text(encoding="ascii").splitlines():
        m = re.fullmatch(r"([0-9a-f]{64})  (\S+)", line)
        if not m:
            raise Problem(f"SHA256SUMS: a line that isn't '<sha256>  <file>': {line!r}")
        listed[m.group(2)] = m.group(1)
    for name in names:
        if name not in listed:
            raise Problem(f"SHA256SUMS doesn't list {name}")
    for name, digest in listed.items():
        if not (folder / name).is_file():
            raise Problem(f"SHA256SUMS lists {name}, which isn't in the folder")
        if sha256(folder / name) != digest:
            raise Problem(f"SHA256SUMS: {name} doesn't match its checksum")


def check_folder(folder, version, systems, report=print):
    """Every file the build made, as they are (not a list of names it should have made)."""
    folder = Path(folder)
    files = sorted(p.name for p in folder.iterdir() if p.is_file())
    expected = {key: make(version) for key, make in NAMES.items()}
    wanted = {"windows": ("windows-exe", "windows-zip"), "linux": ("linux-tar",)}
    problems = []
    builds = [n for n in files if n not in EXTRAS]
    for n in builds:
        if n not in expected.values():
            problems.append(f"{n}: not a file this release makes (expected names: {sorted(expected.values())})")
    for system in ("windows", "linux"):
        for key in wanted[system]:
            present = expected[key] in files
            if system in systems and not present:
                problems.append(f"missing {expected[key]} ({system} is part of this release)")
            if system not in systems and present:
                problems.append(f"{expected[key]} is here but {system} isn't part of this build")
    if problems:
        raise Problem("; ".join(problems))
    assets = [Asset(n, (folder / n).stat().st_size, sha256(folder / n)) for n in files]
    check_sums(folder, builds)
    exe = (folder / WINDOWS_EXE).read_bytes() if WINDOWS_EXE in files else None
    if "windows" in systems:
        check_windows_exe(folder / WINDOWS_EXE)
        check_windows_zip(folder / expected["windows-zip"], exe)
    if "linux" in systems:
        check_linux_tar(folder / expected["linux-tar"])
    # What RecompLauncher would install, each way it may be asked: by file names alone, by the catalog's patterns as
    # last seen, and by the pattern proposed for Linux. Each has to be one file, and the right one.
    intended = {"windows": {expected["windows-exe"], expected["windows-zip"]}, "linux": {expected["linux-tar"]}}
    listed = [s for s, p in SELECTORS.items() if p] + ["windows"]
    for os_, arch in TARGETS:
        if os_ not in systems:
            continue
        ways = [(None, listed)] + ([(SELECTORS[os_], listed)] if SELECTORS.get(os_) else [])
        if PROPOSED.get(os_):
            ways.append((PROPOSED[os_], listed + [os_]))
        for pattern, systems_listed in ways:
            got, how, ties = selected(assets, os_, arch, pattern, systems_listed)
            if got is None:
                raise Problem(f"{os_}-{arch} by {how}: RecompLauncher would find no build in this release")
            if len(ties) > 1:
                raise Problem(f"{os_}-{arch} by {how}: more than one file fits equally ({ties}); the player would be asked")
            if got.name not in intended[os_]:
                raise Problem(f"{os_}-{arch} by {how}: RecompLauncher would install {got.name}, which isn't this "
                              f"system's package")
            if kind(got.name) not in ({"exe", "zip"} if os_ == "windows" else {"tar.gz"}):
                raise Problem(f"{os_}-{arch} by {how}: {got.name} has the wrong ending for {os_}")
            report(f"ok: {os_}-{arch} by {how}: {got.name}")
    report(f"ok: {len(files)} files: {', '.join(files)}; archives, programs, {PROFILE} and SHA256SUMS checked")


# ---- known cases ----

def self_test():
    a = lambda *names: [Asset(n) for n in names]
    ours = a(WINDOWS_EXE, "Virtual-On-Cyber-Troopers-Recomp-v0.1.5-Windows-x64.zip", "Virtual-On-Cyber-Troopers-Recomp-v0.1.5-Linux-x64.tar.gz",
             "SHA256SUMS", "appcast.xml")
    cases = [
        # The failure this check is for: Linux packed as .tar.xz, the catalog still naming a .zip.
        ("stale .zip pattern misses a .tar.xz Linux build",
         pick(a("Game-v1.2-Windows-x64.zip", "Game-v1.2-Linux-x64.tar.xz"), "linux", "x64", "Game-*-Linux-x64.zip"), None),
        ("the Windows zip still passes its pattern beside it",
         pick(a("Game-v1.2-Windows-x64.zip", "Game-v1.2-Linux-x64.tar.xz"), "windows", "x64", "Game-*-Windows-x64.zip").name,
         "Game-v1.2-Windows-x64.zip"),
        ("a pattern for the format shipped finds it",
         pick(a("Game-v1.2-Windows-x64.zip", "Game-v1.2-Linux-x64.tar.xz"), "linux", "x64", "Game-*-Linux-x64.tar.xz").name,
         "Game-v1.2-Linux-x64.tar.xz"),
        ("with no pattern the names find the .tar.xz",
         pick(a("Game-v1.2-Windows-x64.zip", "Game-v1.2-Linux-x64.tar.xz"), "linux", "x64").name, "Game-v1.2-Linux-x64.tar.xz"),
        # This project's files.
        ("ours, Windows by the live pattern", pick(ours, "windows", "x64", SELECTORS["windows"]).name, WINDOWS_EXE),
        ("ours, Windows by names", pick(ours, "windows", "x64").name, "Virtual-On-Cyber-Troopers-Recomp-v0.1.5-Windows-x64.zip"),
        ("ours, Linux by names", pick(ours, "linux", "x64").name, "Virtual-On-Cyber-Troopers-Recomp-v0.1.5-Linux-x64.tar.gz"),
        ("ours, Linux before the entry lists it", os_new_pick(ours, "linux", "x64").name,
         "Virtual-On-Cyber-Troopers-Recomp-v0.1.5-Linux-x64.tar.gz"),
        ("ours, Linux by the proposed pattern", pick(ours, "linux", "x64", PROPOSED["linux"]).name,
         "Virtual-On-Cyber-Troopers-Recomp-v0.1.5-Linux-x64.tar.gz"),
        # (a pattern naming a file that's there but for another system falls back to the names, as in assets.rs;
        # the catalog applies assets.linux on Linux only, so Windows keeps its own pattern's file)
        ("ours, a pattern naming another system's file falls back to the names",
         pick(ours, "windows", "x64", PROPOSED["linux"]).name, "Virtual-On-Cyber-Troopers-Recomp-v0.1.5-Windows-x64.zip"),
        ("ours, a stale .zip pattern misses our Linux build", pick(ours, "linux", "x64", "Virtual-On-Cyber-Troopers-Recomp-*-Linux-x64.zip"), None),
        ("ours, the Windows pattern isn't taken for Linux", pick(ours, "linux", "x64", SELECTORS["windows"]) is None
         or pick(ours, "linux", "x64", SELECTORS["windows"]).name != WINDOWS_EXE, True),
        ("a release with no Linux file has nothing for Linux", os_new_pick(ours[:2], "linux", "x64"), None),
        ("two Linux tarballs are a choice, not a pick",
         len(choices(a("G-v1-Linux-x64.tar.gz", "G-v1-Linux-x64.tar.xz"), "linux", "x64")), 2),
        ("checksums and feeds are never builds", pick(a("SHA256SUMS", "appcast.xml", "G.sha256"), "linux", "x64"), None),
    ]
    failed = 0
    for name, got, want in cases:
        ok = got == want
        failed += not ok
        print(f"{'ok' if ok else 'FAILED'}: {name}" + ("" if ok else f" (got {got!r}, want {want!r})"))
    # The folder check itself, on made-up folders: a good one passes, and each kind of drift fails.
    import tempfile
    exe = b"MZ" + b"\0" * 62
    elf = b"\x7fELF\x02\x01\x01" + b"\0" * 11 + b"\x3e\x00" + b"\0" * 44
    profile = json.dumps({"repo": REPO, "start": {"program": [WINDOWS_EXE, LINUX_PROGRAM]},
                          "prepare": {"program": [WINDOWS_EXE, LINUX_PROGRAM]}}).encode()

    def make(folder, linux_name="Virtual-On-Cyber-Troopers-Recomp-v9.9.9-Linux-x64.tar.gz", mode=0o755, sums=True, linux_program=elf):
        (folder / WINDOWS_EXE).write_bytes(exe)
        with zipfile.ZipFile(folder / "Virtual-On-Cyber-Troopers-Recomp-v9.9.9-Windows-x64.zip", "w") as z:
            z.writestr(WINDOWS_EXE, exe)
            z.writestr(PROFILE, profile)
        with tarfile.open(folder / linux_name, "w:gz" if linux_name.endswith("gz") else "w:xz") as t:
            for n, d, m in ((LINUX_PROGRAM, linux_program, mode), (PROFILE, profile, 0o644)):
                i = tarfile.TarInfo(n)
                i.size, i.mode = len(d), m
                t.addfile(i, io.BytesIO(d))
        if sums:
            names = sorted(p.name for p in folder.iterdir())
            (folder / "SHA256SUMS").write_text("".join(f"{sha256(folder / n)}  {n}\n" for n in names), encoding="ascii")

    folder_cases = [
        ("a good folder passes", {}, None),
        ("a .tar.xz Linux package fails", {"linux_name": "Virtual-On-Cyber-Troopers-Recomp-v9.9.9-Linux-x64.tar.xz"}, "not a file this release makes"),
        ("a Linux program without its run bit fails", {"mode": 0o644}, "isn't executable"),
        ("a Windows program in the Linux package fails", {"linux_program": exe}, "isn't an x86-64 Linux program"),
        ("no SHA256SUMS fails", {"sums": False}, "no SHA256SUMS"),
    ]
    for name, kw, want in folder_cases:
        with tempfile.TemporaryDirectory() as tmp:
            make(Path(tmp), **kw)
            try:
                check_folder(tmp, "9.9.9", {"windows", "linux"}, report=lambda s: None)
                got = None
            except Problem as exc:
                got = str(exc)
        ok = (got is None) if want is None else (got is not None and want in got)
        failed += not ok
        print(f"{'ok' if ok else 'FAILED'}: {name}" + ("" if ok else f" (got {got!r})"))
    with tempfile.TemporaryDirectory() as tmp:
        make(Path(tmp))
        (Path(tmp) / "SHA256SUMS").write_text((Path(tmp) / "SHA256SUMS").read_text().replace("0", "1", 1))
        try:
            check_folder(tmp, "9.9.9", {"windows", "linux"}, report=lambda s: None)
            got = None
        except Problem as exc:
            got = str(exc)
        ok = got is not None and "checksum" in got
        failed += not ok
        print(f"{'ok' if ok else 'FAILED'}: a wrong checksum fails" + ("" if ok else f" (got {got!r})"))
    with tempfile.TemporaryDirectory() as tmp:
        make(Path(tmp))
        (Path(tmp) / "Virtual-On-Cyber-Troopers-Recomp-v9.9.9-Linux-x64.tar.gz").write_bytes(b"not a tarball")
        names = sorted(p.name for p in Path(tmp).iterdir() if p.name != "SHA256SUMS")
        (Path(tmp) / "SHA256SUMS").write_text("".join(f"{sha256(Path(tmp) / n)}  {n}\n" for n in names))
        try:
            check_folder(tmp, "9.9.9", {"windows", "linux"}, report=lambda s: None)
            got = None
        except Problem as exc:
            got = str(exc)
        ok = got is not None and "not a valid .tar.gz" in got
        failed += not ok
        print(f"{'ok' if ok else 'FAILED'}: a broken archive fails" + ("" if ok else f" (got {got!r})"))
    return 1 if failed else 0


# ---- the live catalog: reported apart from the local result ----

def fetch_json(url):
    request = urllib.request.Request(url, headers={"User-Agent": "release-check/1.0", "Accept": "application/json"})
    with urllib.request.urlopen(request, timeout=60) as response:
        return json.load(response)


def live(folder):
    data = fetch_json(CATALOG)
    apps = data["apps"] if isinstance(data, dict) else data
    entry = next((g for g in apps if str(g.get("repo", "")).lower() == REPO.lower()), None)
    if entry is None:
        print(f"live: {REPO} isn't in {CATALOG}")
        return 3
    assets_field = entry.get("assets") or {}
    systems = entry.get("systems") or []
    print(f"live: {CATALOG} (updated {data.get('updated') if isinstance(data, dict) else '?'}): id {entry.get('id')}, "
          f"tag {entry.get('tag')}, linux_tag {entry.get('linux_tag')}, systems {systems}, assets {assets_field}")
    status = 0
    for os_ in ("windows", "linux"):
        recorded, now = SELECTORS.get(os_), assets_field.get(os_)
        if recorded != now:
            print(f"live: assets.{os_} is {now!r}, this check records {recorded!r}: update SELECTORS")
            status = 3
    if folder:
        names = sorted(p.name for p in Path(folder).iterdir() if p.is_file())
        source = f"the folder {folder}"
    else:
        release = fetch_json(f"https://api.github.com/repos/{REPO}/releases/latest")
        names = [x["name"] for x in release.get("assets", [])]
        source = f"the latest release {release.get('tag_name')}"
    files = [Asset(n) for n in names]
    for os_, arch in TARGETS:
        got, how, _ = selected(files, os_, arch, assets_field.get(os_), systems)
        has_any = any(says_os(n, os_) and kind(n) for n in names)
        print(f"live: {os_}-{arch} in {source}, by {how}: " + (got.name if got else "nothing"))
        if got is None and has_any:
            print(f"live: MISMATCH: {source} has a {os_} file the catalog's pattern doesn't select")
            status = 3
    return status


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("folder", nargs="?", type=Path)
    parser.add_argument("--systems", default="windows,linux", help="the systems this build made (default: both)")
    parser.add_argument("--version", help="the release's version (default: the VERSION file)")
    parser.add_argument("--self-test", action="store_true")
    parser.add_argument("--live", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        return self_test()
    if args.live:
        return live(args.folder)
    if not args.folder:
        parser.error("give the release folder")
    version = args.version or (Path(__file__).resolve().parent.parent / "VERSION").read_text(encoding="ascii").strip()
    systems = {s for s in args.systems.split(",") if s}
    if not systems <= {"windows", "linux"}:
        parser.error("--systems: windows, linux or both")
    try:
        check_folder(args.folder, version, systems)
    except Problem as exc:
        print(f"release check: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
