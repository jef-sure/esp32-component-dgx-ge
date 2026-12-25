"""
The synthesizers in the packer: the project's (Pack.set_music_synth, add_music(synth=), a document's "synth") and a
song's own; the project's sets of instruments (add_music_set, a document's music/sets/). The synthesizers in the notes
themselves are tested in fm-synthesizer (test/host/test_synths.py there).
"""
import json
import os
import struct
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")
sys.path.insert(0, os.path.join(ROOT, "tools"))
from dgx_ge_pack import Pack  # noqa: E402
from dgx_ge_synth import synth_dir, synth_module  # noqa: E402

notes = synth_module("fm_synth_music")
failed = []


def check(ok, what):
    if not ok:
        failed.append(what)


def head(b):
    """version, channels, instruments, tempo, synth, tail (None for version 1)."""
    magic, version, channels, count, tempo = struct.unpack_from("<IHBBH", b)
    assert magic == 0x554D4744
    synth, tail = (None, None) if version == 1 else (b[10], struct.unpack_from("<H", b, 12)[0])
    return version, channels, count, tempo, synth, tail


def fm_records(b):
    """The FM instruments of a song: (connect, volume, feedback, mod, car), an operator (mult2, level, ksl, flags, wave, sustain, attack, decay, release)."""
    count = b[7]
    out = []
    for i in range(count):
        r = b[14 + 28 * i:14 + 28 * (i + 1)]
        ops = [struct.unpack_from("<BBBBBBHHH", r, 4 + 12 * k) for k in range(2)]
        out.append((r[0], r[1], r[2], ops[0], ops[1]))
    return out


# the pack: the project's synthesizer, a song's own over it, add_music(synth=), add_music_set, the document's
mine = "#synth fm\n@1 bell = fm mod(mult 7 level 20) car(mult 1 decay 900 sustain 0 percussive)\n"
p = Pack("S")
p.set_music_synth("fm")
p.add_music("a", "@1 = fm car(mult 2)\nA @1 c")
p.add_music("b", "#synth chip\nA c")
p.add_music("c", "A c", synth="nes")
p.add_music_set("bells", mine)
p.add_music("d", "#set bells\nA @bell c")
check([head(x)[4] for x in p.music_data] == [2, None, 1, 2], f"the project's, a song's own, add_music's: {[head(x) for x in p.music_data]}")
for bad in ("saw", "", None):
    try:
        p.set_music_synth(bad)
        check(False, f"synth {bad!r}")
    except ValueError:
        pass
try:
    p.add_music_set("bad", "#synth fm\n@1 = square\n", "music/sets/bad.mml")
    check(False, "a set wrong")
except notes.MusicError as e:
    check(str(e).startswith("music/sets/bad.mml: line 2"), f"a set's error names its file: {e}")
try:
    p.add_music_set("bells", mine)
    check(False, "a set twice")
except ValueError:
    pass
here = os.path.join(HERE, "build", "synth_doc")
os.makedirs(os.path.join(here, "music", "sets"), exist_ok=True)
with open(os.path.join(here, "music", "sets", "bells.mml"), "w") as fh:
    fh.write(mine)
with open(os.path.join(here, "music", "theme.mml"), "w") as fh:
    fh.write("#set bells\nA @bell c e g\n")
with open(os.path.join(here, "music", "jingle.mml"), "w") as fh:
    fh.write("#synth chip\nA c e g\n")
with open(os.path.join(here, "game.json"), "w") as fh:
    json.dump({"format": "dgx-ge-sprites", "formatVersion": 1, "name": "g", "sets": [], "synth": "fm", "music": ["theme", "jingle"]}, fh)
d = Pack("D")
d.add_sprites(os.path.join(here, "game.json"))
check(head(d.music_data[0])[4] == 2 and fm_records(d.music_data[0])[0][3][0] == 14 and head(d.music_data[1])[0] == 1,
      f"a document's synth and its music/sets/: {[head(x) for x in d.music_data]}")
with open(os.path.join(here, "game.json"), "w") as fh:
    json.dump({"format": "dgx-ge-sprites", "formatVersion": 1, "name": "g", "sets": [], "synth": "opl3", "music": []}, fh)
try:
    Pack("E").add_sprites(os.path.join(here, "game.json"))
    check(False, "a document's synth unknown")
except ValueError as e:
    check("opl3" in str(e), f"{e}")

if failed:
    print("\n".join(failed))
    sys.exit(1)
print("test_synths.py: ok")
