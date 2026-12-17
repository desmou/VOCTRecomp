#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Build the launchers: one program for Windows and one for Linux, each carrying the port's sources and building the game from a disc.

    python launcher/package.py                (with the build tools on PATH: clang++, windres, zlib)
    python launcher/package.py --system linux (the Linux launcher alone; --system windows, the Windows one)

What goes into the program is the files git tracks here (as they are in the working tree) that a
player's build or the Read me button needs: scripts/, tools/dev.py, games/, satrecomp/ (without its
Android part), launcher/, docs/ and the documents at the top. Nothing made from a game can be among
them: git ignores those, tools/audit.sh checks the tracked files, and this script refuses the file
types again. The result is written to dist/<version>-<sixteen digits of the sources' hash>/: the
Windows program, and for RecompLauncher a zip of it with recomplauncher.json beside it; and the Linux
program in a tarball with recomplauncher.json beside it, for players and for RecompLauncher alike
(docs/LAUNCHER.md).

The Linux program is made with the same clang (on Windows, a cross-compiler for Linux is what clang is
anyway), with the system root, SDL 3 and zlib of the Linux build-tool pack, the one a player's Linux
setup uses (scripts/prepare_linux.sh: downloaded once, pinned by its SHA-256, and only its system root and
libraries are unpacked), and Dear ImGui and the Inter typeface, pinned as the toolkit's launcher pins them.
It runs on glibc 2.35 (Ubuntu 22.04, SteamOS 3) and newer, and needs no library the system lacks: SDL opens
X11, Wayland and the sound system's libraries itself, if they are there.

The packaging steps (a zip of sources as a resource, checked again in the linked program) follow
those of Command Mission Recomp (github.com/desmou/MMXCMRecomp, GPL-3.0-only), by the same
maintainer.
"""
import argparse
import base64
from concurrent.futures import ThreadPoolExecutor
import gzip
import hashlib
import io
import json
import os
from pathlib import Path, PurePosixPath
import re
import shutil
import stat
import struct
import subprocess
import sys
import tarfile
import tempfile
import urllib.request
import zipfile

ROOT = Path(__file__).resolve().parents[1]
sys.dont_write_bytecode = True
sys.path[:0] = [str(ROOT / "launcher"), str(ROOT / "scripts")]
import launcher_icon  # noqa: E402
import build_game  # noqa: E402  (what a player's build is made from: SOURCES)
import release_check  # noqa: E402  (what RecompLauncher picks from a release, and each file checked)

WINDOWS_EXE = "Virtual-On-Cyber-Troopers-Recomp-Windows-x64.exe"
LINUX_PROGRAM = "Virtual-On-Cyber-Troopers-Recomp-Linux-x64"
PROFILE = "recomplauncher.json"  # (what RecompLauncher reads: it goes beside the program in the release zip)
FOLDERS = ("scripts/", "games/", "satrecomp/", "launcher/", "docs/")
FILES = {"tools/dev.py", "README.md", "LICENSE", "THIRD_PARTY_NOTICES.md", "CHANGELOG.md", "CONTRIBUTING.md", "VERSION"}
LEFT_OUT = ("satrecomp/android/",)
# Never in a launcher, whatever git tracks: disc images, saves, memory and block dumps, archives, programs
REFUSED = {".cue", ".bin", ".iso", ".chd", ".img", ".ccd", ".mds", ".mdf", ".sav", ".bkr", ".srm", ".state", ".zip", ".7z",
           ".rar", ".exe", ".dll", ".o", ".obj", ".a"}
LAUNCHER_SOURCES = ("LauncherWin.cpp", "LauncherView.cpp", "LauncherView.h", "WindowsBundle.cpp", "WindowsBundle.h",
                    "WindowsInstall.cpp", "WindowsInstall.h", "WindowsUpdates.cpp", "WindowsUpdates.h")
LINUX_SOURCES = ("LauncherLinux.cpp", "LinuxView.cpp", "LinuxView.h", "LinuxBundle.cpp", "LinuxBundle.h")
# The launcher's own updates (launcher/WindowsUpdates.cpp): WinSparkle, pinned as Command Mission Recomp pins it, and
# the feed each release carries (launcher/appcast.py), checked with the public key in launcher/update-key.pub. Without
# that file the launcher is built without updates.
WINSPARKLE = ("https://github.com/vslavik/winsparkle/releases/download/v0.9.4/WinSparkle-0.9.4.zip",
              "6037df37fc263bd1650a1c4949681a9d40ffe991d01f35892a406cb5d103c976", "WinSparkle-0.9.4/")
FEED = "https://github.com/desmou/VOCTRecomp/releases/latest/download/appcast.xml"
# The Linux launcher's makings: the Linux build-tool pack (as scripts/prepare_linux.sh pins it: its system root, SDL 3 and
# zlib), and Dear ImGui and Inter as satrecomp/recomp-common/launcher/launcher.cmake pins them
LINUX_PACK = ("https://github.com/TechnicallyComputers/retcomm-toolchains/releases/download/v1.0.14/cmake-clang-v1-linux-x64.zip",
              "597c8d343a3cf02ba6f6b2ae7cf6fe2fef125dde8feff62a144e8dd3da3d484e")
IMGUI = ("https://github.com/ocornut/imgui/archive/refs/tags/v1.92.9b.tar.gz",
         "21d8a0a565e85dce943e375db00812c2f3f0ab21f3f0f7964e364a63422d7f99", "imgui-1.92.9b/")
INTER = ("https://github.com/rsms/inter/releases/download/v4.1/Inter-4.1.zip",
         "9883fdd4a49d4fb66bd8177ba6625ef9a64aa45899767dde3d36aa425756b11e")
LINUX_TAIL = b"VOCTSRC1"  # (after the sources' zip and its size: LinuxBundle.cpp reads them back from the program's end)
UPDATE_KEY = "launcher/update-key.pub"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def carried(name):
    return (name in FILES or name.startswith(FOLDERS)) and not name.startswith(LEFT_OUT)


def sources(root):
    """The files a launcher carries, by name: git's list of this tree, or of a source archive every file there."""
    if (root / ".git").exists():
        listed = subprocess.check_output(["git", "-C", str(root), "ls-files", "-z"]).split(b"\0")
        names = sorted(os.fsdecode(name) for name in listed if name)
    else:
        names = sorted(path.relative_to(root).as_posix() for path in root.rglob("*") if path.is_file())
    found = {}
    for name in names:
        if not carried(name):
            continue
        path = PurePosixPath(name)
        if not re.fullmatch(r"[A-Za-z0-9._/+-]+", name) or ".." in path.parts or path.suffix.lower() in REFUSED:
            raise ValueError(f"Not a file for a launcher: {name}")
        file = root / name
        if file.is_symlink() or not file.is_file():
            raise ValueError(f"Expected a regular file: {name}")
        data = file.read_bytes()
        if len(data) > 2 << 20:
            raise ValueError(f"Too large for a source file: {name}")
        found[name] = data
    for needed in ("scripts/build_game.py", "scripts/prepare_windows.ps1", "scripts/prepare_linux.sh", "tools/dev.py",
                   "satrecomp/COMMIT", f"games/{build_game.GAME}/game.cfg", "README.md", "LICENSE", "VERSION",
                   *("launcher/" + name for name in LAUNCHER_SOURCES + LINUX_SOURCES)):
        if needed not in found:
            raise ValueError(f"Missing from the sources (is it tracked by git?): {needed}")
    return found


def runtime_revision(source):
    """Names what a player's build is made from: with any of it changed, the launcher builds the game again."""
    def input_of_a_build(name):
        return name in ("scripts/prepare_windows.ps1", "scripts/prepare_linux.sh") or any(
            name == entry or name.startswith(entry + "/") for entry in build_game.SOURCES)
    digest = hashlib.sha256()
    for name in sorted(n for n in source if input_of_a_build(n)):
        digest.update(name.encode() + b"\0" + hashlib.sha256(source[name]).digest())
    return digest.hexdigest()[:16]


def game_cfg(source):
    values = {}
    for raw in source[f"games/{build_game.GAME}/game.cfg"].decode("utf-8").splitlines():
        line = raw.split("#", 1)[0]
        if "=" in line:
            key, value = line.split("=", 1)
            values[key.strip()] = value.strip()
    return values


def check_windows_launcher(binary):
    if binary[:2] != b"MZ" or len(binary) < 64:
        raise ValueError("Expected a Windows executable")
    pe = struct.unpack_from("<I", binary, 60)[0]
    if (len(binary) < pe + 94 or binary[pe:pe+4] != b"PE\0\0"
            or struct.unpack_from("<H", binary, pe + 4)[0] != 0x8664
            or struct.unpack_from("<H", binary, pe + 24)[0] != 0x20b
            or struct.unpack_from("<H", binary, pe + 92)[0] != 2):
        raise ValueError("Expected a 64-bit x86 Windows GUI launcher")


def windows_resources(binary, resource_type=10):
    """Read a numbered resource type directly from the x64 PE (10 selects RCDATA)."""
    check_windows_launcher(binary)
    pe = struct.unpack_from("<I", binary, 60)[0]
    sections = struct.unpack_from("<H", binary, pe + 6)[0]
    optional_size = struct.unpack_from("<H", binary, pe + 20)[0]
    table_rva, table_size = struct.unpack_from("<II", binary, pe + 24 + 128)

    def file_offset(rva, size):
        for i in range(sections):
            header = pe + 24 + optional_size + 40 * i
            address, raw_size, offset = struct.unpack_from("<III", binary, header + 12)
            delta = rva - address
            if 0 <= delta <= raw_size - size and offset + delta + size <= len(binary):
                return offset + delta
        raise ValueError("Invalid PE resource address")
    base = file_offset(table_rva, table_size)

    def children(offset):
        if not 0 <= offset <= table_size - 16:
            raise ValueError("Invalid PE resource directory")
        named, ids = struct.unpack_from("<HH", binary, base + offset + 12)
        first = offset + 16
        if first + 8 * (named + ids) > table_size:
            raise ValueError("Invalid PE resource count")
        return dict(struct.iter_unpack("<II", binary[base + first:base + first + 8 * (named + ids)]))
    subtree = 1 << 31
    root = children(0).get(resource_type, 0)
    if not root & subtree:
        raise ValueError("Missing launcher resource directory")
    result = {}
    for key, entry in children(root ^ subtree).items():
        if not entry & subtree:
            raise ValueError("Invalid launcher resource")
        leaves = list(children(entry ^ subtree).values())
        if len(leaves) != 1 or leaves[0] > table_size - 16:
            raise ValueError("Invalid launcher resource variant")
        rva, size = struct.unpack_from("<II", binary, base + leaves[0])
        start = file_offset(rva, size)
        result[key] = binary[start:start + size]
    return result


def launcher_profile(root, source):
    """recomplauncher.json, refused if it no longer names these programs or the folder this build is made in."""
    data = (root / PROFILE).read_bytes()
    profile = json.loads(data)
    region = "{data}/Installations/" + runtime_revision(source) + "/" + game_cfg(source)["disc_product"] + "/"
    # (one list for both systems: the game's own file is named differently on each, and `ready` is written after it)
    done = [region + "ready"]
    programs = [WINDOWS_EXE, LINUX_PROGRAM]
    if profile["start"]["program"] != programs or profile["prepare"]["program"] != programs or profile["prepare"]["done"] != done:
        raise ValueError(f"{PROFILE} is behind this build: its start and prepare program must be {json.dumps(programs)}, "
                         f"and its prepare.done {json.dumps(done)}")
    return data


def write_archive(target, files):
    """A zip that is the same bytes for the same files: sorted, one fixed date, nothing after its last record."""
    with zipfile.ZipFile(target, "x") as archive:
        for name, data in sorted(files.items()):
            item = zipfile.ZipInfo(name, (2000, 1, 1, 0, 0, 0))
            item.create_system = 3
            item.external_attr = (stat.S_IFREG | 0o644) << 16
            item.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(item, data)
    with zipfile.ZipFile(target) as archive:
        if sorted(archive.namelist()) != sorted(files):
            raise ValueError("Archive contents differ from the file list")
        for name, data in files.items():
            if archive.read(name) != data:
                raise ValueError(f"Archive verification failed: {name}")


def tools(given):
    """The C++ compiler, its resource compiler, and where zlib is."""
    pack = os.environ.get("RETCOMM_TOOLCHAIN_DIR")
    cxx = given or shutil.which("clang++") or (pack and str(Path(pack) / "bin/clang++.exe"))
    if not cxx or not Path(cxx).is_file():
        raise ValueError("No clang++: put the build tools on PATH (the cmake-clang-v1 pack's env script), or give --cxx")
    cxx = Path(cxx)
    for name in ("x86_64-w64-mingw32-windres", "llvm-windres", "windres"):
        windres = shutil.which(name, path=str(cxx.parent)) or shutil.which(name)
        if windres:
            break
    else:
        raise ValueError("No windres beside the compiler: use an LLVM-MinGW toolchain")
    zlib = os.environ.get("ZLIB_ROOT") or (pack and str(Path(pack) / "deps"))
    if zlib and (Path(zlib) / "lib/libz.a").is_file():
        return cxx, Path(windres), [f"-I{Path(zlib) / 'include'}"], [str(Path(zlib) / "lib/libz.a")]
    return cxx, Path(windres), [], ["-lz"]


def cache_folder():
    return Path(os.environ.get("VOCT_UPDATE_TOOLS") or Path.home() / ".cache/virtual-on-cyber-troopers-recomp/update-tools")


def file_sha(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def cached(url, digest, name=None):
    """A pinned download, kept once in a cache and checked against its SHA-256 every time."""
    cache = cache_folder()
    path = cache / (name or url.rsplit("/", 1)[1])
    if not path.is_file():
        cache.mkdir(parents=True, exist_ok=True)
        pending = path.with_name(path.name + ".part")
        request = urllib.request.Request(url, headers={"User-Agent": "package.py"})
        with urllib.request.urlopen(request, timeout=90) as response, pending.open("wb") as out:
            shutil.copyfileobj(response, out)
        pending.replace(path)
    if file_sha(path) != digest:
        raise ValueError(f"{path} is not the pinned file (SHA-256 {digest}): delete it to download it again")
    return path


def winsparkle():
    """The pinned WinSparkle archive."""
    url, digest, _ = WINSPARKLE
    return cached(url, digest)


def build_number(version):
    """WinSparkle's version to compare: 0.1.2 is 102, 1.4.10 is 10410."""
    major, minor, patch = (int(n) for n in version.split("."))
    if minor > 99 or patch > 99:
        raise ValueError("VERSION: a minor or patch number over 99 does not fit the update feed's build number")
    return major * 10000 + minor * 100 + patch


def update_key(source, given):
    """The update feed's public key (base64 of 32 bytes), or none: a launcher without updates."""
    key = given if given is not None else source.get(UPDATE_KEY, b"").decode("ascii").strip()
    if key and len(base64.b64decode(key, validate=True)) != 32:
        raise ValueError(f"{UPDATE_KEY}: not the base64 of an Ed25519 public key")
    return key


def text(value):
    """A C++ wide string literal of a text."""
    return "L" + json.dumps(value, ensure_ascii=True)


def windows_launcher(source, work, cxx, key, feed):
    cxx, windres, zlib_include, zlib_library = tools(cxx)
    version = source["VERSION"].decode("ascii").strip()
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version):
        raise ValueError("VERSION must be three numbers, as in 0.1.0")
    cfg = game_cfg(source)
    for name in LAUNCHER_SOURCES:
        (work / name).write_bytes(source["launcher/" + name])
    support = work / "support.zip"
    write_archive(support, source)
    support_hash = sha(support.read_bytes())
    revision = runtime_revision(source)
    icon_file, icon_images = launcher_icon.windows_icon()
    (work / "launcher.ico").write_bytes(icon_file)
    _, _, top = WINSPARKLE
    with zipfile.ZipFile(winsparkle()) as archive:
        for name in ("include/winsparkle.h", "include/winsparkle-version.h", "x64/Release/WinSparkle.lib"):
            (work / Path(name).name).write_bytes(archive.read(top + name))
        updater = archive.read(top + "x64/Release/WinSparkle.dll")
        license_text = (b"WinSparkle (github.com/vslavik/winsparkle), the launcher's updater\r\n\r\n" + archive.read(top + "COPYING") +
                        b"\r\n\r\nIts expat library\r\n\r\n" + archive.read(top + "COPYING.expat"))
    (work / "WinSparkle.dll").write_bytes(updater)
    (work / "WinSparkle-license.txt").write_bytes(license_text)
    (work / "bundle.rc").write_text('1 ICON "launcher.ico"\n201 RCDATA "support.zip"\n202 RCDATA "WinSparkle.dll"\n'
                                    '203 RCDATA "WinSparkle-license.txt"\n', encoding="ascii")
    subprocess.run([str(windres), "-i", "bundle.rc", "-o", "bundle.o"], cwd=work, check=True)
    product = cfg["disc_product"]
    if not re.fullmatch(r"[A-Za-z0-9-]+", product):
        raise ValueError("game.cfg: disc_product is not a name for a folder")
    (work / "channel.h").write_text(
        f'// Written by launcher/package.py\n'
        f'#define VOCT_VERSION_W L"{version}"\n'
        f'#define VOCT_BUILD_W L"{build_number(version)}"\n'
        f'#define VOCT_FEED {json.dumps(feed if key else "")}\n'
        f'#define VOCT_KEY {json.dumps(key)}\n'
        f'#define VOCT_SUPPORT_SHA_W L"{support_hash}"\n'
        f'#define VOCT_RUNTIME_ID_W L"{revision}"\n'
        f'#define VOCT_DISC_PRODUCT "{product}"\n'
        f'#define VOCT_DISC_PRODUCT_W L"{product}"\n'
        f'#define VOCT_DISC_NAME_W {text(cfg["disc_name"])}\n'
        f'#define VOCT_DISCLAIMER_W {text(cfg["disclaimer"])}\n'
        f'#define VOCT_GAME_EXE_W {text(cfg["id"] + ".exe")}\n', encoding="ascii")
    filename = "launcher.exe"
    subprocess.run([str(cxx), "-std=c++20", "-Os", "-static", "-s", "-municode", "-mwindows", "-Wall", "-Wextra",
                    "-Wno-missing-field-initializers",
                    "-finput-charset=UTF-8", "-Wl,--no-insert-timestamp", "-Wl,--build-id=none", "-I.", *zlib_include,
                    "LauncherWin.cpp", "LauncherView.cpp", "WindowsBundle.cpp", "WindowsInstall.cpp", "WindowsUpdates.cpp",
                    "bundle.o", "-o", filename, *zlib_library, "-Wl,--delayload=WinSparkle.dll", "WinSparkle.lib", "-ldelayimp",
                    "-lcomdlg32", "-lshell32", "-lgdi32", "-lgdiplus", "-lcomctl32", "-ldwmapi", "-luxtheme", "-luser32",
                    "-ladvapi32", "-lole32", "-luuid", "-lshlwapi"], cwd=work, check=True)
    binary = (work / filename).read_bytes()
    if sorted(windows_resources(binary, 3).values()) != sorted(icon_images.values()):
        raise ValueError("The linked icon differs from the one drawn")
    if windows_resources(binary) != {201: support.read_bytes(), 202: updater, 203: license_text}:
        raise ValueError("The linked sources or updater differ from the ones packed")
    return binary, version, support_hash, revision


def linux_pack():
    """Of the Linux build-tool pack, what the Linux launcher is made with: its system root, SDL 3 and zlib, and clang's
    files for Linux. Unpacked once beside the pinned zip (or VOCT_LINUX_PACK: a pack already unpacked)."""
    given = os.environ.get("VOCT_LINUX_PACK")
    if given:
        return Path(given)
    url, digest = LINUX_PACK
    folder = cache_folder() / f"linux-pack-{digest[:16]}"
    if (folder / "unpacked.txt").is_file():
        return folder
    archive = cached(url, digest)
    stage = folder.with_name(folder.name + ".part")
    shutil.rmtree(stage, ignore_errors=True)
    wanted = re.compile(r"(sysroot|deps)/.+|lib/clang/\d+/(include/.+|lib/x86_64-unknown-linux-gnu/"
                        r"(libclang_rt\.builtins\.a|clang_rt\.crt(begin|end)\.o))")
    with zipfile.ZipFile(archive) as pack:
        for item in pack.infolist():
            if not item.is_dir() and wanted.fullmatch(item.filename):
                pack.extract(item, stage)
    (stage / "unpacked.txt").write_text("complete\n", encoding="ascii")
    shutil.rmtree(folder, ignore_errors=True)
    stage.rename(folder)
    return folder


def c_array(name, data):
    lines = [f"extern const unsigned char {name}[] = {{"]
    for start in range(0, len(data), 24):
        lines.append(",".join(str(b) for b in data[start:start + 24]) + ",")
    lines.append(f"}};\nextern const unsigned long {name}_size = {len(data)};\n")
    return "\n".join(lines)


def glibc_needed(binary):
    """The newest glibc version an ELF program asks for."""
    found = {tuple(int(n) for n in m.split(b".")) for m in re.findall(rb"GLIBC_(\d+(?:\.\d+)+)\0", binary)}
    return max(found) if found else (0,)


def linux_launcher(source, work, cxx, support, support_hash, revision, version):
    pack = linux_pack()
    sysroot = pack / "sysroot"
    clang_files = sorted((pack / "lib/clang").iterdir())[-1]
    host_pack = os.environ.get("RETCOMM_TOOLCHAIN_DIR")
    cxx = cxx or shutil.which("clang++") or (host_pack and str(Path(host_pack) / "bin/clang++"))
    if not cxx:
        raise ValueError("No clang++: put the build tools on PATH (the cmake-clang-v1 pack's env script), or give --cxx")
    cfg = game_cfg(source)
    for name in LINUX_SOURCES:
        (work / name).write_bytes(source["launcher/" + name])
    url, digest, top = IMGUI
    imgui = work / "imgui"
    with tarfile.open(cached(url, digest), "r:gz") as archive:
        imgui_license = archive.extractfile(top + "LICENSE.txt").read().decode("utf-8")
        for name in ("imgui.cpp", "imgui_draw.cpp", "imgui_tables.cpp", "imgui_widgets.cpp", "imgui.h", "imgui_internal.h",
                     "imconfig.h", "imstb_rectpack.h", "imstb_textedit.h", "imstb_truetype.h",
                     "backends/imgui_impl_sdl3.cpp", "backends/imgui_impl_sdl3.h", "backends/imgui_impl_sdlrenderer3.cpp",
                     "backends/imgui_impl_sdlrenderer3.h"):
            target = imgui / Path(name).name
            target.parent.mkdir(exist_ok=True)
            target.write_bytes(archive.extractfile(top + name).read())
    url, digest = INTER
    with zipfile.ZipFile(cached(url, digest)) as archive:
        fonts = {variable: archive.read(f"extras/ttf/{face}.ttf") for variable, face in
                 (("font_regular", "Inter-Regular"), ("font_bold", "Inter-Bold"), ("font_title", "Inter-BlackItalic"),
                  ("font_medium", "Inter-Medium"))}
        inter_license = archive.read("LICENSE.txt").decode("utf-8")
    assets = {**fonts, "launcher_icon_png": launcher_icon.png(256)}
    (work / "linux_assets.h").write_text(
        "// Written by launcher/package.py: the Inter typeface (SIL Open Font License 1.1) and the launcher's icon\n#pragma once\n" +
        "".join(f"extern const unsigned char {n}[];\nextern const unsigned long {n}_size;\n" for n in assets), encoding="ascii")
    (work / "linux_assets.cpp").write_text('#include "linux_assets.h"\n' + "".join(c_array(n, d) for n, d in assets.items()),
                                           encoding="ascii")
    product = cfg["disc_product"]
    (work / "channel.h").write_text(
        f'// Written by launcher/package.py\n'
        f'#define VOCT_VERSION "{version}"\n'
        f'#define VOCT_SUPPORT_SHA "{support_hash}"\n'
        f'#define VOCT_RUNTIME_ID "{revision}"\n'
        f'#define VOCT_DISC_PRODUCT "{product}"\n'
        f'#define VOCT_DISC_NAME {json.dumps(cfg["disc_name"])}\n'
        f'#define VOCT_DISCLAIMER {json.dumps(cfg["disclaimer"])}\n'
        f'#define VOCT_GAME_EXE {json.dumps(cfg["id"])}\n', encoding="ascii")
    target = ["--target=x86_64-unknown-linux-gnu", f"--sysroot={sysroot}", "-resource-dir", str(clang_files)]
    includes = ["-isystem", str(sysroot / "usr/include/c++/12"), "-isystem", str(sysroot / "usr/include/x86_64-linux-gnu/c++/12"),
                "-I.", "-Iimgui", f"-I{pack / 'deps/include'}"]
    common = [str(cxx), *target, *includes, "-std=c++20", "-O2", "-DNDEBUG", "-fPIE", "-ffunction-sections", "-fdata-sections",
              f"-ffile-prefix-map={work}=.", "-c"]
    own = ["-Wall", "-Wextra", "-Wno-missing-field-initializers", "-finput-charset=UTF-8"]
    units = [(name, own) for name in ("LauncherLinux.cpp", "LinuxView.cpp", "LinuxBundle.cpp")]
    units += [(f"imgui/{name}", []) for name in ("imgui.cpp", "imgui_draw.cpp", "imgui_tables.cpp", "imgui_widgets.cpp",
                                                   "imgui_impl_sdl3.cpp", "imgui_impl_sdlrenderer3.cpp")]
    units.append(("linux_assets.cpp", []))

    def build(unit):
        name, warnings = unit
        result = subprocess.run([*common, *warnings, name, "-o", name + ".o"], cwd=work, capture_output=True, text=True)
        if result.returncode:
            raise ValueError(f"{name} did not compile:\n{result.stdout}{result.stderr}")
        if warnings and (result.stdout or result.stderr):
            print(result.stdout + result.stderr, end="", file=sys.stderr)  # (the launcher's own warnings)
        return name + ".o"
    with ThreadPoolExecutor(max_workers=min(8, os.cpu_count() or 1)) as pool:
        objects = list(pool.map(build, units))
    subprocess.run([str(cxx), *target, "-fuse-ld=lld", "--rtlib=compiler-rt", "--unwindlib=libgcc",
                    f"-L{sysroot / 'usr/lib/gcc/x86_64-linux-gnu/12'}", "-pie", "-static-libstdc++", "-Wl,--gc-sections",
                    "-Wl,--build-id=none", "-s", *objects, str(pack / "deps/lib/libSDL3.a"), str(pack / "deps/lib/libz.a"), "-lm",
                    "-o", "launcher"], cwd=work, check=True)
    binary = (work / "launcher").read_bytes()
    if binary[:4] != b"\x7fELF" or binary[4] != 2 or struct.unpack_from("<H", binary, 18)[0] != 0x3E:
        raise ValueError("Expected a 64-bit x86 Linux program")
    if glibc_needed(binary) > (2, 35):
        raise ValueError(f"The Linux launcher asks for glibc {'.'.join(map(str, glibc_needed(binary)))}: more than 2.35")
    carried = support.read_bytes()
    program = binary + carried + struct.pack("<Q", len(carried)) + LINUX_TAIL
    # (the licenses of what is linked into the program, for the tarball beside it)
    zlib_header = (pack / "deps/include/zlib.h").read_text(encoding="utf-8", errors="replace")
    zlib_license = zlib_header[zlib_header.index("Copyright"):zlib_header.index("*/")].strip()
    sdl_license = (pack / "deps/share/licenses/SDL3/LICENSE.txt").read_text(encoding="utf-8")
    licenses = (f"{LINUX_PROGRAM} is Virtual On Cyber Troopers Recomp's Linux launcher (GPL-3.0-only: the LICENSE file of its sources, which it "
                "carries). Linked into it are the following, each under its own license.\n")
    for title, text in (("Dear ImGui 1.92.9b (github.com/ocornut/imgui)", imgui_license),
                        ("The Inter typeface 4.1 (github.com/rsms/inter)", inter_license),
                        ("SDL 3 (libsdl.org)", sdl_license), ("zlib (zlib.net)", zlib_license),
                        ("The C++ library: GCC's libstdc++, under the GPL with the GCC Runtime Library Exception", "")):
        licenses += f"\n\n==== {title} ====\n\n{text.strip()}\n" if text else f"\n\n==== {title} ====\n"
    # (read back as LinuxBundle.cpp reads it)
    size = struct.unpack_from("<Q", program, len(program) - 16)[0]
    if program[-8:] != LINUX_TAIL or program[len(program) - 16 - size:-16] != carried:
        raise ValueError("The Linux launcher's sources differ from the ones packed")
    return program, licenses.encode("utf-8")


def write_tarball(target, files):
    """A .tar.gz that is the same bytes for the same files: sorted, one fixed date, no owner. files: name to (data, mode)."""
    raw = io.BytesIO()
    with tarfile.open(fileobj=raw, mode="w", format=tarfile.USTAR_FORMAT) as tar:
        for name, (data, mode) in sorted(files.items()):
            item = tarfile.TarInfo(name)
            item.size, item.mode, item.mtime = len(data), mode, 946684800
            item.uid = item.gid = 0
            item.uname = item.gname = ""
            tar.addfile(item, io.BytesIO(data))
    with target.open("xb") as out, gzip.GzipFile(filename="", mode="wb", fileobj=out, mtime=0, compresslevel=9) as packed:
        packed.write(raw.getvalue())
    with tarfile.open(target, "r:gz") as tar:
        if sorted(tar.getnames()) != sorted(files):
            raise ValueError("Tarball contents differ from the file list")
        for name, (data, mode) in files.items():
            if tar.extractfile(name).read() != data or tar.getmember(name).mode != mode:
                raise ValueError(f"Tarball verification failed: {name}")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--cxx", help="the x64 LLVM-MinGW clang++ (default: the one on PATH)")
    parser.add_argument("--output", type=Path, default=ROOT / "dist")
    parser.add_argument("--check", action="store_true", help="list what a launcher would carry, and build nothing")
    parser.add_argument("--public-key", help=f"the update feed's public key, for a test (default: {UPDATE_KEY})")
    parser.add_argument("--feed", default=FEED, help="the update feed's address, for a test (default: the latest release's)")
    parser.add_argument("--system", choices=("windows", "linux", "both"), default="both",
                        help="which launchers to build (default: both)")
    args = parser.parse_args()
    source = sources(ROOT)
    profile = launcher_profile(ROOT, source)
    # (the Linux launcher finds its files by LINUX_TAIL, spelled out in LinuxBundle.cpp: a renamed copy must change both)
    if "{" + ", ".join(f"'{chr(c)}'" for c in LINUX_TAIL) + "}" not in source["launcher/LinuxBundle.cpp"].decode("utf-8"):
        raise ValueError(f"launcher/LinuxBundle.cpp does not look for {LINUX_TAIL.decode()}, which this script writes")
    if args.check:
        print(f"{len(source)} source files, {sum(map(len, source.values())) / 1e6:.1f} MB; a build is named {runtime_revision(source)}")
        return
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".pack-", dir=out) as tmp:
        work = Path(tmp)
        key = update_key(source, args.public_key)
        if not (args.feed.startswith("https://") or args.feed.startswith("http://127.0.0.1:")):
            raise ValueError("--feed: an https:// address, or http://127.0.0.1 for a test")
        version = source["VERSION"].decode("ascii").strip()
        if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", version):
            raise ValueError("VERSION must be three numbers, as in 0.1.0")
        result = work / "result"
        result.mkdir()
        made = []  # (the release's files, for SHA256SUMS)
        if args.system in ("windows", "both"):
            windows = work / "windows"
            windows.mkdir()
            binary, version, support_hash, revision = windows_launcher(source, windows, args.cxx, key, args.feed)
            (result / WINDOWS_EXE).write_bytes(binary)
            catalog_zip = f"Virtual-On-Cyber-Troopers-Recomp-v{version}-Windows-x64.zip"
            write_archive(result / catalog_zip, {WINDOWS_EXE: binary, PROFILE: profile})
            made += [WINDOWS_EXE, catalog_zip]
            print(f"Windows: {len(binary) / 1e6:.1f} MB; " + (f"updates from {args.feed}" if key else f"no updates (no {UPDATE_KEY})"))
        if args.system in ("linux", "both"):
            linux = work / "linux"
            linux.mkdir()
            support = linux / "support.zip"
            write_archive(support, source)
            support_hash, revision = sha(support.read_bytes()), runtime_revision(source)
            program, licenses = linux_launcher(source, linux, args.cxx if args.system == "linux" else None, support,
                                               support_hash, revision, version)
            tarball = f"Virtual-On-Cyber-Troopers-Recomp-v{version}-Linux-x64.tar.gz"
            write_tarball(result / tarball, {LINUX_PROGRAM: (program, 0o755), PROFILE: (profile, 0o644),
                                             "THIRD-PARTY-LICENSES.txt": (licenses, 0o644)})
            made.append(tarball)
            print(f"Linux: {len(program) / 1e6:.1f} MB")
        destination = out / f"{version}-{support_hash[:16]}"
        if destination.exists():
            shutil.rmtree(destination)
        (result / "SHA256SUMS").write_bytes("".join(f"{file_sha(result / name)}  {name}\n" for name in made).encode("ascii"))
        # What RecompLauncher would pick for each system, and each file as it is: before the folder is finished.
        systems = {"windows", "linux"} if args.system == "both" else {args.system}
        try:
            release_check.check_folder(result, version, systems)
        except release_check.Problem as exc:
            raise ValueError(f"the release check failed: {exc}")
        result.rename(destination)
    for name in made:
        print(destination / name)
    print(f"{len(source)} source files in each; version {version}, builds named {revision}")


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, subprocess.CalledProcessError) as exc:
        sys.exit(f"package: {exc}")
