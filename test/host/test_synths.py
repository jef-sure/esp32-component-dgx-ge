"""
The synthesizers in the packer: the project's (Pack.set_music_synth, add_music(synth=), a document's "synth") and a
song's own; the project's sets of instruments (add_music_set, a document's music/sets/); dgx_ge_music.py, the name the
assembler of the notes had; dgx_ge_synths of project_include.cmake. The synthesizers in the notes themselves are tested
in fm-synthesizer (test/host/test_synths.py there).
"""
import json
import os
import shutil
import struct
import subprocess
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

# the assembler's command line by the name it had, tools/dgx_ge_music.py (up to 0.9.0)
with tempfile.TemporaryDirectory() as tmp:
    src, dst, sets = os.path.join(tmp, "s.mml"), os.path.join(tmp, "s.dgmu"), os.path.join(tmp, "sets")
    os.mkdir(sets)
    bells = "#synth nes\n@1 bell = square 75%\n"
    with open(os.path.join(sets, "bells.mml"), "w") as fh:
        fh.write(bells)
    for text, args, song in (("#set msx-music\nA @organ c\n", ["--synth", "fm"], notes.assemble("#set msx-music\nA @organ c\n", "fm")),
                             ("#set msx-music\nA @organ c\n", [], notes.assemble("#set msx-music\nA @organ c\n", "fm")),
                             ("#set bells\nA @bell c\n", ["--synth", "nes", "--sets", sets], notes.assemble("#set bells\nA @bell c\n", "nes", {"bells": bells}.get)),
                             ("#set msx-music\nA @organ c\n", ["--synth", "chip"], None)):
        with open(src, "w") as fh:
            fh.write(text)
        if os.path.exists(dst):
            os.remove(dst)
        r = subprocess.run([sys.executable, "-I", os.path.join(ROOT, "tools", "dgx_ge_music.py"), src, dst, *args], capture_output=True, text=True)
        if song is None:
            check(r.returncode == 1 and "s.mml: line 1, column 6" in r.stderr and "of the fm" in r.stderr and not os.path.exists(dst), f"dgx_ge_music.py {args}, its error: {r}")
        else:
            check(r.returncode == 0 and ("the nes" if "nes" in args else "the fm") in r.stdout, f"dgx_ge_music.py {args}: {r}")
            with open(dst, "rb") as fh:
                check(fh.read() == song, f"dgx_ge_music.py {args}: the song")

# dgx_ge_synths of project_include.cmake: the list handed to fm_synth_use of fm-synthesizer, FM_SYNTH_<NAME>=1 for each,
# and DGX_GE_SYNTH_<NAME>=1 for the code of a game of 0.7; said once, chip|nes|fm each once, an error by the name written.
# Before project() (dgx_ge.cmake) fm-synthesizer is not in the build yet: the same comes of it
INCLUDE = os.path.join(ROOT, "project_include.cmake")
FM_INCLUDE = os.path.join(synth_dir(), "project_include.cmake")


def configure(*calls, early=False):
    with tempfile.TemporaryDirectory() as tmp:
        script = os.path.join(tmp, "t.cmake")
        with open(script, "w") as fh:
            fh.write("function(idf_build_get_property var prop)\n    get_property(v GLOBAL PROPERTY IDF_BUILD_${prop})\n"
                     "    set(${var} \"${v}\" PARENT_SCOPE)\nendfunction()\n"
                     "function(idf_build_set_property prop value)\n    set_property(GLOBAL APPEND PROPERTY IDF_BUILD_${prop} \"${value}\")\n"
                     f"endfunction()\ninclude(\"{INCLUDE}\")\n" + ("" if early else f"include(\"{FM_INCLUDE}\")\n") + "".join(f"{c}\n" for c in calls) +
                     "get_property(v GLOBAL PROPERTY IDF_BUILD_COMPILE_DEFINITIONS)\nmessage(\"DEFS=${v}\")\n")
        r = subprocess.run(["cmake", "-P", script], capture_output=True, text=True)
        defs = [line[5:] for line in r.stderr.splitlines() if line.startswith("DEFS=")]
        return r.returncode, sorted(defs[0].split(";")) if defs and defs[0] else [], r.stderr


if shutil.which("cmake"):
    for early in (False, True):
        rc, defs, said = configure("dgx_ge_synths(chip fm)", early=early)
        check(rc == 0 and defs == ["DGX_GE_SYNTH_CHIP=1", "DGX_GE_SYNTH_FM=1", "FM_SYNTH_CHIP=1", "FM_SYNTH_FM=1"],
              f"dgx_ge_synths(chip fm), early {early}: {rc} {defs} {said[-300:]}")
        rc, defs, said = configure("dgx_ge_synths(nes)", early=early)
        check(rc == 0 and defs == ["DGX_GE_SYNTH_NES=1", "FM_SYNTH_NES=1"], f"dgx_ge_synths(nes), early {early}: {defs}")
        for bad, words in (("", "one synthesizer at least"), ("opl", "not opl"), ("chip chip", "not chip"), ("FM", "not FM"), ("nes opl", "not opl")):
            rc, defs, said = configure(f"dgx_ge_synths({bad})", early=early)
            given = bad.replace(" ", ";")
            check(rc != 0 and not defs and f"dgx_ge_synths({given})" in said and words in " ".join(said.split()) and "fm_synth_use(" not in said,
                  f"dgx_ge_synths({bad}), early {early}: {rc} {defs} {said[-300:]}")
        rc, defs, said = configure("dgx_ge_synths(chip)", "dgx_ge_synths(fm)", early=early)
        check(rc != 0 and "dgx_ge_synths(fm)" in said and "said already" in said, f"said twice, early {early}: {said[-300:]}")
    for calls in (("fm_synth_use(chip)", "dgx_ge_synths(fm)"), ("dgx_ge_synths(fm)", "fm_synth_use(chip)")):
        rc, defs, said = configure(*calls)
        check(rc != 0 and calls[1].strip() in said and "said already" in said, f"said by both names: {said[-300:]}")
else:
    print("test_synths.py: dgx_ge_synths skipped (no cmake)")

if failed:
    print("\n".join(failed))
    sys.exit(1)
print("test_synths.py: ok")
