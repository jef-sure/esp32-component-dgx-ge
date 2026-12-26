"""
The packer's refusals and the care it takes of what it writes: the prefix of a pack, names the header would give twice,
the names of its own blobs, the palettes of a set's frames, an empty last script, a graph's references, errors that
name the file, a .po with a BOM or in NFD, outputs written whole or not at all, the params of the pack checked as the
game compiles; fm-synthesizer, which makes the samples and the songs: where it is looked for, which of two copies is
taken, a pack that does without it.
"""
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import unicodedata
import wave
import zlib

from PIL import Image

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_dialog import DialogError, read_po  # noqa: E402
from dgx_ge_graph import Graph  # noqa: E402
import dgx_ge_pack  # noqa: E402
from dgx_ge_pack import Pack  # noqa: E402
from dgx_ge_synth import synth_dir, synth_module  # noqa: E402

here = os.path.dirname(os.path.abspath(__file__))
out = os.path.join(here, "build", "pack_rules")
shutil.rmtree(out, ignore_errors=True)
os.makedirs(out)
failed = []


def check(ok, what):
    if not ok:
        failed.append(what)


def refused(what, call, words=()):
    """call raises a ValueError (a DialogError) whose message has all the words."""
    try:
        call()
    except (ValueError, DialogError) as e:
        check(all(w in str(e) for w in words), f"{what}: {e}")
        return
    except Exception as e:  # noqa: BLE001
        check(False, f"{what}: {type(e).__name__} {e}, not a refusal")
        return
    check(False, f"{what}: taken")


def kind(name, methods="    method stand {} {hold}\n", params=0):
    """A kind in Tcl: a class of these methods and so many params, in a file: its name and the file's, as add_kinds takes them."""
    path = os.path.join(out, "scripts", f"{name}.tcl")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    names = [f"p{i}" for i in range(params)]
    of = f"    variable {' '.join(names)}\n    constructor {{}} {{{'; '.join(f'set {n} 0' for n in names)}}}\n" if params else ""
    with open(path, "w", encoding="utf-8") as text:
        text.write(f"oo::class create {name} {{\n{of}{methods}}}\n")
    return name, path

# the prefix begins every name of the header, and the build finds <PREFIX>_ANIM_PARAMS by it: capitals, digits, _
for bad in ("mygame", "My_Game", "my-game", "1GAME", "", "MY GAME"):
    refused(f"Pack({bad!r})", lambda: Pack(bad), ("prefix",))
for good in ("MYGAME", "MY_GAME2", "T"):
    try:
        Pack(good)
    except ValueError as e:
        check(False, f"Pack({good!r}): {e}")

# names the header gives alike (stand-1 and stand_1), or not as C names when given straight: cleaned, and refused twice
p = Pack("T")
s = p.add_set("hero", [(255, 0, 0)])
p.add_image("stand-1", s, 1, 1, [1], 4)
header = p.header("T")
check("#define T_IMG_STAND_1 0" in header and "#define T_SET_HERO 0" in header, f"names cleaned in the header: {header[:200]}")
p.add_image("stand_1", s, 1, 1, [1], 4)
refused("stand-1 and stand_1", lambda: p.header("T"), ("T_IMG_STAND_1",))
p = Pack("T")
p.add_blob("count", b"x")  # T_BLOB_COUNT is the header's own
refused("a blob named COUNT", lambda: p.header("T"), ("T_BLOB_COUNT",))
p = Pack("T")
p.add_kinds([kind("hero_one")])
check("#define T_HERO_ONE_SCRIPT_STAND 0" in p.header("T"), "a kind's name in the header")


def map_bytes(pack):
    return int(re.search(r"^#define T_SET_COLOR_COUNT (\d+)$", pack.header("T"), re.M).group(1))


# the bytes for the maps of all the sets (dgx_ge_frame_pack_colors), a byte a color and room for a whole map after them, as
# DGX reads one: 15 bytes, 255 with a picture of 8 bits in the pack; none without sets; a set named so is refused as the
# header's own
check("#define T_SET_COLOR_COUNT 0\n" in p.header("T"), "no sets: no colors")
p.add_set("hero", [(255, 0, 0), (0, 255, 0), (0, 0, 255)])
p.add_set("wide", [(i, i, i) for i in range(200)])
p.add_set("one", [(9, 9, 9)])
check("#define T_SET_COUNT 3\n#define T_SET_COLOR_COUNT 219\n" in p.header("T"), f"the maps of the sets: {p.header('T')[:200]}")
p.add_image("one", 2, 1, 1, [1], 1)
p.add_image("four", 0, 1, 1, [1], 4)
check(map_bytes(p) == 204 + 15, f"the maps with pictures of 4 bits: {map_bytes(p)}")
p.add_image("eight", 1, 1, 1, [200], 8)
check(map_bytes(p) == 204 + 255, f"the maps with a picture of 8 bits: {map_bytes(p)}")
p = Pack("T")
p.add_set("color-count", [(1, 2, 3)])
refused("a set named COLOR_COUNT", lambda: p.header("T"), ("T_SET_COLOR_COUNT",))

# the names of the blobs the packer adds itself as it writes the pack
for name in ("GAME", "STRINGS", "TIMERS", "STYLES", "CHASE", "SOUNDS", "strings"):
    refused(f"a blob named {name}", lambda: Pack("T").add_blob(name, b"x"), ("packer",))
refused("a kind named TIMERS", lambda: Pack("T").add_kinds([kind("TIMERS")]), ("packer",))
refused("kinds, one named GAME", lambda: Pack("T").add_kinds([kind("HERO"), kind("GAME")]), ("packer",))
os.makedirs(os.path.join(out, "dialogs"))
with open(os.path.join(out, "dialogs", "styles.tcl"), "w") as f:
    f.write("enum role game\noo::class create styles {\n    method start {} {say game {Hi.}}\n}\n")
refused("a dialog named styles", lambda: Pack("T").add_dialogs([os.path.join(out, "dialogs", "styles.tcl")]), ("packer",))
# written twice, the packer's own blobs are made again, not kept from before
p = Pack("T")
p.add_game(LIVES=3)
p.write(os.path.join(out, "twice.pack"))
p.add_game(LIVES=5)
p.write(os.path.join(out, "twice.pack"))
check([n for n, _ in p.blobs].count("GAME") == 1 and dict(p.blobs)["GAME"][-4:] == (5).to_bytes(4, "little"), "the blob GAME of the second write")

# the frames of a set: values taken as they are, the colors of the set from the palettes of the frames that use them
sprites = os.path.join(out, "sprites")
os.makedirs(os.path.join(sprites, "hero"))


def png(name, palette, values):
    im = Image.new("P", (len(values), 1))
    im.putpalette([c for rgb in palette for c in rgb])  # as oxipng leaves it: no more colors than the picture uses
    im.putdata(values)
    im.save(os.path.join(sprites, "hero", name))


def sprites_doc(frames):
    with open(os.path.join(sprites, "t.json"), "w") as f:
        json.dump({"format": "dgx-ge-sprites", "formatVersion": 1, "name": "t", "sets": [
            {"name": "hero", "frames": [{"image": n, "width": w, "height": 1, "origin": {"x": 0, "y": 0}} for n, w in frames]}]}, f)
    return os.path.join(sprites, "t.json")


png("a.png", [(0, 0, 0), (255, 0, 0)], [0, 1])
png("b.png", [(0, 0, 0), (255, 0, 0), (0, 255, 0), (0, 0, 255)], [1, 2, 3])
p = Pack("T")
try:
    p.add_sprites(sprites_doc([("a.png", 2), ("b.png", 3)]))
    check(p.sets[0][1] == [(255, 0, 0), (0, 255, 0), (0, 0, 255)], f"the colors of a set whose first frame has a short palette: {p.sets[0][1]}")
except Exception as e:  # noqa: BLE001
    check(False, f"a first frame of a short palette: {e}")
png("c.png", [(0, 0, 0), (9, 9, 9)], [1])  # value 1 another color than in a.png
refused("frames whose palettes differ on a value they use", lambda: Pack("T").add_sprites(sprites_doc([("a.png", 2), ("c.png", 1)])),
        ("c.png", "value 1"))
check(len(Image.open(os.path.join(sprites, "hero", "a.png")).getpalette()) == 6, "a palette of two colors saved so")
# a value past the palette of its own picture: it has no color
p = Pack("T")
s = p.add_set("X", [(255, 0, 0), (0, 255, 0), (0, 0, 255)])


def chunk(kind, data):
    return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))


with open(os.path.join(out, "short.png"), "wb") as f:  # 8 bits a pixel, values 0 1 2, a palette of two (Pillow would not save it so)
    f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 3, 1, 8, 3, 0, 0, 0)) + chunk(b"PLTE", bytes([0, 0, 0, 0, 255, 0]))
            + chunk(b"IDAT", zlib.compress(bytes([0, 0, 1, 2]))) + chunk(b"IEND", b""))
refused("a value of no color in its palette (add_png)", lambda: p.add_png("SHORT", s, os.path.join(out, "short.png")), ("value 2",))

# without Image.getdata (Pillow 14 drops it): the sprites still read
saved = Image.Image.getdata
Image.Image.getdata = None
try:
    p = Pack("T")
    p.add_sprites(sprites_doc([("a.png", 2), ("b.png", 3)]))
    p.add_png("D", 0, os.path.join(sprites, "hero", "a.png"))
except Exception as e:  # noqa: BLE001
    check(False, f"the sprites without Image.getdata: {type(e).__name__} {e}")
finally:
    Image.Image.getdata = saved

# a graph's references: a side to a scene that is not, by a side that is not, an exit to an entry its scene has not
g = Graph("W")
g.map("m")
a, b = g.scene("m", 1), g.scene("m", 2)
g.entry(b, "door", 10, 10)
g.start(a, "door")
refused("a start at an entry its scene has not", lambda: g.blob(lambda n: 0xFFFF, lambda e: 0), ("door",))
g = Graph("W")
g.map("m")
a, b = g.scene("m", 1), g.scene("m", 2)
g.entry(a, "start", 0, 0)
g.entry(b, "door", 10, 10)
g.start(a, "start")
g.exit(a, "out", b, "gate")
refused("an exit to an entry its scene has not", lambda: g.blob(lambda n: 0xFFFF, lambda e: 0), ("gate",))
g = Graph("W")
g.map("m")
a = g.scene("m", 1)
g.entry(a, "start", 0, 0)
g.start(a, "start")
g.side(a, "right", 5)
refused("a side to no scene", lambda: g.blob(lambda n: 0xFFFF, lambda e: 0), ("right",))
refused("a side that is not", lambda: g.side(a, "rite", a), ("rite",))
g.side(a, "right", a)
g.entry(7, "start", 0, 0)
refused("an entry of no scene", lambda: g.blob(lambda n: 0xFFFF, lambda e: 0), ("entry of no scene",))
refused("leaving by a side that is not", lambda: g.leave(a, "back", "gone"), ("back",))
refused("an exit by a transition that is not", lambda: g.exit(a, "out", a, "start", "dissolve"), ("dissolve",))

# an error of a script names its file and the line
said = kind("HERO", "    method stand {} {\n        jump\n    }\n")
refused("an error of a kind", lambda: Pack("T").add_kinds([said]), ("HERO.tcl:3", "jump"))

# the languages the engine had before Tcl (.anim, .dlg, the rules of a map as text): refused, with the command that translates
TRANSLATOR = os.path.join("tools", "dgx_ge_anim_tcl.py")
OLD, TALK = "script stand\n    hold\n", 'dialog hi\n    say game "Hi."\n    end\n'
refused("a text of .anim", lambda: Pack("T").add_anim("HERO", OLD), (TRANSLATOR + " HERO.anim -o HERO.tcl", "add_kinds"))
refused("a text of .anim from a file", lambda: Pack("T").add_anim("HERO", OLD, path="art/hero.anim"), (TRANSLATOR + " art/hero.anim -o art/hero.tcl",))
refused("texts of .anim", lambda: Pack("T").add_anims([("WOLF", OLD), ("SHEEP", OLD, "sheep.anim")]), ("WOLF", TRANSLATOR + " WOLF.anim -o WOLF.tcl", "add_kinds"))
refused("kinds of both languages", lambda: Pack("T").add_both([("WOLF", OLD, "art/wolf.anim")], [("SHEEP", "sheep.tcl")]), (TRANSLATOR + " art/wolf.anim -o art/wolf.tcl", "add_kinds"))
refused("kinds of both languages, all in Tcl", lambda: Pack("T").add_both([], kinds=[("SHEEP", "sheep.tcl")]), ("add_both", "add_kinds"))
refused("a text of .dlg", lambda: Pack("T").add_dialog(TALK), (TRANSLATOR + " hi.dlg -o hi.tcl", "add_dialogs"))
refused("a text of .dlg from a file", lambda: Pack("T").add_dialog(TALK, path="talks/hi.dlg"), (TRANSLATOR + " talks/hi.dlg -o talks/hi.tcl",))
refused("the rules of a map as text", lambda: Graph("W").map("m", rules="event died\n" + OLD), ("map m", TRANSLATOR, "add_kinds"))


def beside(where, old, *kept):
    """The document of the sprites with files beside it, old the first of them: what the packer says of it."""
    for name in (old, *kept):
        os.makedirs(os.path.dirname(os.path.join(sprites, name)), exist_ok=True)
        with open(os.path.join(sprites, name), "w") as text:
            text.write("oo::class create hero {method stand {} {hold}}\n")
    full = os.path.join(sprites, old)
    words = (full, "remove") if kept else (f"{TRANSLATOR} {full} -o {os.path.splitext(full)[0]}.tcl",)
    refused(f"{old} beside a document" + (f" with {kept[0]}" if kept else ""), lambda: Pack("T").add_sprites(where), words)
    for name in (old, *kept):
        os.remove(os.path.join(sprites, name))

beside(sprites_doc([("a.png", 2)]), "hero.anim")
beside(sprites_doc([("a.png", 2)]), "hero.anim", "hero.tcl")
beside(sprites_doc([("a.png", 2)]), os.path.join("dialogs", "hi.dlg"))
beside(sprites_doc([("a.png", 2)]), os.path.join("dialogs", "hi.dlg"), os.path.join("dialogs", "hi.tcl"))
with open(sprites_doc([("a.png", 2)])) as f:
    ruled = json.load(f)
ruled.update(maps=[{"name": "m", "rules": "level"}])
with open(os.path.join(sprites, "ruled.json"), "w") as f:
    json.dump(ruled, f)
beside(os.path.join(sprites, "ruled.json"), "level.anim")
beside(os.path.join(sprites, "ruled.json"), "level.anim", "level.tcl")

# a .po with a BOM (as some editors save it), and one in NFD (as macOS writes names): read as any other, in NFC
po = 'msgid ""\nmsgstr "Plural-Forms: nplurals=3; plural=n%10==1 && n%100!=11 ? 0 : 1;\\n"\n\nmsgctxt "hi"\nmsgid "Hi."\nmsgstr "Й!"\n'
with open(os.path.join(out, "bom.po"), "w", encoding="utf-8-sig") as f:
    f.write(po)
got = read_po(os.path.join(out, "bom.po"))
check(("", "") in got and got.get(("hi", "Hi.")) == "Й!", f"a .po with a BOM: {got}")
with open(os.path.join(out, "nfd.po"), "w", encoding="utf-8") as f:
    f.write(unicodedata.normalize("NFD", po + '\nmsgctxt "hi"\nmsgid "Йо."\nmsgstr "Ёж."\n'))
got = read_po(os.path.join(out, "nfd.po"))
check(got.get(("hi", "Hi.")) == "Й!" and got.get(("hi", "Йо.")) == "Ёж.", f"a .po in NFD read in NFC: {got}")
p = Pack("T")
p.translate(os.path.join(out, "nfd.po"))
with open(os.path.join(out, "dialogs", "hi.tcl"), "w", encoding="utf-8") as f:
    f.write(unicodedata.normalize("NFD", "enum role game\noo::class create hi {\n    method start {} {say game {Йо.}}\n}\n"))
p.add_dialogs([os.path.join(out, "dialogs", "hi.tcl")])
check(p.strings.texts == ["Ёж."], f"a dialog in NFD translated by its msgid in NFC: {p.strings.texts}")

# the outputs whole or not at all: a header that cannot be written leaves the pack written before as it was
p = Pack("T")
p.add_blob("A", b"first")
p.write(os.path.join(out, "keep.pack"), os.path.join(out, "keep.h"))
before = open(os.path.join(out, "keep.pack"), "rb").read()
p = Pack("T")
p.add_blob("A", b"second")
try:
    p.write(os.path.join(out, "keep.pack"), os.path.join(out, "no such folder", "keep.h"))
    check(False, "a header into no folder: written")
except OSError:
    pass
check(open(os.path.join(out, "keep.pack"), "rb").read() == before, "the pack as it was when its header could not be written")
check(not [n for n in os.listdir(out) if n.endswith(".tmp")], f"temporary files left: {os.listdir(out)}")
# a header the packer refuses (names alike) leaves both as they were
p = Pack("T")
p.add_blob("A", b"third")
p.add_blob("a", b"third")
try:
    p.write(os.path.join(out, "keep.pack"), os.path.join(out, "keep.h"))
except ValueError:
    pass
check(open(os.path.join(out, "keep.pack"), "rb").read() == before, "the pack as it was when its header was refused")

# the params of the pack as the game compiles: a build that keeps fewer than the pack needs stops there
p = Pack("PR")
p.add_kinds([kind("HERO", params=6)])
p.write(os.path.join(out, "pr.pack"), os.path.join(out, "pr_pack.h"))
with open(os.path.join(out, "pr.c"), "w") as f:
    f.write('#include "pr_pack.h"\nint hero_params = PR_ANIM_PARAMS;\n')
cc = os.environ.get("CC", "gcc")
# the engine's headers take in those of fm-synthesizer and of DGX
includes = [f"-I{os.path.join(root, 'include')}" for root in (os.path.join(here, "..", ".."), synth_dir(), os.environ["DGX_DIR"])]


def compiles(*flags):
    return subprocess.run([cc, "-fsyntax-only", *includes, "-I", out, *flags, os.path.join(out, "pr.c")],
                          capture_output=True, text=True)


r = compiles()
check(r.returncode != 0 and "dgx_ge_params_of_pack" in r.stderr and "main/CMakeLists.txt" in r.stderr, f"a build without the params of the pack: {r.returncode} {r.stderr[-300:]}")
check(compiles("-DDGX_GE_ANIM_PARAMS=5").returncode != 0, "a build with fewer params than the pack needs")
for n in ("6", "8"):
    r = compiles(f"-DDGX_GE_ANIM_PARAMS={n}")
    check(r.returncode == 0, f"a build with {n} params: {r.stderr[-300:]}")
p = Pack("PS")
p.add_kinds([kind("HERO", params=1)])  # 2, the engine's 4 enough
p.write(os.path.join(out, "ps.pack"), os.path.join(out, "ps_pack.h"))
with open(os.path.join(out, "ps.c"), "w") as f:
    f.write('#include "ps_pack.h"\nint hero_params = PS_ANIM_PARAMS;\n')
r = subprocess.run([cc, "-fsyntax-only", *includes, "-I", out, os.path.join(out, "ps.c")], capture_output=True, text=True)
check(r.returncode == 0, f"a pack of few params, built without them: {r.stderr[-300:]}")

# the game's constants in the header, <PREFIX>_<NAME>, for its C: the numbers the scripts are given, a negative one
# as C reads it; one name of the header for two things refused, naming the constant, the same number or not
p = Pack("K")
p.add_constants(TICK_MS=83, ODD=-5, LEAST=-2 ** 31, MOST=2 ** 31 - 1, WHOLE=7.0)
p.add_constants(TICK_MS=84)  # replaced, its place kept
p.add_kinds([kind("HERO", "    method stand {} {frame 0 $TICK_MS; hold}\n")])
p.write(os.path.join(out, "k.pack"), os.path.join(out, "k_pack.h"))
header = p.header("K")
check(["#define K_TICK_MS 84", "#define K_ODD (-5)", "#define K_LEAST (-2147483647 - 1)", "#define K_MOST 2147483647", "#define K_WHOLE 7"]
      == [line for line in header.splitlines() if line.startswith(("#define K_TICK", "#define K_ODD", "#define K_LEAST", "#define K_MOST", "#define K_WHOLE"))],
      f"the constants in the header: {header}")
with open(os.path.join(out, "k.c"), "w") as f:
    f.write('#include "k_pack.h"\n_Static_assert(K_TICK_MS == 84 && K_ODD * 2 == -10 && 0 - K_ODD == 5, "numbers");\n'
            '_Static_assert(K_LEAST == -2147483647 - 1 && K_LEAST < 0 && sizeof(K_LEAST) == sizeof(int) && K_MOST == 2147483647, "the ends");\n')
r = subprocess.run([cc, "-fsyntax-only", "-Wall", "-Werror", "-DDGX_GE_ANIM_PARAMS=4", *includes, "-I", out,
                    os.path.join(out, "k.c")], capture_output=True, text=True)
check(r.returncode == 0, f"the constants as C reads them: {r.stderr[-300:]}")
for bad in (2.5, "83", True, None, 2 ** 31, -2 ** 31 - 1):
    refused(f"a constant {bad!r}", lambda: Pack("K").add_constants(X=bad), ("constant X", "whole 32-bit"))
p = Pack("K")
p.add_constants(GAME_LIVES=0)
p.add_game(LIVES=3)  # K_GAME_LIVES 0, the place of LIVES: the same line, still two things
refused("a constant named as a place of the game", lambda: p.header("K"), ("constant GAME_LIVES", "K_GAME_LIVES", "#define K_GAME_LIVES 0", "another name"))
p = Pack("K")
p.add_kinds([kind("HERO")])
p.add_constants(EVENT_X=1, HERO_SCRIPT_STAND=1)  # a kind's name after the constants
refused("a constant named as a script", lambda: p.header("K"), ("constant HERO_SCRIPT_STAND", "#define K_HERO_SCRIPT_STAND 0"))
p = Pack("K")
p.add_constants(tick=1, TICK=1)
refused("two constants alike in upper case", lambda: p.header("K"), ("constant TICK", "K_TICK", "constant tick"))
p = Pack("K")
p.add_constants(SET_COUNT=0)
refused("a constant named as the count of sets", lambda: p.header("K"), ("constant SET_COUNT", "#define K_SET_COUNT 0"))

# a sound a document names (only its name) gets its samples from the game's script, at its number; a second time not
p = Pack("SN")
first = p.add_sound("STEP")
try:
    check(p.add_sound("STEP", samples=[0, 1000, -1000, 0], rate=8000) == first and p.sound_data[first] is not None, "a named sound given its samples")
except ValueError as e:
    check(False, f"a named sound given its samples: {e}")
refused("a sound given samples twice", lambda: p.add_sound("STEP", samples=[0, 1], rate=8000), ("STEP", "twice"))
q = Pack("SM")
q.add_sound("A")
refused("a sound named twice", lambda: q.add_sound("A"), ("A", "twice"))

# the sounds a document names take their samples from sounds/<name>.wav beside it; one with no file stays a name, a
# later add_sound gives it samples; one whose file was taken is refused a later add_sound (which samples would it be?)
import wave  # noqa: E402

sound_doc = os.path.join(out, "sound_doc")
os.makedirs(os.path.join(sound_doc, "sounds"), exist_ok=True)
with wave.open(os.path.join(sound_doc, "sounds", "eat.wav"), "wb") as w:
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(11025)
    w.writeframes(struct.pack("<4h", 0, 8000, -8000, 100))
with open(os.path.join(sound_doc, "sounds", "unnamed.wav"), "wb") as f:
    f.write(b"not a wav: a file no sound of the document names is not read")
with open(os.path.join(sound_doc, "s.json"), "w") as f:
    json.dump({"format": "dgx-ge-sprites", "formatVersion": 1, "name": "s", "sounds": ["turn", "eat"]}, f)
p = Pack("SD")
p.add_sprites(os.path.join(sound_doc, "s.json"))
check(p.sounds == ["turn", "eat"] and p.sound_data[0] is None, f"the document's sounds by their order, one with no file a name: {p.sounds}")
check(p.sound_data[1] is not None and p.sound_data[1][:4] == ([0, 8000, -8000, 100], 11025, False, "adpcm"),
      f"a sound's samples from sounds/eat.wav beside the document, as add_sound(wav=) takes them: {p.sound_data[1] and p.sound_data[1][:4]}")
check(p.add_sound("turn", samples=[0, 1], rate=8000) == 0, "a named sound with no file given its samples by the script")
refused("a sound of the document's folder given samples again", lambda: p.add_sound("eat", wav=os.path.join(sound_doc, "sounds", "eat.wav"), loop=True),
        ("sound eat", os.path.join(sound_doc, "sounds", "eat.wav"), "beside the document"))

# the header ends with a line's end, whatever its last name is
p = Pack("NL")
p.add_kinds([kind("HERO")])
p.screen = (320, 240)  # as a document's screen sets it: its lines come last, with no empty line after them
check(p.header("NL").endswith("\n") and not p.header("NL").endswith("\n\n"), f"the header's end: {p.header('NL')[-20:]!r}")

# a translation of a line of no numbers shows no {name} the line has not (it would be printed as it is written)
from dgx_ge_dialog import Strings  # noqa: E402
s = Strings()
s.translations[("d", "Hello")] = "Привет, {hero}"
refused("a translation showing a name its line has not", lambda: s.id("d", "Hello"), ("{hero}", "Hello"))
s.translations[("d", "Press {A}")] = "Нажми {A}"
check(s.texts[s.id("d", "Press {A}")] == "Нажми {A}", "a translation showing the line's own braces")

# the template of translations says its charset (msginit makes a .po of UTF-8 from it), and read_po takes it back
s = Strings()
s.id("d", "Hello")
pot = s.pot()
check(pot.startswith('msgid ""\nmsgstr ""\n"Content-Type: text/plain; charset=UTF-8\\n"'), f"the template's header: {pot[:80]!r}")
with open(os.path.join(out, "t.po"), "w", encoding="utf-8") as f:
    f.write(pot.replace('msgid "Hello"\nmsgstr ""', 'msgid "Hello"\nmsgstr "Привет"'))
po = read_po(os.path.join(out, "t.po"))
check(po.get(("d", "Hello")) == "Привет" and "charset=UTF-8" in po.get(("", ""), ""), f"a .po made from the template: {po}")

# the fingerprint of the names of a pack (<PREFIX>_PACK_NAMES, dgx_ge_pack_names): a program knows by it that the pack it
# finds has the numbers it was built with; it is the CRC-32 of the lines #define of the C header but for its own
def built(colors=((255, 0, 0), (0, 0, 255)), pixel=1, extra=None, ms=100, script="stand", const=5, whole=True):
    """A small pack, whole as it is written, or as it is before (its scripts are not in it yet)."""
    p = Pack("T")
    s = p.add_set("hero", list(colors))
    p.add_image("HERO", s, 2, 1, [pixel, 0], 4)
    if extra:
        p.add_image(extra, s, 1, 1, [1], 4)
    p.add_constants(speed=const)
    p.add_kinds([kind("MAN", f"    method stand {{}} {{frame HERO {ms}; hold}}\n" + ("" if script == "stand" else f"    method {script} {{}} {{hold}}\n"))])
    if whole:
        p.write(os.path.join(out, "built.pack"), os.path.join(out, "built_pack.h"))
    return p


def id_before(blob):
    """The fingerprint of the pack as a header of 52 bytes, with no names in it, gave it: such a pack made of this one, its CRC-32."""
    b = bytearray(blob[:52] + blob[56:])
    sets, images, blobs, masks = struct.unpack_from("<4H", b, 12)
    offsets = [8, 20, 24, 28, 32, 36, 44]  # the size, the tables, the meets
    at = 52
    for count, size, field in ((sets, 8, 0), (images, 16, 12), (blobs, 8, 0), (masks, 16, 12)):
        offsets += [at + size * i + field for i in range(count)]
        at += size * count
    for o in offsets:
        value = struct.unpack_from("<I", b, o)[0]
        struct.pack_into("<I", b, o, value - 4 if value else 0)
    struct.pack_into("<H", b, 6, 52)
    struct.pack_into("<I", b, 48, 0)
    return zlib.crc32(b)


def names_of_header(text):
    said = re.findall(r"^#define T_PACK_NAMES 0x([0-9a-f]{8})u$", text, re.M)
    check(len(said) == 1, f"the names in the header: {said} in {text[:200]!r}")
    return int(said[0], 16) if said else None


p = built()
header = p.header("T")
blob = p.build()
names = names_of_header(header)
check(struct.unpack_from("<H", blob, 6)[0] == 56 and struct.unpack_from("<I", blob, 52)[0] == names, f"the names in the pack: {blob[:56].hex()}")
told = "".join(line for line in header.splitlines(True) if line.startswith("#define ") and not line.startswith("#define T_PACK_NAMES "))
check(names == zlib.crc32(told.encode()), f"the names are the CRC-32 of the names of the header: {names:#x}, {zlib.crc32(told.encode()):#x}")
pack_id = struct.unpack_from("<I", blob, 48)[0]
check(pack_id == id_before(blob), f"the fingerprint of the pack is the one a header of 52 bytes gave: {pack_id:#x}, {id_before(blob):#x}")


# what else the header says to the compiler, a check of the build or a comment, changes neither: the same game is not to
# lose its saves by it
class Guarded(Pack):
    def header(self, guard, names=None):
        return super().header(guard, names) + "/* a word more */\n#if !SOMETHING\n#error \"no\"\n#endif\n"


p = built()
p.__class__ = Guarded
check(p.build() == blob and names_of_header(p.header("T")) == names, "another check in the header: the names or the pack are not to change")
# the same whichever is made first, and written together
q, r = built(whole=False), built(whole=False)
early = q.header("T")
check(r.build() == q.build() and r.header("T") == early, "the pack first, then its header")
q.write(os.path.join(out, "names.pack"), os.path.join(out, "names_pack.h"))
with open(os.path.join(out, "names.pack"), "rb") as f, open(os.path.join(out, "names_pack.h"), encoding="utf-8") as h:
    check(f.read() == blob and h.read() == header, "the pack and its header as written")
for what, other in (("a picture painted anew with the colors of its set", built(pixel=2)), ("another time of a frame", built(ms=200))):
    check(names_of_header(other.header("T")) == names, f"{what}: the names are not to change")
    check(struct.unpack_from("<I", other.build(), 48)[0] != pack_id, f"{what}: the fingerprint of the pack is to change")
for what, other in (("a new picture", built(extra="HAT")), ("a new script", built(script="run")), ("another constant of the game", built(const=6)),
                    ("a color more in a set", built(colors=((255, 0, 0), (0, 0, 255), (0, 255, 0))))):
    check(names_of_header(other.header("T")) != names, f"{what}: the names are to change")
p = Pack("T")
p.add_constants(PACK_NAMES=1)
refused("a constant PACK_NAMES", lambda: p.header("T"), ("T_PACK_NAMES",))

# a pack of names no header can give (two of them alike there) is made without one, as before, and has no names; the
# header of it is refused, and nothing is written then
pictures, constants = Pack("T"), Pack("T")
s = pictures.add_set("hero", [(255, 0, 0)])
for name in ("stand-1", "stand_1"):
    pictures.add_image(name, s, 1, 1, [1], 4)
constants.add_constants(speed=1, SPEED=1)
for what, p, macro in (("two pictures", pictures, "T_IMG_STAND_1"), ("two constants", constants, "T_SPEED")):
    path = os.path.join(out, "alike.pack")
    try:
        p.write(path)
        with open(path, "rb") as f:
            blob = f.read()
        check(blob == p.build() and struct.unpack_from("<I", blob, 52)[0] == 0, f"{what} alike, no header: the names of {blob[:56].hex()}")
        os.remove(path)
    except ValueError as e:
        check(False, f"{what} alike, no header: {e}")
    refused(f"{what} alike, the header", lambda: p.header("T"), (macro,))
    refused(f"{what} alike, written with a header", lambda: p.write(path, os.path.join(out, "alike_pack.h")), (macro,))
    check(not os.path.exists(path), f"{what} alike: a pack written beside a refused header")

# fm-synthesizer makes the samples and the songs of a pack. A pack of names alone does without it: what such a pack
# needs of its lists the packer has itself, the same
tools = os.path.normpath(os.path.join(here, "..", "..", "tools"))
synth = synth_dir()
check(dgx_ge_pack.MUSIC_SYNTHS == synth_module("fm_synth_music").SYNTHS, f"the synthesizers: {dgx_ge_pack.MUSIC_SYNTHS}")
check(dgx_ge_pack.SOUND_CODECS == synth_module("fm_synth_sounds").SOUND_CODECS, f"the codecs: {dgx_ge_pack.SOUND_CODECS}")


def document(name, files=(), **more):
    """A document of the editor in a folder of its own, files beside it: its path."""
    folder = os.path.join(out, name)
    os.makedirs(folder)
    for path, data in dict(files).items():
        os.makedirs(os.path.dirname(os.path.join(folder, path)), exist_ok=True)
        with open(os.path.join(folder, path), "wb") as f:
            f.write(data)
    with open(os.path.join(folder, "game.json"), "w") as f:
        json.dump({"format": "dgx-ge-sprites", "formatVersion": 1, "name": "g", "sets": [], **more}, f)
    return os.path.join(folder, "game.json")


def of_document(path):
    p = Pack("D")
    p.add_sprites(path)
    return p


beep = os.path.join(out, "beep.wav")
with wave.open(beep, "wb") as w:
    w.setparams((1, 2, 8000, 0, "NONE", ""))
    w.writeframes(struct.pack("<4h", 0, 1000, -1000, 0))
with open(beep, "rb") as f:
    beep_bytes = f.read()

# the tools of fm-synthesizer are in sys.path only while they are imported: a script of a game finds its own modules after
# as before (run in a Python of its own, where nothing is imported yet)
PATHS = f"""import sys
sys.path.insert(0, {tools!r})
from dgx_ge_pack import Pack
was, p = list(sys.path), Pack("T")
p.add_sound("beep", wav={beep!r})
p.add_music("theme", "A c")
print("fm_synth_sounds" in sys.modules, "fm_synth_music" in sys.modules, sys.path == was)"""
r = subprocess.run([sys.executable, "-I", "-B", "-c", PATHS], capture_output=True, text=True, env={**os.environ, "FM_SYNTHESIZER_DIR": synth})
check(r.stdout.split() == ["True"] * 3, f"sys.path after the samples and the notes: {r.stdout}{r.stderr[-400:]}")

nothing = os.path.join(out, "nothing")
os.mkdir(nothing)
was = os.environ.get("FM_SYNTHESIZER_DIR")
os.environ["FM_SYNTHESIZER_DIR"] = nothing
try:
    p = Pack("N")
    p.set_music_synth("nes")
    p.add_kinds([kind("PLAYER", "    method go {} {sound 1; music play theme; hold}\n")], later={"music": ["theme"]})
    p.add_music("theme")
    p.add_sound("step")
    p.add_sound("hum", samples=None, rate=8000, codec="pcm8", side=None, loop=True)
    p.add_music("jingle")
    p.write(os.path.join(out, "names_only.pack"), os.path.join(out, "names_only.h"), os.path.join(out, "names_only.sounds"))
    with open(os.path.join(out, "names_only.h")) as f:
        header = f.read()
    check(all(f"#define N_{line}\n" in header for line in ("SOUND_STEP 0", "SOUND_HUM 1", "SOUND_COUNT 2", "MUSIC_THEME 0", "MUSIC_JINGLE 1", "MUSIC_COUNT 2")),
          f"names alone, no fm-synthesizer: {header}")
    check("SOUNDS" not in [n for n, _ in p.blobs] and not os.path.exists(os.path.join(out, "names_only.sounds")), "names alone: no blob of sounds")
    d = of_document(document("names_doc", {"music/sets/bells.mml": b"#synth nes\n@1 bell = triangle\n"}, synth="nes", sounds=["step"], music=["theme"]))
    d.write(os.path.join(out, "names_doc.pack"), os.path.join(out, "names_doc.h"))
    check((d.music_synth, d.sounds, d.musics) == ("nes", ["step"], ["theme"]), "a document of names alone")
    refused("a synthesizer that is not there", lambda: Pack("N").set_music_synth("opl3"), ("opl3",))
except ValueError as e:
    check(False, f"names alone need no fm-synthesizer: {e}")
told = ("FM_SYNTHESIZER_DIR", "fm-synthesizer", nothing)
p = Pack("N")
refused("samples, no fm-synthesizer", lambda: p.add_sound("beep", samples=[0, 1000], rate=8000), told)
refused("a WAV, no fm-synthesizer", lambda: p.add_sound("beep", wav=beep), told)
refused("notes, no fm-synthesizer", lambda: p.add_music("theme", "A c"), told)
refused("a set, no fm-synthesizer", lambda: p.add_music_set("bells", "#synth nes\n@1 bell = triangle\n"), told)
check(p.sounds == [] and p.musics == [], f"what was refused is not in the pack: {p.sounds} {p.musics}")
refused("a document with a WAV", lambda: of_document(document("wav_doc", {"sounds/beep.wav": beep_bytes}, sounds=["beep"])), told)
refused("a document with notes", lambda: of_document(document("mml_doc", {"music/theme.mml": b"A c"}, music=["theme"])), told)
if was is None:
    del os.environ["FM_SYNTHESIZER_DIR"]
else:
    os.environ["FM_SYNTHESIZER_DIR"] = was


# where it is looked for: FM_SYNTHESIZER_DIR and no other place, else those a build of ESP-IDF takes it from, in the order
# of the build (components/ of the project, beside the engine, managed_components/), else a checkout beside the engine's
def copy_of(*path, engine=False):
    """A copy of the tools of fm-synthesizer, or of the engine, there: its folder."""
    folder = os.path.join(out, "places", *path)
    shutil.copytree(tools if engine else os.path.join(synth, "tools"), os.path.join(folder, "tools"), ignore=shutil.ignore_patterns("__pycache__", "synth"))
    return folder


def run_in(engine, code, given=None):
    """Python with the packer of that engine; given: FM_SYNTHESIZER_DIR."""
    env = {k: v for k, v in os.environ.items() if k != "FM_SYNTHESIZER_DIR"}
    if given is not None:
        env["FM_SYNTHESIZER_DIR"] = given
    r = subprocess.run([sys.executable, "-I", "-B", "-c", f"import sys\nsys.path.insert(0, {os.path.join(engine, 'tools')!r})\n{code}"],
                       capture_output=True, text=True, env=env, cwd=out)
    return r.stdout.strip() if r.returncode == 0 else r.stderr.strip()


WHERE = "from dgx_ge_synth import synth_dir\nprint(synth_dir())"
MANAGED, COMPONENTS, NAME = "managed_components", "components", "jef-sure__fm-synthesizer"

# the engine of the registry
engine = copy_of("a", MANAGED, "jef-sure__dgx-ge", engine=True)
said = run_in(engine, WHERE)
looked = [os.path.join(out, "places", "a", *path) for path in ((COMPONENTS, NAME), (MANAGED, NAME), (MANAGED, "esp32-component-fm-synthesizer"))]
check(said.splitlines()[-1].startswith("ValueError") and all(w in said for w in (*looked, "FM_SYNTHESIZER_DIR")), f"nowhere: {said}")
managed = copy_of("a", MANAGED, NAME)
check(run_in(engine, WHERE) == managed, f"beside the engine of the registry: {run_in(engine, WHERE)}")
own = copy_of("a", COMPONENTS, NAME)
check(run_in(engine, WHERE) == own, f"components/ of the project over managed_components/: {run_in(engine, WHERE)}")
check(run_in(engine, WHERE, managed) == managed, "FM_SYNTHESIZER_DIR over them all")
check(run_in(engine, WHERE, os.path.relpath(managed, out)) == managed, "FM_SYNTHESIZER_DIR from the folder the packer is run in")
check(run_in(engine, WHERE, "") == own, "FM_SYNTHESIZER_DIR empty: not given")
said = run_in(engine, WHERE, nothing)
check("ValueError" in said and nothing in said and own not in said, f"FM_SYNTHESIZER_DIR wrong: no other place is taken: {said}")
# an engine of the project's own
engine = copy_of("b", COMPONENTS, "jef-sure__dgx-ge", engine=True)
managed = copy_of("b", MANAGED, NAME)
check(run_in(engine, WHERE) == managed, f"the engine in components/, fm-synthesizer of the registry: {run_in(engine, WHERE)}")
own = copy_of("b", COMPONENTS, NAME)
check(run_in(engine, WHERE) == own, f"both in components/: {run_in(engine, WHERE)}")
# two checkouts side by side; and the engine a component by links to a checkout: what is beside the component is taken,
# never what is beside the checkout, which the build may know nothing of
checkout = copy_of("c", "esp32-component-dgx-ge", engine=True)
beside = copy_of("c", "esp32-component-fm-synthesizer")
check(run_in(checkout, WHERE) == beside, f"checkouts side by side: {run_in(checkout, WHERE)}")
linked, whole = os.path.join(out, "places", "d", "component", "jef-sure__dgx-ge"), os.path.join(out, "places", "e", COMPONENTS, "jef-sure__dgx-ge")
try:
    os.makedirs(linked)
    os.symlink(os.path.join(checkout, "tools"), os.path.join(linked, "tools"))
    os.makedirs(os.path.dirname(whole))
    os.symlink(checkout, whole)
except OSError as e:  # Windows without the right to make links
    print(f"test_pack_rules.py: an engine by links skipped ({e})")
else:
    for engine, where in ((linked, ("d", "component")), (whole, ("e", MANAGED))):
        said = run_in(engine, WHERE)
        check("ValueError" in said and beside not in said, f"an engine by links, nothing beside it: {said}")
        copy = copy_of(*where, NAME)
        check(run_in(engine, WHERE) == copy, f"an engine by links: {run_in(engine, WHERE)}")

# two copies: the songs are made by the one that is named (the other's ready set of instruments is another)
engine, other = os.path.join(out, "places", "b", COMPONENTS, "jef-sure__dgx-ge"), copy_of("f", "other")
with open(os.path.join(other, "tools", "music_sets", "chip.mml"), "w") as f:
    f.write("#synth chip\n@1 lead = noise\n")
SONG = "from dgx_ge_pack import Pack\np = Pack('T')\np.add_music('a', '#synth chip\\n#set chip\\nA @lead c')\nprint(p.music_data[0][10])"
check((run_in(engine, SONG), run_in(engine, SONG, managed), run_in(engine, SONG, other)) == ("1", "1", "4"), f"two copies, the one named: {run_in(engine, SONG, other)}")
# a copy a script has taken already stays in Python for good: another one named after it is not passed over in silence
said = run_in(engine, f"sys.path.insert(0, {os.path.join(managed, 'tools')!r})\nimport fm_synth_music\n{SONG}", other)
check("ValueError" in said and all(w in said for w in (os.path.join(managed, "tools"), os.path.join(other, "tools"))), f"another copy taken before: {said}")

# the expressions of tiles in Tcl ($mod): the packer works them out for all they read, the pack has a table of answers
TILE_FIELDS = {"lo": ("mod", 0, 4), "hi": ("mod", 4, 4), "tone": ("variant", 4, 2), "wide": ("variant", 8, 12), "wider": ("variant", 8, 13)}


def tiles_of(*pieces, bodies=()):
    """The blob of a set of one tile of pieces, each a picture with more given."""
    pack = Pack("T")
    hero = pack.add_set("hero", [(255, 255, 255)])
    pack.add_image("one", hero, 1, 1, [1], 1)
    pack.add_tileset("TILES", 8, 8, [{"name": "tile", "bodies": list(bodies), "pieces": [{"image": 0, "slot": 0, **pc} for pc in pieces]}], ["back"], TILE_FIELDS)
    return dict(pack.blobs)["TILES"]


def tables_of(blob):
    """The expressions' part of the blob, and the places in it the pieces name: (dx, dy, pick, color, when) of each."""
    version, _, _, tiles, _, pieces, conds, pictures, listed, exprs, distinct, _ = struct.unpack_from("<12H", blob, 4)
    check(version == 10, f"the version of the tiles: {version}")
    first = 28 + tiles * 48
    at = first + pieces * 32 + distinct * 2 + pictures * 4 + conds * 6 + listed * 2
    return blob[at:at + exprs], [[struct.unpack_from("<H", blob, first + i * 32 + k)[0] for k in (8, 10, 24, 26, 30)] for i in range(pieces)]


def answer(part, at, mod, variant=0):
    """What a table answers in a cell, read as the format is told in dgx_ge_tiles.h."""
    fields, width, low = struct.unpack_from("<BBh", part, at)
    index = shift = 0
    for k in range(fields):
        word, first, bits = part[at + 4 + 3 * k:at + 7 + 3 * k]
        index |= ((mod, variant)[word] >> first & ((1 << bits) - 1)) << shift
        shift += bits
    answers = part[at + 4 + 3 * fields:]
    if not width:
        return low + (answers[index >> 3] >> (index & 7) & 1)
    return low + int.from_bytes(answers[index * width:(index + 1) * width], "little")


part, refs = tables_of(tiles_of({"dx": "$mod / 4", "dy": "round(-$mod / 4.0)"}, {"dx": "$lo - 300 * $hi", "when": "$mod > 3 && $tone == 2"},
                                {"dx": "$mod / 4", "dy": "-$mod / 4.0"}))
check(answer(part, refs[0][0], 7) == 1 and answer(part, refs[0][0], 255) == 63, "$mod / 4 of whole numbers")
check(answer(part, refs[0][1], 2) == -1 and answer(part, refs[0][1], 1) == 0, "a half goes away from zero")
check(all(answer(part, refs[1][0], m) == (m & 15) - 300 * (m >> 4) for m in range(256)), "a table of two bytes, two fields of a word")
check(all(answer(part, refs[1][4], m, v << 4) == (m > 3 and v == 2) for m in range(256) for v in range(4)), "a table of bits, of both words")
check(refs[2][0] == refs[0][0] and refs[2][1] == refs[0][1], f"equal answers are kept once: {refs}")
part, refs = tables_of(tiles_of({"dx": "$lo + $mod", "dy": "$wide"}))
check(part[refs[0][0]:refs[0][0] + 7] == bytes((1, 2, 0, 0, 0, 0, 8)) and answer(part, refs[0][0], 0xF3) == 0xF6, "bits read by two names are asked once")
check(answer(part, refs[0][1], 0, 0xABC00) == 0xABC, "12 bits read")
part, refs = tables_of(tiles_of({"when": "$lo >= 0", "dx": "3 * $lo - $lo * 3 - 2.5"}))
check(not part and refs == [[0xFFFF] * 5], f"the same for every cell needs no table: {part} {refs}")
for what, piece, said_words in (
        ("the whole variant", {"dx": "$variant"}, ("tile tile", "variant", "field")),
        ("13 bits", {"dx": "$wider"}, ("tile tile", "13", "12")),
        ("a division by a field that is 0", {"dx": "8 / $lo"}, ("tile tile", "8 / $lo", "lo = 0", "divide by zero")),
        ("not a number", {"dx": '$lo > 3 ? "a" : 1'}, ("tile tile", "lo = 4")),
        ("no answer of 16 bits", {"dx": "$mod * 1000"}, ("tile tile", "$mod * 1000")),
        ("a field there is not", {"dx": "$nope + 1"}, ("tile tile", "nope", "lo")),
        ("broken", {"dx": "$lo + "}, ("tile tile", "$lo + ")),
        ("a name with no $", {"dx": "$lo + tone"}, ("tile tile", "$tone", "dgx_ge_anim_tcl.py")),
        ("the words of the old language", {"when": "$lo > 1 and $hi > 1"}, ("tile tile", "and", "dgx_ge_anim_tcl.py")),
        ("never drawn", {"when": "$lo > 15"}, ("tile tile", "never")),
        ("a pick that is always the same", {"pick": "$lo - $lo", "pictures": [0]}, ("tile tile", "constant"))):
    refused(f"tiles, {what}", lambda: tiles_of(piece), said_words)


# what of a tile hides an actor behind it (hides): written after all the rest, and only then is the blob of version 11
def hiding(*boxes, **more):
    pack = Pack("T")
    hero = pack.add_set("hero", [(255, 255, 255)])
    pack.add_image("one", hero, 1, 1, [1], 1)
    pack.add_tileset("TILES", 8, 8, [{"name": "plain", "pieces": []}, {"name": "tile", **{"hides": list(boxes), "pieces": [], **more}}], ["back"], TILE_FIELDS)
    return dict(pack.blobs)["TILES"]


bare, blob = hiding(), hiding({"dx": 1, "dy": -3, "w": 7, "h": 5, "slant": [2, 1], "around": {"left": "empty"}, "for": [0, 3]}, {"w": 8, "h": 3, "when": "$lo < 2"})
check(struct.unpack_from("<H", bare, 4)[0] == 10 and struct.unpack_from("<HH", blob, 4)[0] == 11, "the version says whether tiles hide")
check(struct.unpack_from("<H", blob, 28)[0] == 2 and struct.unpack("<HhhHHbbHBBHBB", blob[-40:-20]) == (1, 1, -3, 7, 5, 2, 1, 0xFFFF, 9, 0, 0, 1, 0),
      f"an edge that hides: {struct.unpack('<HhhHHbbHBBHBB', blob[-40:-20])}")
last = struct.unpack("<HhhHHbbHBBHBB", blob[-20:])
check(last[:7] == (1, 0, 0, 8, 3, 0, 0) and last[7] != 0xFFFF and last[8:] == (0, 0, 1, 0, 0), f"a box that hides, sometimes: {last}")
for what, one, said_words in (
        ("no size", {"w": 0, "h": 3}, ("tile tile", "hides", "0 x 3")),
        ("a slant of no rows", {"w": 4, "h": 3, "slant": [2, 0]}, ("tile tile", "slant", "[2, 0]")),
        ("a slant of three", {"w": 4, "h": 3, "slant": [2, 1, 1]}, ("tile tile", "slant")),
        ("a slant too long", {"w": 4, "h": 3, "slant": [200, 1]}, ("tile tile", "slant", "127")),
        ("a kind there is not", {"w": 4, "h": 3, "for": [8]}, ("tile tile", "for", "0..7")),
        ("a kind that is no list", {"w": 4, "h": 3, "for": 0}, ("tile tile", "0..7")),
        ("a place too far", {"dx": 40000, "w": 4, "h": 3}, ("tile tile", "40000")),
        ("a slant that is a number", {"w": 4, "h": 3, "slant": 5}, ("tile tile", "slant")),
        ("an expression for its place", {"dx": "$lo", "w": 4, "h": 3}, ("tile tile", "dx", "number")),
        ("never", {"w": 4, "h": 3, "when": "$lo > 15"}, ("tile tile", "never")),
        ("a word there is not", {"w": 4, "h": 3, "slope": [2, 1]}, ("tile tile", "slope"))):
    refused(f"tiles that hide, {what}", lambda: hiding(one), said_words)
refused("tiles that hide, no list of boxes", lambda: hiding(hides={"w": 4, "h": 3}), ("tile tile", "hides", "list"))
refused("a piece that hides from a part of a number", lambda: hiding(pieces=[{"image": 0, "slot": 0, "hides": [1.0]}]), ("tile tile", "hides", "0..7"))
# a piece that hides by its points: a record of its number, of no width, after the boxes of its tile
bars = hiding({"w": 8, "h": 3}, pieces=[{"image": 0, "slot": 0}, {"image": 0, "slot": 0, "hides": [1, 2]}, {"image": 0, "slot": 0, "hides": True}])
check(struct.unpack_from("<HH", bars, 4)[0] == 11 and struct.unpack_from("<H", bars, 28)[0] == 3 and
      [struct.unpack("<HhhHHbbHBBHBB", bars[at:len(bars) + at + 20]) for at in (-40,)] == [(1, 0, 0, 0, 1, 0, 0, 0xFFFF, 6, 0, 0, 0, 0)] and
      struct.unpack("<HhhHHbbHBBHBB", bars[-20:]) == (1, 0, 0, 0, 2, 0, 0, 0xFFFF, 0, 0, 0, 0, 0), "pieces that hide")
check(hiding(pieces=[{"image": 0, "slot": 0, "hides": False}]) == hiding(pieces=[{"image": 0, "slot": 0}]), "a piece that says it hides nothing")
# "here": who stands in the cell of the tile, by itself or beside the numbers
here = hiding({"w": 8, "h": 3, "for": ["here"]}, {"w": 8, "h": 3, "for": [1, "here"]}, pieces=[{"image": 0, "slot": 0, "hides": ["here", 0]}])
check([struct.unpack("<HhhHHbbHBBHBB", here[at:at + 20])[8:10] for at in range(len(here) - 60, len(here), 20)] == [(0, 1), (2, 1), (1, 1)], "what hides who stands there")
refused("a tile that hides from a word there is not", lambda: hiding({"w": 8, "h": 3, "for": ["there"]}), ("tile tile", "hides", "there", "here"))
refused("a piece that hides from a word, no list", lambda: hiding(pieces=[{"image": 0, "slot": 0, "hides": "here"}]), ("tile tile", "hides", "list"))
refused("a piece that hides from a kind there is not", lambda: hiding(pieces=[{"image": 0, "slot": 0, "hides": [8]}]), ("tile tile", "hides", "0..7"))
refused("a piece that hides from what is no list", lambda: hiding(pieces=[{"image": 0, "slot": 0, "hides": "bars"}]), ("tile tile", "hides", "bars"))

refused("tiles, a body never there", lambda: tiles_of(bodies=[{"w": 8, "h": "$lo", "when": "$lo > 15"}]), ("a body", "never"))

print("test_pack_rules.py: ok" if not failed else "test_pack_rules.py:\n  " + "\n  ".join(failed))
sys.exit(1 if failed else 0)
