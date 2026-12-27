"""A small pack for test_pack.c: three sets, pictures of every depth, a blob."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_pack import Pack  # noqa: E402
from dgx_ge_graph import Graph  # noqa: E402

pack = Pack("TEST")


def kinds(*names):
    """Kinds of kinds/test, added to the pack here, each <name>.tcl of the class of that name."""
    pack.add_kinds([(name, os.path.join(here, name + ".tcl")) for name in names], later=LATER)


def dialogs(*names):
    pack.add_dialogs([os.path.join(here, "dialogs", name + ".tcl") for name in names])


here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "kinds", "test")
LATER = {"exit": ["start", "checkpoint", "next"], "timer": ["clock", "alarm", "bomb", "down"]}  # added after the kinds that name them
# the game's variables (test_game_vars.c): a score, a light, one near the top of 32 bits; and the settings of its pages
pack.add_variable("score", 5)
pack.add_variable("light", 2)
pack.add_variable("big", 2147483000)
pack.add_variable("sound", 1)
pack.add_variable("volume", 2)
hero = pack.add_set("HERO", [(255, 0, 0), (0, 255, 0), (0, 0, 255)])
wide = pack.add_set("WIDE", [(i, i, i) for i in range(1, 201)])
pack.add_set("TINY", [(1, 2, 3), (4, 5, 6)])  # after a wide one: the colors of all the sets laid one after another (test_glue.c)
pack.add_image("ONE", hero, 9, 2, [1, 0, 1, 0, 0, 0, 0, 0, 1,  0, 1, 0, 0, 0, 0, 0, 0, 0], 1, (4, 1))
pack.add_image("FOUR", hero, 3, 2, [1, 0, 3,  2, 2, 0], 4, (0, 1))
pack.add_image("EIGHT", wide, 2, 1, [200, 7], 8, (-3, 5))
pack.add_blob("LEVEL", b"hello, level")
four, one, eight = 1, 0, 2
pack.name_mask(1, "BODY")
pack.name_mask(2, "BLADE")
pack.add_mask(four, 2, 3, -1, 2, 1, [1, 1])                       # a blade beyond the picture
pack.add_mask(four, 1, 0, -1, 3, 2, [1, 0, 1,  1, 1, 0])
pack.add_mask(one, 1, -4, -1, 9, 2, [1, 0, 1, 0, 0, 0, 0, 0, 1,  0, 1, 0, 0, 0, 0, 0, 0, 0])
pack.add_meets("""
    foreign BLADE BODY   # a blade of one side cuts a body of another
    own 1 1              # bodies of one side bump
""")
pack.add_point(four, "hand", 3, -2, 2)     # before the body
pack.add_point(one, "hand", -1, 0, -1)     # behind it
pack.add_point(eight, "hand", 1, 1)        # where EIGHT is held
pack.add_point(eight, "hand", 1, 1)        # given again the same: nothing
kinds("DART")
kinds("HERO")
# a set of tiles of 8 x 8: a block solid all round, a floor solid at its top drawn before the people
pack.add_tileset("TILES", 8, 8, [
    {"name": "block", "kind": 5, "solid": {"top": True, "left": True, "right": True, "bottom": True}, "pieces": [(four, 0, 0, 0, 0)]},
    {"name": "floor", "kind": 6, "solid": {"top": True}, "pieces": [(four, 2, -6, 1, 3), (four, 4, 0, 0, 0)]},
    # rules: a lip only where above is empty; a door by its modifier; water going round; a decoration of variant 1;
    # a gate raised by mod / 4
    {"name": "rules", "kind": 7, "pieces": [
        {"image": eight, "dx": 0, "dy": -7, "slot": 0, "around": {"up": "empty"}},
        {"by_mod": [one, four, eight, None], "slot": 0},
        {"cycle": [(one, 100), (four, 300)], "slot": 1},
        {"image": eight, "dx": 5, "dy": -2, "slot": 0, "variant": 1},
        {"image": four, "dx": 1, "dy": "-$mod / 4.0", "slot": 1, "around": {"left": "not block", "down": ["block", "floor"]}},
    ]},
    # a body at step 1, a silhouette of color 2 of its set; an edge laid with the cell on the right, at step 0, as a card
    {"name": "edge", "kind": 8, "pieces": [
        {"image": four, "slot": 0, "step": 1, "draw": "silhouette", "color": 2},
        {"image": four, "dx": 9, "slot": 0, "with": "right", "step": 0, "draw": "card"},
    ]},
    # decoration by fields of the variant: a mark picked by bits 4..5, moved by bits 0..3; a fill of 3 x 2 in color mark + 1
    {"name": "decor", "kind": 9, "pieces": [
        {"pick": "$mark", "pictures": [None, one, four], "dx": "$shift", "slot": 0},
        {"draw": "fill", "size": [3, 2], "dx": 1, "slot": 1, "color": (hero, "$mark + 1")},
        {"image": eight, "slot": 0, "when": "$mark >= 2 && $shift != 3"},
    ]},
    # for sight only: a slab that closes its bottom (a ceiling), a door frame that closes its right; neither stops
    {"name": "slab", "kind": 10, "closes": {"bottom": True}, "pieces": []},
    {"name": "frame", "kind": 11, "closes": {"right": True}, "pieces": []},
    # bodies: a plate 2 high whose bottom is 2 above the bottom of the cell; a gate, a strip at the right let down as far
    # as its modifier says (8 - mod high), none at all from 6 on (high enough to pass)
    {"name": "plate", "kind": 12, "bodies": [{"dx": 0, "dy": -2, "w": 8, "h": 2}], "pieces": []},
    {"name": "gate", "kind": 13, "bodies": [{"dx": 6, "dy": 0, "w": 2, "h": "8 - $mod", "when": "$mod < 6"}], "pieces": []},
    # a shelf: a slab 2 high at the top of the cell, from its middle to the middle of the next cell (a body reaching out of its cell)
    {"name": "shelf", "kind": 14, "bodies": [{"dx": 4, "dy": -6, "w": 8, "h": 2}], "pieces": []},
    # for a look only (sense ... seen): a thicket, a point through it costs 4; a hedge nothing is seen through
    {"name": "thicket", "kind": 15, "veil": 3, "pieces": []},
    {"name": "hedge", "kind": 16, "veil": 7, "pieces": []},
    # a plate only for mask 2 (one of some masks: a person's floor as its rules say), beside one for every mask at its left half
    {"name": "ward", "kind": 15, "bodies": [{"dx": 0, "dy": -2, "w": 8, "h": 2, "for": [2]}, {"dx": 0, "dy": -2, "w": 4, "h": 2}],
     "pieces": []},
    # a door: closes nothing, stops nothing; its opening 12 wide (4 into the next cell), 6 - mod high from the bottom
    {"name": "door", "kind": 16, "opening": {"dx": 0, "dy": 0, "w": 12, "h": "6 - $mod"}, "pieces": []},
    # a ledge that hides what is behind it: its left edge slanted, two points right a row up, 6 rows; a lip of 2 rows under
    # it, whole; both only where left of it is empty; and for kind 1 alone a strip at its right, slanted down to the left,
    # that is there while its modifier is under 4
    {"name": "ledge", "kind": 17, "pieces": [], "hides": [
        {"dx": 0, "dy": -2, "w": 8, "h": 4, "slant": [2, 1], "around": {"left": "empty"}},
        {"dx": 0, "dy": 0, "w": 8, "h": 2, "around": {"left": "empty"}},
        {"dx": 4, "dy": -4, "w": 4, "h": 4, "slant": [-1, -1], "for": [1], "when": "$mod < 4"},
    ]},
    # bars: a piece raised by its modifier that hides by its points who is behind 2; one on a card, laid with the cell on
    # the right, that hides from all; a fill, there while the modifier is under 2, behind 2; and one that hides nothing
    {"name": "bars", "kind": 18, "pieces": [
        {"image": four, "dx": 1, "dy": "-$mod", "slot": 1, "hides": [2]},
        {"image": one, "dx": 8, "dy": 0, "slot": 1, "draw": "card", "with": "right", "hides": True},
        {"draw": "fill", "size": [3, 2], "dx": 0, "dy": -6, "slot": 1, "when": "$mod < 2", "hides": [2]},
        {"image": four, "dx": 4, "dy": 0, "slot": 0},
    ]},
    # a tree that hides far from its cell: a trunk 20 wide from 12 left of it, its top three cells up; a leaf raised by
    # its modifier up to 30 more
    {"name": "tree", "kind": 19, "pieces": [
        {"image": four, "dx": 0, "dy": "-2 * min($mod, 15)", "slot": 1, "step": 1, "hides": [3]},
    ], "hides": [{"dx": -12, "dy": 0, "w": 20, "h": 27, "for": [3]}]},
    # a grating: its bars hide who stands in its cell; its post does too, and who is behind 1
    {"name": "grating", "kind": 20, "pieces": [{"image": four, "dx": 0, "dy": 0, "slot": 1, "hides": ["here"]}],
     "hides": [{"w": 2, "h": 8, "for": ["here", 1]}]},
], ["back", "front"], fields={"shift": ("variant", 0, 4), "mark": ("variant", 4, 2)})
# expressions of the bits of a cell, a tile each: test_tiles.c works each out by itself in every cell
pack.add_tileset("ANSWERS", 8, 8, [
    {"name": f"answer{i}", "pieces": [{"image": eight, "slot": 0, "dx": answer}]} for i, answer in enumerate((
        "-$mod / 4.0",
        "$shift",
        "$mark",
        "$mark + 1",
        "$mark >= 2 && !($shift == 3)",
        "8 - $mod",
        "$mod < 6",
        "6 - $mod",
        "$mod * 100 - 12000",
        "$mod / 2.0",
        "0 - $mod / 2.0",
        "$mod % 7 - 3",
        "($mod & 0x0F) | ($shift & 3)",
        "$mod == 3 || $shift == 5",
        "$nibble > 6 ? -$shift : $mark * 3",
        "min($shift, 9) - max($mark, 1)",
        "abs($shift - 8) * 2",
        "sin($mod / 10.0) * 100",
        "cos($shift) * 30",
        "sqrt($mod) * 3",
        "exp(-$shift / 4.0) * 200",
        "$top - $shift",
        "$top * 1000 - 8000",
        "$shift ^ $mark",
        "bits($mod)",
        "($mod >> 2) & 7",
        "$nibble * 16 + $shift",
        "$mod - $nibble",
        "0.5 - $mark",
        "$shift > 7 ? 0.4 : 0.6"))
], ["back"], fields={"shift": ("variant", 0, 4), "mark": ("variant", 4, 2), "top": ("variant", 28, 4), "nibble": ("mod", 4, 4)})
kinds("KNIFE")
kinds("CARRIER")
kinds("HEAP")
# dialogs: a translation for the dialog post, its strings in the language of the pack; the same msgid in another
# dialog (other) is another context: not translated there
pack.translate(os.path.join(os.path.dirname(__file__), "test.po"))
dialogs("post")
# the style talk made (alert is named by post and never made: the default one); the game's first font
pack.add_style("talk", place=(10, -10, 200, 43), padding=(2, 2, 2, 2), font="TerminusTTFMedium12", scale=(2, 1), wait_ms=4000,
               fill=(0, 0, 80), border=(255, 255, 0), border_width=2, text=(255, 255, 255), bar=(0, 128, 0), name_color=(255, 0, 0),
               show_name=True, appear="letters", letter_ms=20, align="middle")
# a frame of a picture: 4 x 3 of hero, cut by insets 1 into nine (its middle 2 x 1)
pack.add_image("BOX", hero, 4, 3, [1, 2, 2, 3,  2, 0, 0, 2,  3, 2, 2, 1], 4, (0, 0))
pack.add_style("boxed", frame="picture", picture="BOX", insets=(1, 1, 1, 1), place=(10, 20, 40, 30), padding=(3, 3, 3, 3),
               font="TerminusTTFMedium12", fill=(1, 2, 3), border=(4, 5, 6))
# a portrait: a part of FOUR as a picture of its own; a style that shows it on the left in a room of 6, a dialog of a role
# with a face and one without
pack.add_crop("FACE", "FOUR", 1, 0, 2, 2, (0, 1))
# a soft pen: handwriting in 8 bits a point; the same asked of a font of pixels stays 1 bit
pack.add_style("inked", place=(0, 0, 120, 40), padding=(2, 2, 2, 2), font="font0ss", scale=(20, 12), pen="soft",
               fill=(200, 180, 120), text=(40, 20, 0))
pack.add_style("pixels_soft", place=(0, 0, 120, 40), padding=(2, 2, 2, 2), font="TerminusTTFMedium12", pen="soft")
pack.add_style("faced", place=(0, 0, 60, 30), padding=(2, 2, 2, 2), font="TerminusTTFMedium12", portrait="left", portrait_width=6,
               appear="letters", letter_ms=20)
dialogs("faces")
dialogs("other")
dialogs("rest")
kinds("SETTINGS")
kinds("SWITCH")
kinds("SLIDER")
dialogs("page")
# text fields of the game: one smaller than the engine edits at most, one larger (DGX_GE_FIELD_BYTES, 32: so much of it
# typed); answers with them, the second on to a line when it is done; a choice with a time, which waits while a field
# is edited
pack.add_field("name", 8, letters="abcdefghijklmnopqrstuvwxyz\u00e9")
pack.add_field("motto", 40, letters="abcdefghijklmnopqrstuvwxyz ")
dialogs("names")
dialogs("clock")
dialogs("swap")
dialogs("loud")
dialogs("tale")
dialogs("many")
kinds("LATCH")
kinds("FLICKER")
# links of a map: a source from 0 sets cells 1 (its event), 2 (break, its own) and, last, 3 (its event, staying 100);
# a source from 3 sets cell 0 only; a place kept for nobody before it
pack.add_links("LINKS", [(1, None, False, None), (2, "break", False, None), (3, None, True, 100), (None, None, False, None), (0, None, True, None)])
# a graph of scenes: a hall of two rooms (its data the blob LEVEL) and a cellar; the rooms side by side, both ways; a
# hatch of the first one way down to the cellar, over a slope, falling; the hall's rules: died twice, back at the mark,
# the third time from the start (and counting anew); its end leads to the cellar
graph = Graph("WORLD")
kinds("HALL")
graph.map("hall", data="LEVEL", rules="HALL")
graph.map("cellar", number=12)
kinds("TINTER")
kinds("COIN")
kinds("SABRE")
kinds("FLASK")
kinds("CRATE")
kinds("VENOM")
kinds("TAKER")
kinds("WARDEN")
h1, h2, c1 = graph.scene("hall", 1), graph.scene("hall", 2, on_enter="end"), graph.scene("cellar", 1)
graph.side(h1, "right", h2)
graph.side(h2, "left", h1)
graph.leave(h1, "right", "end")      # told as one leaves the first room to the right
graph.leave(h2, "down", "death")     # no scene below: an edge out of the map
graph.exit(c1, "lift", h1, "start", "seamless")
graph.exit(h1, "hatch", c1, "slope", "fade")
graph.exit("hall", "start", h1, "start")
graph.exit("hall", "checkpoint", h2, "mark")
graph.exit("hall", "next", c1, "slope", "fade", ms=250)  # its fade as long as that, the hatch's the engine's
graph.entry(h1, "start", 10, 20)
graph.entry(h2, "mark", 5, 6, left=True, fires=3)
graph.entry(c1, "slope", 40, 0, arrive="fall")
graph.start(h1, "start")
pack.add_graph(graph)
# the constants of the game: what the engine's parts take as they are, and one of its own; given again, its place kept
pack.add_game(kinds=16, lives=4, minutes=50)
pack.add_game(minutes=60, timers=3)
kinds("WATCH")
# sounds: two names only (they play nothing), then some with samples: 8 bits as given, a tone in ADPCM, stereo as the
# middle and the side (the side at half the rate), one going round
assert pack.add_sound("step") == 0 and pack.add_sound("splash") == 1
import math  # noqa: E402
TONE = [0, 256, -256, 32512, -32768, 1024]
BEEP = [int(9000 * math.sin(i / 7)) for i in range(200)]
WIDE = [(int(8000 * math.sin(i / 5)), int(-4000 * math.sin(i / 5) + 3000 * math.sin(i / 3))) for i in range(64)]
HUM = [256, 512, 768, 1024]
pack.add_sound("tone", samples=TONE, rate=8000, codec="pcm8")
pack.add_sound("beep", samples=BEEP, rate=8000)
pack.add_sound("wide", samples=WIDE, rate=22050, stereo=True)
pack.add_sound("hum", samples=HUM, rate=8000, codec="pcm8", loop=True)
pack.add_sound("hush", samples=HUM, rate=8000, codec="pcm8", gain=0.5)  # half as loud: 128 256 384 512, in 8 bits 0 256 256 512
pack.add_timer("clock", every="1s", start="game")
pack.add_timer("bomb", once="5s", event="boom")
pack.add_timer("alarm", every="500ms", until="2s", reset="scene", event="ring")
kinds("BUTTON")
pack.add_timer("down", once="300ms", reset="map", event="release")
kinds("WAVE")
# chasing: the waving one hears the hero 50 points off, follows by the sides (20 near them) and doors, two scenes from
# home at most, calm after 3 s out of hearing; the hero (as an enemy) sees, follows only down, past the floor already
pack.add_chase("WAVE", sense="hearing", sides=("left", "right", "doors"), hearing=50, near={"left": 20, "right": 20}, steps=2, calm="3s")
pack.add_chase("HERO", sense="sight", sides=("down",), near={"down": -1})
pack.add_show("SHOW", pictures=[{"picture": "FOUR", "x": 10, "y": 20, "layer": 0}, {"picture": "ONE", "x": 30, "y": 20, "layer": 0, "color": 3}],
              actors=[{"name": "a", "kind": "WAVE", "x": 50, "y": 60, "layer": 1}, {"name": "b", "kind": "WAVE", "x": 80, "y": 60, "flip": True, "layer": 1}],
              cues=[("1s", "end", None), ("700ms", "b", "wave"), (300, "a", "wave")])
kinds("CALLER")
pack.add_show("CALLS", pictures=[], actors=[{"name": "a", "kind": "CALLER", "x": 50, "y": 60}, {"name": "b", "kind": "CALLER", "x": 80, "y": 60}],
              cues=[(300, "a", "call"), (450, "b", "call"), ("1s", "end", None)])
# a show of pictures alone, no actors: it lasts until its end
pack.add_show("STILL", pictures=[{"picture": "FOUR", "x": 0, "y": 1, "layer": 0}], actors=[], cues=[("2s", "end", None)])
# a crowd: a wolf that hunts sheep, sheep that run from it (they sense each other: made together), a mother that bears,
# a walker turned by the bounds of its world
wolf = pack.add_image("WOLFP", hero, 5, 5, [1] * 25, 4, (2, 2))
sheep = pack.add_image("SHEEPP", hero, 3, 3, [2] * 9, 4, (1, 1))
pack.add_mask(wolf, 1, -2, -2, 5, 5, [1] * 25)          # its body
pack.add_mask(wolf, 2, 3, -1, 2, 3, [1] * 6)            # its jaws, before it
pack.add_mask(sheep, 1, -1, -1, 3, 3, [1] * 9)
kinds("SHEEP", "WOLF", "MOTHER", "WALKER")
pack.add_crowd("FIELD", 8, (0, 0, 200, 150), seed=3,
               kinds=[{"kind": "WOLF", "side": 1, "layer": 1, "by_y": True}, {"kind": "SHEEP", "side": 2, "layer": 1, "damage": "hp", "by_y": True}],
               groups=[{"kind": "WOLF", "count": 1, "area": (10, 10, 20, 20)}, {"kind": "SHEEP", "count": 3, "area": (120, 80, 60, 50), "flip": "either"}])
pack.add_crowd("NURSERY", 2, (0, 0, 100, 100), kinds=[{"kind": "MOTHER", "side": 3}, {"kind": "SHEEP", "side": 2}],
               groups=[{"kind": "MOTHER", "area": (50, 50, 1, 1)}])
kinds("MARKER", "LOOKOUT")
pack.add_crowd("BLIND", 2, (0, 0, 80, 32), kinds=[{"kind": "LOOKOUT", "side": 5}, {"kind": "MARKER", "side": 6}],
               groups=[{"kind": "LOOKOUT", "area": (8, 16, 1, 1)}, {"kind": "MARKER", "area": (58, 16, 1, 1)}])
pack.add_crowd("PEN", 1, (0, 0, 60, 40), kinds=[{"kind": "WALKER", "side": 4}], groups=[{"kind": "WALKER", "area": (30, 20, 1, 1)}])
# a body over many cells (of 8 x 8): what it touches is found among more bodies of tiles than are gathered at once
slab = pack.add_image("SLAB", hero, 1, 1, [1], 4, (0, 0))
pack.add_mask(slab, 1, 0, 0, 72, 40, [1] * (72 * 40))

kinds("TIMING")

kinds("NOWS")

kinds("GRIDDER")
kinds("BRAWLER")
# a kind that reads and writes the game's variables (counting: 10 more, what it is then into a param, the light a step down once it is 30 or more; topping: past the
# top), a page whose control edits one, an answer shown by one, a line of two
kinds("TALLY")
dialogs("tally_page")
# things of a room: a bottle, a pebble, one who reaches for them (test_things.c, test_anim.c)
kinds("BOTTLE")
kinds("PEBBLE")
kinds("REACHER")
kinds("CHESTNUT")
pack.write(sys.argv[1], sys.argv[2])


from dgx_ge_synth import synth_module  # noqa: E402

sounds = synth_module("fm_synth_sounds")


# What the samples of the ADPCM sounds decode to, by IMA ADPCM done here apart from the mixer: test_sounds.c checks the
# mixer's decoder against it (and so the packer's encoder against both)
def ima_decode(state, nibbles, count):
    pred, index, out = state[0], state[1], []
    for n in range(count):
        code = nibbles[n // 2] >> 4 if n & 1 else nibbles[n // 2] & 15
        step = sounds.IMA_STEPS[index]
        delta = (step >> 3) + (step if code & 4 else 0) + (step >> 1 if code & 2 else 0) + (step >> 2 if code & 1 else 0)
        pred = max(-32768, min(32767, pred - delta if code & 8 else pred + delta))
        index = max(0, min(88, index + sounds.IMA_INDEX[code & 7]))
        out.append(pred)
    return out


ima_adpcm_stream = sounds.ima_adpcm_stream
beep = ima_decode(*ima_adpcm_stream(BEEP), len(BEEP))
mid, dif = [(l + r) // 2 for l, r in WIDE], [(l - r) // 2 for l, r in WIDE]
side = [sum(dif[i:i + 2]) // len(dif[i:i + 2]) for i in range(0, len(dif), 2)]
m, d = ima_decode(*ima_adpcm_stream(mid), len(mid)), ima_decode(*ima_adpcm_stream(side), len(side))
wide = [(m[i] + d[i >> 1], m[i] - d[i >> 1]) for i in range(len(WIDE))]
with open(os.path.join(os.path.dirname(sys.argv[2]), "test_sounds.h"), "w") as f:
    f.write("/* made by make_test_pack.py: the sounds' samples as given and as IMA ADPCM decodes them apart from the mixer */\n")
    f.write(f"static const int16_t tone_given[] = {{{', '.join(map(str, TONE))}}};\n")
    f.write(f"static const int16_t hum_given[] = {{{', '.join(map(str, HUM))}}};\n")
    f.write(f"static const int16_t beep_given[] = {{{', '.join(map(str, BEEP))}}};\n")
    f.write(f"static const int16_t beep_decoded[] = {{{', '.join(map(str, beep))}}};\n")
    f.write(f"static const int32_t wide_decoded[][2] = {{{', '.join('{%d, %d}' % lr for lr in wide)}}};\n")
