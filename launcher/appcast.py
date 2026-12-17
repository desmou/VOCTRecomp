#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""The launcher's update feed: a key to sign it with, and appcast.xml for a release.

    python launcher/appcast.py keygen PRIVATE_KEY_FILE
        makes the update key: the private half goes in PRIVATE_KEY_FILE (keep it out of this repository, and
        safe: whoever has it can sign an update every launcher installs), the public half in launcher/update-key.pub
    python launcher/appcast.py feed DIST_FOLDER PRIVATE_KEY_FILE [--notes launcher/notes-X.Y.Z.md] [--url BASE]
        writes DIST_FOLDER/appcast.xml for the launcher in that folder, signed, to upload with the release

The launchers check the newest release's appcast.xml (releases/latest/download/appcast.xml) once a day; WinSparkle
downloads the program it names and installs it only if the signature is the key's. Ed25519 is written out here
(RFC 8032), so making a release runs no program but Python.
"""
import argparse
import base64
import hashlib
import html
import os
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
PUBLIC = ROOT / "launcher/update-key.pub"
EXE = "Virtual-On-Cyber-Troopers-Recomp-Windows-x64.exe"
REPO = "https://github.com/desmou/VOCTRecomp"

# Ed25519, as RFC 8032 section 5.1 describes it
P = 2**255 - 19
L = 2**252 + 27742317777372353535851937790883648493
D = -121665 * pow(121666, P - 2, P) % P
SQRT_M1 = pow(2, (P - 1) // 4, P)


def _recover_x(y, sign):
    x2 = (y * y - 1) * pow(D * y * y + 1, P - 2, P) % P
    x = pow(x2, (P + 3) // 8, P)
    if (x * x - x2) % P:
        x = x * SQRT_M1 % P
    if (x * x - x2) % P:
        raise ValueError("not a point")
    return P - x if (x & 1) != sign else x


GY = 4 * pow(5, P - 2, P) % P
G = (_recover_x(GY, 0), GY, 1, _recover_x(GY, 0) * GY % P)


def _add(a, b):
    x1, y1, z1, t1 = a
    x2, y2, z2, t2 = b
    pa, pb = (y1 - x1) * (y2 - x2) % P, (y1 + x1) * (y2 + x2) % P
    c, dd = t1 * 2 * D * t2 % P, z1 * 2 * z2 % P
    e, f, g, h = pb - pa, dd - c, dd + c, pb + pa
    return e * f % P, g * h % P, f * g % P, e * h % P


def _mul(s, point):
    result = (0, 1, 1, 0)
    while s:
        if s & 1:
            result = _add(result, point)
        point = _add(point, point)
        s >>= 1
    return result


def _encode(point):
    x, y, z, _ = point
    zi = pow(z, P - 2, P)
    x, y = x * zi % P, y * zi % P
    return (y | ((x & 1) << 255)).to_bytes(32, "little")


def _secret(seed):
    h = hashlib.sha512(seed).digest()
    a = int.from_bytes(h[:32], "little")
    a &= (1 << 254) - 8
    a |= 1 << 254
    return a, h[32:]


def public_key(seed):
    return _encode(_mul(_secret(seed)[0], G))


def sign(seed, message):
    a, prefix = _secret(seed)
    public = _encode(_mul(a, G))
    r = int.from_bytes(hashlib.sha512(prefix + message).digest(), "little") % L
    big_r = _encode(_mul(r, G))
    k = int.from_bytes(hashlib.sha512(big_r + public + message).digest(), "little") % L
    return big_r + ((r + k * a) % L).to_bytes(32, "little")


def read_seed(path):
    seed = base64.b64decode(Path(path).read_text(encoding="ascii").strip(), validate=True)
    if len(seed) != 32:
        raise ValueError(f"{path}: not an update key made by `appcast.py keygen`")
    return seed


def keygen(args):
    target = Path(args.private_key).resolve()
    if target.exists():
        raise ValueError(f"{target} exists already: a new key would stop every installed launcher from updating")
    if ROOT in target.parents:
        raise ValueError("Keep the private key out of this repository")
    seed = os.urandom(32)
    target.parent.mkdir(parents=True, exist_ok=True)
    with open(target, "x", encoding="ascii") as out:
        out.write(base64.b64encode(seed).decode("ascii") + "\n")
    PUBLIC.write_text(base64.b64encode(public_key(seed)).decode("ascii") + "\n", encoding="ascii", newline="\n")
    print(f"private key: {target}\npublic key:  {PUBLIC} (commit it)")


def notes_html(path):
    """The release notes, as WinSparkle shows them: the paragraphs and bullets after the title (its first two lines)."""
    lines = Path(path).read_text(encoding="utf-8").splitlines()[2:]
    text = "\n".join(lines).strip()
    text = re.sub(r"\[([^\]]+)\]\([^)]+\)", r"\1", text)  # (links: their words)
    parts = []
    for block in re.split(r"\n\s*\n", text):
        items = [line[2:] for line in block.splitlines() if line.startswith("- ")]
        if items:
            parts.append("<ul>" + "".join(f"<li>{_inline(item)}</li>" for item in items) + "</ul>")
        else:
            parts.append(f"<p>{_inline(' '.join(block.split()))}</p>")
    return "".join(parts)


def _inline(text):
    text = html.escape(text, quote=False)
    text = re.sub(r"\*\*(.+?)\*\*", r"<b>\1</b>", text)
    text = re.sub(r"\*(.+?)\*", r"<i>\1</i>", text)
    return re.sub(r"`([^`]+)`", r"<code>\1</code>", text)


def feed(args):
    folder = Path(args.dist)
    exe = (folder / EXE).read_bytes()
    seed = read_seed(args.private_key)
    published = base64.b64decode(PUBLIC.read_text(encoding="ascii").strip(), validate=True)
    if public_key(seed) != published:
        raise ValueError(f"{args.private_key} is not the key of {PUBLIC}: the launchers would refuse this update")
    version = (ROOT / "VERSION").read_text(encoding="ascii").strip()
    sys.path.insert(0, str(ROOT / "launcher"))
    from package import build_number  # noqa: E402 (the same number the launcher is built with)
    build = build_number(version)
    url = args.url or f"{REPO}/releases/download/v{version}/{EXE}"
    notes = notes_html(args.notes or ROOT / f"launcher/notes-{version}.md")
    signature = base64.b64encode(sign(seed, exe)).decode("ascii")
    xml = f"""<?xml version="1.0" encoding="utf-8"?>
<rss xmlns:sparkle="http://www.andymatuschak.org/xml-namespaces/sparkle" version="2.0">
  <channel>
    <title>Virtual On: Cyber Troopers Recomp</title>
    <item>
      <title>Virtual On: Cyber Troopers Recomp {version}</title>
      <sparkle:version>{build}</sparkle:version>
      <sparkle:shortVersionString>{version}</sparkle:shortVersionString>
      <description>{html.escape(notes)}</description>
      <enclosure url="{html.escape(url)}" length="{len(exe)}" type="application/octet-stream" sparkle:os="windows-x64" sparkle:version="{build}" sparkle:shortVersionString="{version}" sparkle:edSignature="{signature}" />
    </item>
  </channel>
</rss>
"""
    (folder / "appcast.xml").write_text(xml, encoding="utf-8", newline="\n")
    print(folder / "appcast.xml")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    commands = parser.add_subparsers(dest="command", required=True)
    make = commands.add_parser("keygen", help="make the update key")
    make.add_argument("private_key")
    write = commands.add_parser("feed", help="write a release's appcast.xml")
    write.add_argument("dist")
    write.add_argument("private_key")
    write.add_argument("--notes", help="the release notes (default: launcher/notes-<VERSION>.md)")
    write.add_argument("--url", help="where the program is downloaded from (default: the release's)")
    args = parser.parse_args()
    (keygen if args.command == "keygen" else feed)(args)


if __name__ == "__main__":
    sys.dont_write_bytecode = True
    try:
        main()
    except (OSError, ValueError) as exc:
        sys.exit(f"appcast: {exc}")
