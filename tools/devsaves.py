#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Developer saves: the game at any arcade stage, in versus, or at the ending, without playing there.

  python tools/devsaves.py list                       every save there is to make, and which are made
  python tools/devsaves.py make [NAME ...]            make them (none named: every one)
  python tools/devsaves.py play NAME [-- ARGS]        start the game from one (made first if it is not);
                                                      ARGS go to the game (--widescreen, --fullscreen, ...)
  python tools/devsaves.py slots FOLDER NAME [...]    copy up to nine into the game's save state slots in
                                                      FOLDER (where the game's backup.bin is; the launcher's
                                                      is Data/saves): F6 and F7 choose a slot, F9 loads it.
                                                      A folder with no backup.bin is given the recording's
  python tools/devsaves.py saves [FOLDER]             make the game's own save file, with the first screen's
                                                      question answered (--twin: TWIN STICK for player 1,
                                                      or the control pad), and copy it to FOLDER

Options: --disc PATH  your disc image, as for tools/dev.py
         --force      (make) again, though the file is there
         --twin       (saves) player 1 answers TWIN STICK
         --replace    (saves) put the file in FOLDER though there is one: that one is kept beside it

A save here is one of the toolkit's save states (the menu's Save state and Load state), written by the
game itself in a run with no window: the input recordings in games/virtualon/movies/ played to the frame
where each stage's music starts (READY), or to the screen named. They replay the same every time (the
checks say so), so nothing in the game's memory has to be set by hand. The arcade stages come from the
second recording, which plays at time limit 60, match count 1 and enemy level easy, with VR.TEMJIN.

A save state holds the machine but not the backup memory, where the game made its save file at power on.
Loaded beside a save file without it, the game says "The file could not be saved successfully" at its next
save (the name entry, the options). So each recording's run keeps its save file too
(attract_arcade_versus.backup.bin, arcade_to_the_ending.backup.bin), and play gives the game a copy of it.

The files are made from the game, so they are kept in work/ (never committed): work/virtualon/devsaves/.
A state is promised only for the build that wrote it. When one is refused, make them again (--force).
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import dev  # noqa: E402

ROOT = dev.ROOT
OUT = os.path.join(ROOT, "work", dev.GAME, "devsaves")
SETUP = "games/virtualon/movies/attract_arcade_versus.txt"
ENDING = "games/virtualon/movies/arcade_to_the_ending.txt"

# name, what it is, the recording, the frame (where the playing CD track changes to the one named: logged
# over the recordings, docs/SOUNDTRACK.md)
SAVES = [
    ("title", "The title, after the first screen", SETUP, 4062),
    ("sound-test", "Options, the sound test", SETUP, 9900),
    ("versus", "Versus, VR.TEMJIN and VR.FEI-YEN in split screen, as the fight begins", SETUP, 18989),
    ("temjin", "Arcade, stage 1: VR.TEMJIN", ENDING, 2990),
    ("viper2", "Arcade, stage 2: VR.VIPER II", ENDING, 5654),
    ("dorkas", "Arcade, stage 3: VR.DORKAS", ENDING, 8768),
    ("belgdor", "Arcade, stage 4: VR.BELGDOR", ENDING, 11958),
    ("bal-bas-bow", "Arcade, stage 5: VR.BAL-BAS-BOW", ENDING, 16511),
    ("jaguarandi", "Arcade, after stage 5: VR.JAGUARANDI", ENDING, 20824),
    ("apharmd", "Arcade, stage 6: VR.APHARMD", ENDING, 26422),
    ("fei-yen", "Arcade, stage 7: VR.FEI-YEN", ENDING, 31066),
    ("raiden", "Arcade, stage 8: VR.RAIDEN, in space", ENDING, 34271),
    ("z-gradt", "Arcade, the last stage: VR.Z-GRADT", ENDING, 38016),
    ("ending", "The ending, with the staff credits", ENDING, 44694),
    ("name-entry", "The name entry, after the credits", ENDING, 50293),
]
BY_NAME = {save[0]: save for save in SAVES}

# What the first screen (CONTROL DEVICE SELECT) is answered with: Right picks TWIN STICK, Start answers.
# Player 2's word says nothing is in port 2 (the toolkit's kPadAbsent), as in the recordings.
ANSWER = {False: [(0, 0x0000), (200, 0x0800), (206, 0x0000)],
          True: [(0, 0x0000), (180, 0x8000), (186, 0x0000), (200, 0x0800), (206, 0x0000)]}
CONTROLLER_CHOICE = 0x0603A283  # (virtualon.h, kControllerChoice: 0 the pad, 5 the Twin Stick)


def say(text):
    print(f"devsaves.py: {text}", flush=True)


def stop(text):
    sys.exit(f"devsaves.py: {text}")


class Kit:
    def __init__(self, disc):
        self.disc = os.path.abspath(os.path.join(ROOT, dev.find_disc(disc)))  # (the game is run from a folder of its own)
        self.exe = os.path.join(ROOT, dev.Build("satrecomp").port)
        if not os.path.exists(self.exe):
            stop("the game is not built yet: python tools/dev.py prepare")
        os.makedirs(OUT, exist_ok=True)

    def path(self, name):
        return os.path.join(OUT, name + ".state")

    # The save file of the run a save came from (one for each recording)
    def backup(self, name):
        return os.path.join(OUT, os.path.splitext(os.path.basename(BY_NAME[name][2]))[0] + ".backup.bin")

    # A run of the game with no window, in a scratch folder of its own (so no save of the player's is read
    # or written): the recording played for `frames`, with `extra` given to the game
    def run(self, scratch, frames, movie, extra=()):
        cmd = [self.exe, "--disc", self.disc, "--headless", "--frames", str(frames), "--movie", movie,
               "--backup", os.path.join(scratch, "backup.bin"), *extra]
        done = subprocess.run(cmd, cwd=scratch, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                              errors="replace")
        if done.returncode != 0:
            stop("the game stopped with %d:\n%s" % (done.returncode, done.stdout[-2000:]))
        return done.stdout

    # The saves named, from one run of each recording that has any (a state is written at the start of its
    # frame, so the run goes two frames on)
    def make(self, names):
        for recording in (SETUP, ENDING):
            wanted = [BY_NAME[name] for name in names if BY_NAME[name][2] == recording]
            if not wanted:
                continue
            last = max(save[3] for save in wanted)
            say("%s: %s (%d frames)" % (os.path.basename(recording), ", ".join(save[0] for save in wanted), last + 2))
            with tempfile.TemporaryDirectory() as scratch:
                states = ",".join("%d:%s.state" % (save[3], save[0]) for save in wanted)
                self.run(scratch, last + 2, os.path.join(ROOT, recording), ["--state-save", states])
                for save in wanted:
                    made = os.path.join(scratch, save[0] + ".state")
                    if not os.path.exists(made):
                        stop("the game wrote no state for %s" % save[0])
                    shutil.move(made, self.path(save[0]))
                shutil.move(os.path.join(scratch, "backup.bin"), self.backup(wanted[0][0]))

    # The game's own save file, as the game writes it once the first screen is answered
    def saves(self, target, twin):
        with tempfile.TemporaryDirectory() as scratch:
            movie = os.path.join(scratch, "answer.txt")
            with open(movie, "w", encoding="utf-8") as f:
                f.write("# satrecomp input movie: frame pad1 pad2 (pressed bits, hex)\n")
                f.write("".join("%d %04X 0001\n" % (frame, pad) for frame, pad in ANSWER[twin]))
            self.run(scratch, 600, movie, ["--dump-ram", os.path.join(scratch, "ram_")])
            with open(os.path.join(scratch, "ram_high.bin"), "rb") as f:
                f.seek(CONTROLLER_CHOICE - 0x06000000)
                choice = f.read(1)[0]
            if choice != (5 if twin else 0):
                stop("the first screen was not answered as asked (the answer reads %d)" % choice)
            shutil.copyfile(os.path.join(scratch, "backup.bin"), target)


def listing():
    print("Saves (NAME):")
    for name, about, recording, frame in SAVES:
        made = "made" if os.path.exists(os.path.join(OUT, name + ".state")) else "    "
        print("  %-12s %s  %s (%s, frame %d)" % (name, made, about, os.path.basename(recording), frame))
    print("They are kept in " + OUT)


def check(names):
    for name in names:
        if name not in BY_NAME:
            stop("not a save's name: %s (see: python tools/devsaves.py list)" % name)


def make(kit, names, force=False):
    check(names)
    todo = [name for name in names if force or not os.path.exists(kit.path(name)) or not os.path.exists(kit.backup(name))]
    if todo:
        kit.make(todo)
    return [kit.path(name) for name in names]


def slots(kit, folder, names):
    if not os.path.isdir(folder):
        stop("no such folder: " + folder)
    if len(names) > 9:
        stop("there are nine slots")
    lines = []
    for slot, (name, source) in enumerate(zip(names, make(kit, names)), 1):
        shutil.copyfile(source, os.path.join(folder, "state%d.bin" % slot))
        lines.append("slot %d: %s" % (slot, name))
    with open(os.path.join(folder, "devsaves-slots.txt"), "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print("\n".join(lines))
    if not os.path.exists(os.path.join(folder, "backup.bin")):
        shutil.copyfile(kit.backup(names[0]), os.path.join(folder, "backup.bin"))
        say("there was no save file in the folder: it has the recording's now")
    say("in the game: F6 and F7 choose the slot, F9 loads it (or the menu that Esc opens)")


def saves(kit, folder, twin, replace):
    made = os.path.join(OUT, "backup.bin")
    kit.saves(made, twin)
    say("the game's save file, player 1 answered %s: %s" % ("TWIN STICK" if twin else "CONTROL PAD", made))
    if not folder:
        return
    if not os.path.isdir(folder):
        stop("no such folder: " + folder)
    target = os.path.join(folder, "backup.bin")
    if os.path.exists(target):
        if not replace:
            stop("there is a save file in that folder already (%s): --replace keeps it as backup.bin.before-devsaves" % target)
        kept = target + ".before-devsaves"
        if os.path.exists(kept):
            stop("a save file was kept there before, and would be lost: " + kept)
        shutil.move(target, kept)
        say("the save file that was there is kept as " + kept)
    shutil.copyfile(made, target)
    say("copied to " + target + ": the game no longer asks its first question")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--disc")
    parser.add_argument("--force", action="store_true")
    parser.add_argument("--twin", action="store_true")
    parser.add_argument("--replace", action="store_true")
    parser.add_argument("command", choices=["list", "make", "play", "slots", "saves"])
    parser.add_argument("rest", nargs="*")
    argv = sys.argv[1:]
    extra = []
    if "--" in argv:
        extra = argv[argv.index("--") + 1:]
        argv = argv[:argv.index("--")]
    args = parser.parse_args(argv)

    if args.command == "list":
        listing()
        return
    kit = Kit(args.disc)
    if args.command == "make":
        names = args.rest or [save[0] for save in SAVES]
        make(kit, names, args.force)
        say("%d made, in %s" % (len(names), OUT))
    elif args.command == "play":
        if len(args.rest) != 1:
            stop("play takes one name")
        state = make(kit, args.rest)[0]
        backup = os.path.join(OUT, "play-backup.bin")  # (a copy: what the game saves while playing is not kept)
        shutil.copyfile(kit.backup(args.rest[0]), backup)
        sys.exit(subprocess.run([kit.exe, "--disc", kit.disc, "--backup", backup, "--state-load", "0:" + state, *extra],
                                cwd=ROOT).returncode)
    elif args.command == "slots":
        if len(args.rest) < 2:
            stop("slots takes the folder and the names")
        slots(kit, args.rest[0], args.rest[1:])
    elif args.command == "saves":
        saves(kit, args.rest[0] if args.rest else None, args.twin, args.replace)


if __name__ == "__main__":
    main()
