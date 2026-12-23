"""
Music in the packer: Pack.add_music, its names in the header, the blob SOUNDS of version 2 with music and of version 1,
as before, without; a document's musics beside it; the script's music and the expression music; the explainer's words
for them. The notes themselves are tested where their assembler is, in fm-synthesizer (test/host/test_music.py there).
"""
import json
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools"))
from dgx_ge_anim import AnimError, assemble as assemble_anim  # noqa: E402
from dgx_ge_explain import explain  # noqa: E402
from dgx_ge_pack import Pack  # noqa: E402
from dgx_ge_synth import synth_module  # noqa: E402

notes = synth_module("fm_synth_music")
failed = []


def check(ok, what):
    if not ok:
        failed.append(what)


def assemble(text):
    """The songs of this test are of the chip (the synthesizer when none is named is FM)."""
    return notes.assemble(text, "chip")


# the pack: musics by name in the header, their songs after the sounds (SOUNDS 2); none: SOUNDS 1 as before
p = Pack("T")
p.set_music_synth("chip")  # its songs are of the chip, as this test reads them
p.add_sound("beep", samples=[0, 1000, -1000, 0], rate=8000, codec="pcm8")
plain = p._sounds_blob()
check(plain[:8] == struct.pack("<IHH", 0x4E534744, 1, 1) and struct.unpack_from("<I", plain, 8)[0] == 8 + 12, "SOUNDS 1 without music")
p.add_anim("PLAYER", "script go\n    music theme\n    goto go if music >= 0\n    music stop\n    hold\n")
check(p.musics == ["theme"], f"a script names a music: {p.musics}")
check(p._sounds_blob() == plain, "musics named only: SOUNDS 1, as before")
check(p.add_music("jingle", "A c d e") == 1 and p.add_music("theme", "A t200 c") == 0, "add_music: the numbers of the names")
try:
    p.add_music("jingle", "A c")
    check(False, "a music given its notes twice")
except ValueError as e:
    check("twice" in str(e), f"twice: {e}")
try:
    p.add_music("bad", "A c\nA x", path="music/bad.mml")
    check(False, "an MML error")
except notes.MusicError as e:
    check(str(e).startswith("music/bad.mml: line 2, column 3:"), f"an error of a file: {e}")
check(p.add_music("later") == 2, "a name only")
blob = p._sounds_blob()
magic, version, sounds, musics, zero = struct.unpack_from("<IHHHH", blob)
check(version == 2 and sounds == 1 and musics == 3 and zero == 0, f"SOUNDS 2: {version} {sounds} {musics}")
off, size = struct.unpack_from("<II", blob, 12 + 12)
check(blob[off:off + size] == assemble("A t200 c"), "the song of a music where its entry says")
check(struct.unpack_from("<I", blob, 12)[0] == 12 + 12 + 8 * 3, "the sound's samples after the musics' entries")
check(struct.unpack_from("<II", blob, 12 + 12 + 16) == (0, 0), "a name only: no song")
header = p.header("T")
check("#define T_MUSIC_THEME 0" in header and "#define T_MUSIC_JINGLE 1" in header and "#define T_MUSIC_COUNT 3" in header, header)
# the anim: music <name> the number, music stop 255; the expression music, not for a path
code = assemble_anim("script go\n    music theme\n    music stop\n    music theme 500ms\n    music stop 2s\n    music volume 30% 500ms\n"
                     "    music volume 100%\n    hold\n", musics=["x", "theme"]).blob
check(all(bytes(b) in code for b in ([45, 1, 0, 0], [45, 255, 0, 0], [45, 1, 0xF4, 1], [45, 255, 0xD0, 7], [46, 30, 0xF4, 1], [46, 100, 0, 0])),
      "music, its fade, its level in the blob")
for bad in ("script go\n    music\n    hold\n", "script go\n    music 3\n    hold\n", "script go\n    path x: music, y: 0\n    hold\n",
            "script go\n    music theme 66s\n    hold\n", "script go\n    music theme 5\n    hold\n", "script go\n    music volume 101%\n    hold\n",
            "script go\n    music volume 30\n    hold\n", "script go\n    music theme 1s 2s\n    hold\n"):
    try:
        assemble_anim(bad)
        check(False, f"refused: {bad!r}")
    except AnimError:
        pass
check(bytes([53]) in assemble_anim("param p 0\nscript go\n    set p music + 1\n    hold\n").blob, "the expression music")
check(bytes([53]) not in assemble_anim("param music 0\nscript go\n    set music music + 1\n    hold\n").blob, "a param named music is the param")

# a document's musics: music/<name>.mml beside it, or a name only (a warning at the write)
here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "build", "music_doc")
os.makedirs(os.path.join(here, "music"), exist_ok=True)
with open(os.path.join(here, "music", "theme.mml"), "w") as f:
    f.write("@1 = triangle\nA @1 c e g\n")
with open(os.path.join(here, "game.json"), "w") as f:
    json.dump({"format": "dgx-ge-sprites", "formatVersion": 1, "name": "g", "sets": [], "synth": "chip", "music": ["theme", "later"]}, f)
d = Pack("D")
d.add_sprites(os.path.join(here, "game.json"))
check(d.musics == ["theme", "later"] and d.music_data[0] == assemble("@1 = triangle\nA @1 c e g\n") and d.music_data[1] is None, f"a document's: {d.musics}")
d.write(os.path.join(here, "d.pack"), os.path.join(here, "d.h"), os.path.join(here, "d.sounds"))
check(any("later" in w and "never" in w for w in d.warnings), f"a name without notes warned: {d.warnings}")
with open(os.path.join(here, "d.sounds"), "rb") as f:
    check(f.read()[4] == 2, "the songs in the file of the sounds")

for name in ("stop", "volume", "a b"):
    try:
        Pack("N").add_music(name, "A c")
        check(False, f"a music named {name!r}")
    except ValueError:
        pass

# the explainer
for lang, words in (("ru", ["играет музыку `theme`", "если музыка ещё играет", "музыка смолкает", "(смена затуханием за 500ms)",
                            "громкость музыки — 30% от настройки за 1s"]),
                    ("en", ["plays the music `theme`", "if a music still plays", "the music stops", "(fading over 500ms)",
                            "the music at 30% of its volume over 1s"])):
    text = explain("script go\n    music theme\nlabel w\n    frame 0 10ms\n    goto w if music >= 0\n    music stop\n    music theme 500ms\n"
                   "    music volume 30% 1s\n    hold\n", lang)
    for w in words:
        check(w in text, f"{lang}: {w!r} in {text}")

if failed:
    print("\n".join(failed))
    sys.exit(1)
print("test_music.py: ok")
