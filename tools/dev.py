#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The steps of satrecomp/build.mk for a system without make (plain Windows).

  python tools/dev.py prepare                 all a fresh tree needs before playing: build, run the input
                                              recording so that the code it reaches is recorded, build again
                                              with that code translated, and build the launcher
  python tools/dev.py launcher                build the launcher and start it: your disc image, settings,
                                              controllers, Play
  python tools/dev.py build                   translate the block database to C++ and build the game
  python tools/dev.py run [-- ARGS]           run it (windowed)
  python tools/dev.py record [-- ARGS]        run it and add every block of code it reaches to the block database
  python tools/dev.py check [FRAMES] [MOVIE]  interpreter against translated code, and two runs alike

Options: --sr PATH   the toolkit (default: satrecomp, the copy in this repository). ../satrecomp builds
                     against a clone of the toolkit instead, into build/<game>-dev.
         --disc PATH your disc image (.cue, .chd or .iso). Otherwise the DISC environment variable,
                     DISC in local.mk, or the first image in disc/.

Needs cmake, ninja and a GCC or clang C++20 compiler on PATH, and SDL 3 and zlib where CMake finds
them. 'check' also needs a POSIX sh (Git Bash has one). ARGS go to the game as they are
(--headless --frames N --movie FILE --shot-every N:PREFIX --stats, and so on). The launcher's build
downloads SDL 3, Dear ImGui and a font.

On Windows the programs are linked with -static, so that the compiler's own libraries are not needed
beside them: where SDL 3 and zlib are static libraries too, they start from Explorer as they are.
"""
import argparse
import glob
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GAME = "virtualon"
# Blocks to translate: the game's own code (work RAM above the BIOS's area), as build.mk has it
GEN_REGIONS = ["--region", "00200000-00300000", "--region", "06002000-08000000"]
# The input recordings a fresh tree is prepared with, and how many frames each is run for
RECORDINGS = [("attract_arcade_versus.txt", 21400)]
# (Windows: no need of the compiler's runtime libraries beside the programs)
LINK = ["-DCMAKE_EXE_LINKER_FLAGS=-static"] if os.name == "nt" else []


def run(cmd, quiet=False, env=None):
    result = subprocess.run(cmd, cwd=ROOT, env=env, stdout=subprocess.DEVNULL if quiet else None)
    if result.returncode != 0:
        sys.exit(result.returncode)


def say(text):
    print(f"dev.py: {text}", flush=True)


def find_disc(given):
    if given:
        return given
    if os.environ.get("DISC"):
        return os.environ["DISC"]
    local = os.path.join(ROOT, "local.mk")
    if os.path.exists(local):
        with open(local, encoding="utf-8") as f:
            for line in f:
                m = re.match(r"\s*DISC\s*[:?]?=\s*(.+?)\s*$", line)
                if m:
                    return m.group(1).strip('"')
    for pattern in ("disc/*.cue", "disc/*.chd", "disc/*.iso"):
        found = sorted(glob.glob(os.path.join(ROOT, pattern)))
        if found:
            return found[0]
    sys.exit("dev.py: no disc image: give --disc PATH, set DISC (the environment, or local.mk), or put one in disc/")


class Build:
    def __init__(self, sr):
        self.sr = sr
        # (a build against a clone of the toolkit is kept apart from the usual one)
        self.dir = f"build/{GAME}" + ("" if sr == "satrecomp" else "-dev")
        self.work = f"work/{GAME}"
        self.gen = f"{self.work}/gen"
        self.blocks = f"{self.work}/blocks.txt"
        self.port = f"{self.dir}/{GAME}" + (".exe" if os.name == "nt" else "")
        self.front = f"{self.dir}/{GAME}-launcher" + (".exe" if os.name == "nt" else "")

    def cfg(self, *args):
        return subprocess.run([sys.executable, f"{self.sr}/tools/gamecfg.py", *args, GAME], cwd=ROOT, check=True,
                              capture_output=True, text=True).stdout.strip()

    def build(self):
        os.makedirs(os.path.join(ROOT, self.gen), exist_ok=True)
        run([sys.executable, f"{self.sr}/tools/gamecfg.py", "--header", f"{self.gen}/game_info.h", GAME])
        if os.path.exists(os.path.join(ROOT, self.blocks)):
            run([sys.executable, f"{self.sr}/tools/recomp.py", "--blocks", self.blocks, "--ops",
                 f"{self.sr}/machine/sh2_ops.h", "--out", self.gen, "--stops", self.cfg("sync_points"), *GEN_REGIONS])
        run(["cmake", "-S", self.sr, "-B", self.dir, "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release", f"-DGAME={GAME}",
             f"-DGAME_DIR={ROOT}/games/{GAME}".replace("\\", "/"), f"-DWORK_DIR={ROOT}/{self.work}".replace("\\", "/"),
             "-DSATRECOMP_REFERENCE=OFF", *LINK], quiet=True)
        run(["ninja", "-C", self.dir, GAME])

    def launcher(self):
        # (as build.mk's 'launcher': built beside the game, which it starts)
        version = ""
        if os.path.exists(os.path.join(ROOT, "VERSION")):
            with open(os.path.join(ROOT, "VERSION"), encoding="utf-8") as f:
                version = f.read().strip()
        top = ROOT.replace("\\", "/")
        run(["cmake", "-S", f"{self.sr}/launcher", "-B", f"{self.dir}/launcher", "-G", "Ninja",
             f"-DCMAKE_RUNTIME_OUTPUT_DIRECTORY={top}/{self.dir}", f"-DGAME_DIR={top}/games/{GAME}",
             f"-DGAME_NAME={self.cfg('name')}", f"-DGAME_EXE={GAME}", f"-DDISC_NAME={self.cfg('disc_name')}",
             f"-DDISC_PRODUCT={self.cfg('disc_product')}", f"-DDISC_VERSION={self.cfg('disc_version')}",
             f"-DAPP_ID={self.cfg('app_id')}", f"-DHOME_ENV={GAME.upper()}_HOME", f"-DDISCLAIMER={self.cfg('disclaimer')}",
             f"-DGAME_VERSION={version}", f"-DUPDATE_REPO={self.cfg('update_repo')}", *LINK], quiet=True)
        run(["cmake", "--build", f"{self.dir}/launcher"])

    def play(self, disc, extra):
        run([os.path.join(ROOT, self.port), "--disc", disc, "--backup", f"{self.work}/backup.bin", *extra])

    def check(self, disc, frames, movie):
        sh = shutil.which("sh") or shutil.which("bash")
        if not sh:
            sys.exit("dev.py: 'check' runs the toolkit's check.sh, which needs a POSIX sh on PATH (Git Bash has one)")
        if self.sr == "satrecomp":
            run([sh, "satrecomp/tools/sync-toolkit.sh", "--check"])
        env = dict(os.environ, GAME=GAME, B=self.dir, DISC=disc, SR=self.sr)
        run([sh, f"{self.sr}/tools/check.sh", str(frames), movie], env=env)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--sr", default="satrecomp")
    parser.add_argument("--disc")
    parser.add_argument("command", choices=["prepare", "launcher", "build", "run", "record", "check"])
    parser.add_argument("rest", nargs="*")
    argv = sys.argv[1:]
    extra = []
    if "--" in argv:
        split = argv.index("--")
        argv, extra = argv[:split], argv[split + 1:]
    args = parser.parse_args(argv)
    build = Build(args.sr.rstrip("/\\"))

    if args.command == "prepare":
        disc = find_disc(args.disc)
        say("building (the game's code runs in the interpreter until it has been recorded)")
        build.build()
        for name, frames in RECORDINGS:
            say(f"recording the code that {name} reaches ({frames} frames, no window)")
            build.play(disc, ["--record-blocks", build.blocks, "--headless", "--frames", str(frames), "--movie",
                              f"games/{GAME}/movies/{name}"])
        say("building again, with that code translated")
        build.build()
        say("building the launcher")
        build.launcher()
        say(f"ready: 'python tools/dev.py launcher' starts {build.front}; 'python tools/dev.py run' starts the game itself")
    elif args.command == "launcher":
        build.build()
        build.launcher()
        run([os.path.join(ROOT, build.front), *extra])
    elif args.command == "build":
        build.build()
    elif args.command == "run":
        build.build()
        build.play(find_disc(args.disc), extra)
    elif args.command == "record":
        build.build()
        build.play(find_disc(args.disc), ["--record-blocks", build.blocks, "--stats", *extra])
    elif args.command == "check":
        build.build()
        frames = args.rest[0] if args.rest else "3000"
        movie = args.rest[1] if len(args.rest) > 1 else ""
        build.check(find_disc(args.disc), frames, movie)


if __name__ == "__main__":
    main()
