"""
The packer of DGX-GE: sets of pictures, pictures and blobs into one pack the
engine reads where it lies (see include/dgx_ge_pack.h), and a C header that
names their numbers.

It knows nothing of any game. A game has a script of its own that finds its
pictures and calls this one:

    from dgx_ge_pack import Pack

    pack = Pack("MYGAME")
    hero = pack.add_set("HERO", colors)                 # up to 15 colors, RGB888
    pack.add_png("HERO_STAND", hero, "stand.png", origin="bottom-left")
    ship = pack.add_set("SHIP", palette="nes")          # or a ready palette's colors (tools/palettes/)
    pack.add_png("SHIP", ship, "ship.png")              # its colors brought to the nearest of the NES
    pack.add_blob("LEVEL_1", open("level1.bin", "rb").read())
    pack.write("mygame.pack", "mygame_pack.h")

A picture is unpacked, 1, 4 or 8 bits a pixel, rows from a new byte, the
leftmost pixel in the high bits. A pixel 0 is transparent. Values 1.. are
those of the colors of its set: a set has 15 colors for 4-bit pictures, up to
255 for 8-bit ones; a 1-bit picture has no colors, it is drawn in one color
the game gives.
"""

import json
import os
import re
import struct
import sys
import zlib
from contextlib import contextmanager
from functools import lru_cache

MAGIC = 0x4B504744  # "DGPK"
VERSION = 4
HEADER_BYTES = 56  # the last 8: the fingerprints of the pack (dgx_ge_pack_id) and of its names (dgx_ge_pack_names)
ID_HEADER_BYTES = 52  # the header the fingerprint of the pack is made with: it had no names
TILES_MAGIC = 0x53544744  # "DGTS"
TILES_VERSION = 9


class _NameClash(ValueError):
    """A name of the C header is given two things: there is no header of such a pack."""


def _align4(data):
    return data + b"\0" * (-len(data) % 4)


def unpack_pixels(data, width, height, bits):
    """The pixel values of rows of bits (pack_pixels), row after row."""
    if bits == 8:
        return list(data[:width * height])
    stride, per_byte, out = (width * bits + 7) // 8, 8 // bits, []
    for y in range(height):
        for x in range(width):
            byte = data[y * stride + x // per_byte]
            out.append(byte >> (8 - bits * (x % per_byte + 1)) & ((1 << bits) - 1))
    return out


def pack_pixels(values, width, height, bits):
    """Pixel values, row after row, into rows of bits, every row from a new byte, the leftmost pixel in the high bits."""
    out = bytearray()
    for y in range(height):
        row = values[y * width:(y + 1) * width]
        if bits == 8:
            out += bytes(row)
            continue
        per_byte = 8 // bits
        for x in range(0, width, per_byte):
            byte = 0
            for i in range(per_byte):
                v = row[x + i] if x + i < width else 0
                byte |= v << (8 - bits * (i + 1))
            out.append(byte)
    return bytes(out)


def name_of(text):
    """A name of the pack and the header: letters and digits kept, the rest '_', upper case."""
    return re.sub(r"[^A-Za-z0-9]", "_", text).upper()


def values_of(im):
    """The pixel values of a picture, row after row (Image.getdata goes in Pillow 14, get_flattened_data came in 12.1)."""
    return list(im.get_flattened_data() if hasattr(im, "get_flattened_data") else im.getdata())


PALETTES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "palettes")


def read_palette(text, where):
    """The colors of a palette's text: a color a line, #rrggbb, ';' begins a comment; where names it in an error."""
    colors = []
    for n, line in enumerate(text.splitlines(), 1):
        line = line.split(";", 1)[0].strip()
        if not line:
            continue
        if not re.fullmatch(r"#[0-9A-Fa-f]{6}", line):
            raise ValueError(f"{where}: line {n}: {line!r} is not a color #rrggbb")
        colors.append(tuple(int(line[i:i + 2], 16) for i in (1, 3, 5)))
    if not 1 <= len(colors) <= 255:
        raise ValueError(f"{where}: {len(colors)} colors, 1 .. 255")
    return colors


def engine_palettes():
    """The names of the engine's palettes (tools/palettes/<name>.txt)."""
    return sorted(f[:-4] for f in os.listdir(PALETTES) if f.endswith(".txt")) if os.path.isdir(PALETTES) else []


@lru_cache(maxsize=None)
def _lab(rgb):
    """CIELAB of an sRGB color (D65)."""
    def linear(c):
        c /= 255
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4

    r, g, b = (linear(c) for c in rgb)
    xyz = (0.4124 * r + 0.3576 * g + 0.1805 * b) / 0.95047, 0.2126 * r + 0.7152 * g + 0.0722 * b, \
        (0.0193 * r + 0.1192 * g + 0.9505 * b) / 1.08883
    f = [t ** (1 / 3) if t > 216 / 24389 else (24389 / 27 * t + 16) / 116 for t in xyz]
    return 116 * f[1] - 16, 500 * (f[0] - f[1]), 200 * (f[1] - f[2])


def nearest_color(colors, rgb):
    """The index of the color of colors nearest to rgb as the eye sees it (CIE76: the distance in CIELAB; the first of
    equals), and the distance (about 2.3 is the least the eye tells apart)."""
    lab = _lab(rgb)
    best, d = min(((i, sum((a - b) ** 2 for a, b in zip(_lab(c), lab)) ** 0.5) for i, c in enumerate(colors)), key=lambda t: t[1])
    return best, d


def write_files(files):
    """
    Files whole or not at all: each written beside its place first, then all put in their places (none is changed when
    one cannot be written). files: [(path, bytes or str)].
    """
    temps = []
    try:
        for path, data in files:
            temps.append((path + ".tmp", path))
            with open(path + ".tmp", "wb") as f:
                f.write(data.encode("utf-8") if isinstance(data, str) else data)
        for temp, path in temps:
            os.replace(temp, path)
    finally:
        for temp, _ in temps:
            if os.path.exists(temp):
                os.remove(temp)


# the blobs the packer adds itself as it writes the pack (write): no other may take their names
OWN_BLOBS = ("STRINGS", "GAME", "CHASE", "TIMERS", "STYLES", "SOUNDS", "VARIABLES")
TCL_BLOBS = ("PARAM_NAMES", "SCRIPTS")  # more such blobs, only of a pack with kinds of Tcl: any other may have blobs of these names
VARS_MAGIC = 0x52564744  # "DGVR": the game's variables (dgx_ge_game.h)
VARS_MAX = 256  # a variable's number is a byte in the steps of scripts and dialogs


TIMER_RESETS = ("never", "scene", "map")

MUSIC_FADE_MS = 500  # a scene's change of music, unless it says (its musicFade): a scene is a change of place


# How a sound's samples are kept (dgx_ge_sound.h): 8 bits unsigned, IMA ADPCM of 4 bits.
SOUND_CODECS = {"pcm8": 1, "adpcm": 2}
IMA_STEPS = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130,
             143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282,
             1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630,
             9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767]
IMA_INDEX = [-1, -1, -1, -1, 2, 4, 6, 8]


def ima_adpcm_stream(samples):
    """
    Signed 16-bit samples as IMA ADPCM: the state it starts from (the predictor at the first sample, the step index
    that follows its first 64 samples best: from the smallest step a loud start lags) and the nibbles.
    """
    def error(index):
        state = [samples[0], index]
        total = 0
        for v in samples[:64]:
            ima_code(state, v)
            total += (state[0] - v) ** 2
        return total

    index   = min(range(89), key=error)
    state   = [samples[0], index]
    nibbles = [ima_code(state, v) for v in samples]
    return (samples[0], index), bytes(nibbles[k] | (nibbles[k + 1] << 4 if k + 1 < len(nibbles) else 0) for k in range(0, len(nibbles), 2))


def ima_code(state, v):
    """The nibble of one sample against the state [predictor, step index] of its channel, the state moved on."""
    pred, index = state
    step, diff, code = IMA_STEPS[index], v - pred, 0
    if diff < 0:
        code, diff = 8, -diff
    delta = step >> 3
    if diff >= step:
        code |= 4; diff -= step; delta += step
    step >>= 1
    if diff >= step:
        code |= 2; diff -= step; delta += step
    step >>= 1
    if diff >= step:
        code |= 1; delta += step
    state[0] = max(-32768, min(32767, pred - delta if code & 8 else pred + delta))
    state[1] = max(0, min(88, index + IMA_INDEX[code & 7]))
    return code


def read_wav(path, stereo=False):
    """A WAV file of PCM, 8 or 16 bits: its samples, signed 16-bit (stereo: (left, right) pairs, else mono), and its rate."""
    import wave
    with wave.open(path, "rb") as w:
        channels, width, rate, frames = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.readframes(w.getnframes())
    if width not in (1, 2):
        raise ValueError(f"{path}: 8 or 16 bits a sample, not {8 * width}")
    if width == 1:
        values = [(b - 128) << 8 for b in frames]
    else:
        values = list(struct.unpack(f"<{len(frames) // 2}h", frames))
    if stereo and channels == 2:
        return [(values[i], values[i + 1]) for i in range(0, len(values), 2)], rate
    return [sum(values[i:i + channels]) // channels for i in range(0, len(values), channels)], rate


@contextmanager
def _errors_of(path, what):
    """An error of a text (line 3: ...) told with the text named: the file it is of, else what it is."""
    from dgx_ge_anim import AnimError
    from dgx_ge_dialog import DialogError
    try:
        yield
    except (AnimError, DialogError) as e:
        raise type(e)(f"{path or what}: {e}") from None


class Pack:
    def __init__(self, prefix):
        if not re.fullmatch(r"[A-Z][A-Z0-9_]*", prefix):
            raise ValueError(f"the prefix of a pack {prefix!r}: capitals, digits and _, from a capital (MYGAME: MYGAME_SET_HERO)")
        self.prefix = prefix
        self.sets = []    # (name, [(r, g, b), ...])
        self.palettes = {}  # name -> colors: the project's palettes (a document's "palettes"), before the engine's
        self.set_palettes = {}  # set -> its ready palette: name, colors, the numbers of them taken, the colors brought
        self.images = []  # (name, set, width, height, origin_x, origin_y, bits, pixels)
        self.blobs = []   # (name, bytes)
        self.masks = []   # (image, index, x, y, width, height, bits): masks of collisions, from the origin of their picture
        self.mask_names = {}  # index -> name, for the header
        self.points = {}  # (image, name number) -> (x, y, z): points of pictures, from their origin
        self.point_names = {}  # name -> number, as they come, for the header
        self.anims = []   # (name, scripts, events, params) of blobs of animation
        self.late_talks = []  # talks of take named by a dialog not added yet: (the blob's number, where its u16 lies, the name)
        self.tcl = None  # the kinds whose scripts are Tcl (add_kinds, dgx_ge_tcl.py: Scripts); they are among the anims too
        self.games = {}   # name of an animation -> the questions to the game it declares (game.<name>), in order
        self.events = []  # the events of the pack, by name: one number for every kind
        self.tilesets = []  # (name, tiles, slots) of blobs of tilesets, for the header
        self.graphs = []    # graphs of scenes (dgx_ge_graph.py), for the header
        self.game = []      # the constants of the game: (name, value), in the order written
        self.timers = []    # the names of the timers of the pack: their numbers (timer(NAME), add_timers)
        self.sounds = []    # the names of the sounds, by their numbers (dgx_ge_sound.h)
        self.sound_data = []  # their samples, rate, loop, codec (None: a name only), by the same numbers
        self.sound_files = {}  # name -> the file beside a document its samples were taken from (add_sprites)
        self.musics = []    # the names of the musics, by their numbers (add_music; music <name> of scripts names them too)
        self.music_data = []  # their songs (dgx_ge_music.py; None: a name only), by the same numbers
        self.music_synth = "fm"  # the project's synthesizer of music (a document's "synth"): a song's #synth overrides it
        self.music_sets = {}  # name -> the text of a set of instruments of the project (add_music_set), before the engine's
        self.music_set_dirs = []  # music/sets/ beside the documents read: <name>.mml there is a set of the project
        self.timer_defs = {}  # name -> (kind, period ms, limit ms, reset, event name or None, starts with the game)
        self.chases = []    # (kind, its record) of the blob CHASE: how kinds chase the hero (add_chase)
        self.meets = None  # {"own": rows, "foreign": rows}, 16 rows of 16 bits: which masks meet
        from dgx_ge_dialog import Strings
        self.strings = Strings()  # the strings of dialogs, in the language of the pack (translate)
        self.styles = []   # the styles dialogs name, by name: their numbers
        self.style_data = {}  # name -> its fields (add_style); a style named and not made is the engine's default
        self.fonts = []    # the game's fonts styles name, by name: their numbers (the game gives them in this order)
        self.font_requests = {}  # name -> how DGX makes or takes it (add_font), written as DGX's font requests (write_fonts)
        self.language = None  # the language of the strings: po/<language>.po next to the editor's file (add_sprites)
        self.dialogs = []  # (name, roles) of blobs of dialogs, for the header
        self.layouts = []  # (scene, {kind: [names]}) of blobs of scenes as the editor laid them, for the header
        self.zone_kinds = []  # the words of zones' kinds (exit, trap), by first use: their numbers
        self.screen = None  # (width, height) of the device's screen, as the editor's file says
        self.constants = {}  # the game's names of numbers its scripts write (add_constants), by their values
        self.variables = []  # the game's variables (add_variable): (name, the value it begins with), by their numbers
        self.fields = []  # (name, size) of the game's text fields dialogs edit (add_field): their numbers
        self.field_letters = set()  # what can be typed into them: what a font typed must have
        self.warnings = []

    def add_set(self, name, colors=None, palette=None):
        """
        A set of pictures and its colors, those of the values 1..; returns its number.

        palette: instead of colors, a ready palette: its name (a palette of the project, a document's "palettes", else
        the engine's, tools/palettes/<name>.txt: nes, gameboy, pico8) or its colors. Every color of the set's pictures
        is brought to the nearest of the palette (add_png), and the set has the palette's colors its pictures took, in
        the palette's order (renumbered as they come). Values given as they are (add_image, add_png by_index) are then
        numbers of the palette's colors, 1 its first.
        """
        if (colors is None) == (palette is None):
            raise ValueError(f"set {name}: its colors or a palette, one of them")
        if palette is not None:
            if isinstance(palette, str):
                label = palette
                if palette in self.palettes:
                    palette = self.palettes[palette]
                elif palette in engine_palettes():
                    path = os.path.join(PALETTES, f"{palette}.txt")
                    with open(path, encoding="utf-8") as f:
                        palette = read_palette(f.read(), path)
                else:
                    known = sorted(self.palettes) + [n for n in engine_palettes() if n not in self.palettes]
                    raise ValueError(f"set {name}: no palette {palette!r}; there are {', '.join(known)}")
            else:
                palette = [tuple(c[:3]) for c in palette]
                label = f"of {len(palette)} colors"
                if not 1 <= len(palette) <= 255:
                    raise ValueError(f"set {name}: a palette of {len(palette)} colors, 1 .. 255")
            colors = []
        if len(colors) > 255:
            raise ValueError(f"set {name}: {len(colors)} colors, 255 at most")
        if any(name_of(n) == name_of(name) for n, _ in self.sets):
            raise ValueError(f"set {name}: a set of that name already (the header names them alike)")
        self.sets.append((name, [tuple(c[:3]) for c in colors]))
        if palette is not None:
            self.set_palettes[len(self.sets) - 1] = {"name": label, "colors": palette, "taken": [], "brought": {}}
        return len(self.sets) - 1

    def _take(self, set_id, numbers):
        """
        The colors of a set of a ready palette its pictures take, by their numbers in the palette (1..): the set gets
        those it had not, in the palette's order, and its pictures already in are renumbered (8 bits a pixel for those
        of 4 when their values pass 15). Returns {number in the palette: value in the set}.
        """
        pal = self.set_palettes[set_id]
        for n in numbers:
            if not 1 <= n <= len(pal["colors"]):
                raise ValueError(f"set {self.sets[set_id][0]}: color {n} of palette {pal['name']}, which has {len(pal['colors'])}")
        taken = sorted(set(pal["taken"]) | set(numbers))
        if taken != pal["taken"]:
            value = {n: i + 1 for i, n in enumerate(taken)}
            moved = [0] + [value[n] for n in pal["taken"]]  # an old value -> its new one
            for k, (name, s, w, h, ox, oy, bits, pixels) in enumerate(self.images):
                if s == set_id and bits > 1:
                    values = [moved[v] for v in unpack_pixels(pixels, w, h, bits)]
                    if bits == 4 and max(values, default=0) > 15:
                        bits = 8
                    self.images[k] = (name, s, w, h, ox, oy, bits, pack_pixels(values, w, h, bits))
            pal["taken"] = taken
            self.sets[set_id] = (self.sets[set_id][0], [pal["colors"][n - 1] for n in taken])
        return {n: i + 1 for i, n in enumerate(pal["taken"])}

    def _bring(self, set_id, path, rgb):
        """The number in the set's ready palette of the color nearest rgb, a color of the picture path; one not the
        same is kept for the warning (_palette_warnings)."""
        pal = self.set_palettes[set_id]
        i, d = nearest_color(pal["colors"], rgb)
        if d > 0 and rgb not in pal["brought"]:
            pal["brought"][rgb] = (d, path, pal["colors"][i])
        return i + 1

    def _palette_warnings(self):
        """For every set of a ready palette its pictures were not drawn in: how many colors were brought, the farthest."""
        for set_id, pal in self.set_palettes.items():
            if pal["brought"]:
                rgb, (d, path, to) = max(pal["brought"].items(), key=lambda t: t[1][0])
                n = len(pal["brought"])
                self.warnings.append(f"set {self.sets[set_id][0]}: {n} color{'s' if n > 1 else ''} of its pictures not in palette "
                                     f"{pal['name']}, each taken as the nearest; the farthest {rgb} of {path} as {to}, "
                                     f"distance {d:.1f} (CIE76)")

    def add_image(self, name, set_id, width, height, values, bits, origin=(0, 0)):
        """A picture of pixel values (0 transparent), row after row; returns its number. In a set of a ready palette
        the values are numbers of the palette's colors (add_set), and bits None is 4 or 8, as the set's colors need."""
        if set_id in self.set_palettes and bits != 1:
            value = self._take(set_id, set(values) - {0})
            values = [value[v] if v else 0 for v in values]
            if bits is None:
                bits = 4 if len(self.sets[set_id][1]) <= 15 else 8
        return self._image(name, set_id, width, height, values, bits, origin)

    def _image(self, name, set_id, width, height, values, bits, origin=(0, 0)):
        """A picture of the values of its set as they are (add_image; a crop, the pieces of a frame)."""
        if bits not in (1, 4, 8):
            raise ValueError(f"picture {name}: {bits} bits a pixel")
        top = max(values, default=0)
        if top >= 1 << bits:
            raise ValueError(f"picture {name}: value {top} does not fit {bits} bits")
        if bits > 1 and top > len(self.sets[set_id][1]):
            raise ValueError(f"picture {name}: value {top}, set {self.sets[set_id][0]} has {len(self.sets[set_id][1])} colors")
        self.images.append((name, set_id, width, height, origin[0], origin[1], bits, pack_pixels(values, width, height, bits)))
        return len(self.images) - 1

    def add_png(self, name, set_id, path, origin="bottom-left", bits=None, by_index=False, empty_rgb=None):
        """
        A picture from a PNG of a palette, its color 0 transparent. Its colors are
        found among those of the set by their RGB; a color the set has not gets
        the nearest one, with a warning. A picture of two colors is 1-bit.
        In a set of a ready palette (add_set) every color is brought to the
        nearest of the palette, and the set takes it; write tells how many
        were not the palette's and the farthest.

        by_index: the indices of the PNG are the values as they are, its colors
        are not looked at (a picture whose colors come from another set; of a
        ready palette, the numbers of its colors).
        empty_rgb: a color that means nothing is there where the set has it not,
        and becomes transparent.
        """
        from PIL import Image

        im = Image.open(path)
        if im.mode != "P":
            raise ValueError(f"{path}: not a picture of a palette ({im.mode})")
        palette = im.getpalette()
        width, height = im.size
        raw = values_of(im)
        if max(raw, default=0) >= len(palette) // 3:
            raise ValueError(f"{path}: value {max(raw)} has no color in its palette (of {len(palette) // 3})")
        ready = set_id in self.set_palettes
        if bits is None:
            bits = 1 if len(palette) // 3 <= 2 else None if ready else 4 if len(self.sets[set_id][1]) <= 15 else 8
        if bits == 1:
            values = [1 if v else 0 for v in raw]
        elif by_index:
            values = raw
        elif ready:
            # the numbers of the palette's colors: add_image takes them into the set
            lookup, ready_colors = {0: 0}, self.set_palettes[set_id]["colors"]
            for v in set(raw) - {0}:
                rgb = tuple(palette[3 * v:3 * v + 3])
                empty = empty_rgb is not None and rgb == tuple(empty_rgb) and rgb not in ready_colors
                lookup[v] = 0 if empty else self._bring(set_id, path, rgb)
            values = [lookup[v] for v in raw]
        else:
            colors = self.sets[set_id][1]
            lookup = {}
            for v in sorted(set(raw)):
                if v == 0:
                    lookup[v] = 0
                    continue
                rgb = tuple(palette[3 * v:3 * v + 3])
                if rgb in colors:
                    lookup[v] = colors.index(rgb) + 1
                elif empty_rgb is not None and rgb == tuple(empty_rgb):
                    lookup[v] = 0
                else:
                    best = min(range(len(colors)), key=lambda i: sum((a - b) ** 2 for a, b in zip(colors[i], rgb)))
                    lookup[v] = best + 1
                    self.warnings.append(f"{path}: color {v} {rgb} is not in set {self.sets[set_id][0]}, taken as {colors[best]}")
            values = [lookup[v] for v in raw]
        if origin == "bottom-left":
            origin = (0, height - 1)
        elif origin == "top-left":
            origin = (0, 0)
        return self.add_image(name, set_id, width, height, values, bits, origin)

    def add_mask(self, image, index, x, y, width, height, values):
        """
        A mask of collisions of a picture: index 0..15, its rectangle from the
        origin of the picture, values 0/1 row after row. A picture has a mask
        of an index once.
        """
        if not 0 <= index <= 15:
            raise ValueError(f"mask {index} of picture {image}: indices are 0..15")
        if any(m[0] == image and m[1] == index for m in self.masks):
            raise ValueError(f"picture {image} has mask {index} twice")
        if len(values) != width * height:
            raise ValueError(f"mask {index} of picture {image}: {len(values)} values for {width}x{height}")
        self.masks.append((image, index, x, y, width, height, pack_pixels([1 if v else 0 for v in values], width, height, 1)))

    def add_point(self, image, name, x, y, z=1):
        """
        A point of a picture: a place a child is held at (a hand), from its
        origin, and the side of the body it is drawn on (z > 0 before, < 0
        behind, as a child's z). The name gets a number for the header:
        <PREFIX>_POINT_<NAME>. Given again the same, nothing; otherwise an error.
        """
        if not -128 <= z <= 127 or z == 0:
            raise ValueError(f"point {name} of picture {image}: z {z}, -128..127 and not 0")
        number = self.point_names.setdefault(name_of(name), len(self.point_names))
        if number > 255:
            raise ValueError(f"point {name}: 256 names of points at most")
        was = self.points.get((image, number))
        if was is not None and was != (x, y, z):
            raise ValueError(f"picture {image} has point {name} at {was} and at {(x, y, z)}")
        self.points[(image, number)] = (x, y, z)

    def add_sprites(self, path, images=None, commands=()):
        """
        A document of the format "dgx-ge-sprites" (what the sprite editor
        saves; any tool may write it): every set a set of colors (those of its PNGs),
        every frame a picture <SET>_<FILE> (or its packName, as the editor
        gives it: DAGGER) with its origin and masks: those
        drawn, or else the default mask of the set made of the points of the
        picture. The names of the masks go into the header; "meets", text, is
        which of them meet (add_meets); "constants", the game's names of numbers its scripts write
        (add_constants); "variables", the game's variables, [{"name", "value"}] by their numbers (add_variable). A set
        with a file
        <set>.anim next to the JSON gets its animation too, one with <set>.tcl its scripts in Tcl, with what is in
        scripts/*.tcl for their bases and commands, .tcmd files of the game's own commands in C (all of them made
        together, add_both: they sense and bear one another whatever the order of the sets); its sets of tiles
        become blobs of tiles (add_tileset); the sounds it names take their samples from sounds/<name>.wav next to
        it, where there is one (_add_game_of). images: where the
        PNGs are, by default next to the JSON (in <set>/ or right there).
        Returns {set name: set number}.
        """
        from PIL import Image

        with open(path, encoding="utf-8") as f:
            doc = json.load(f)
        if doc.get("format") != "dgx-ge-sprites":
            raise ValueError(f"{path}: not a file of the sprite editor")
        if doc.get("formatVersion", 0) > 1:
            raise ValueError(f"{path}: format version {doc.get('formatVersion')} is unknown")
        here = os.path.dirname(os.path.abspath(path))
        images = images or here
        known = set()
        for m in doc.get("masks", []):
            self.name_mask(m["index"], name_of(m.get("name") or f"MASK_{m['index']}"))
            known.add(m["index"])
        if doc.get("meets") is not None:
            self.add_meets(doc["meets"])
        self.add_constants(**doc.get("constants", {}))
        for v in doc.get("variables", []):
            self.add_variable(v["name"], v.get("value", 0))
        made = {}
        pack_names = {}  # (set, file) -> the name of the picture in the pack: <SET>_<FILE>, or the frame's packName

        def pack_name(set_name, fr):
            if fr.get("packName"):
                return name_of(fr["packName"])
            return name_of(f"{set_name}_{os.path.splitext(fr['image'])[0]}")

        for st in doc.get("sets", []):
            for fr in st.get("frames", []):
                pack_names[(st["name"], fr["image"])] = pack_name(st["name"], fr)
        anims, kinds = [], []
        # the palettes of the document are the project's: a set's "palette" may name one, before the engine's
        for pal in doc.get("palettes", []):
            self.palettes[pal["name"]] = [tuple(c[:3]) for c in pal["colors"]]
        for st in doc.get("sets", []):
            frames = st.get("frames", [])
            files = []
            for fr in frames:
                for p in (os.path.join(images, st["name"], fr["image"]), os.path.join(images, fr["image"])):
                    if os.path.exists(p):
                        files.append(p)
                        break
                else:
                    raise ValueError(f"{path}: no picture {fr['image']} of set {st['name']}")
            # the colors of the set, up to the highest value its pictures use: the values are taken as they are, so a
            # value has the color the palettes of the pictures that use it give it, all alike (a palette may stop at the
            # last value its own picture uses); a value none uses, as the first palette that has it says
            pictures = [Image.open(p) for p in files]
            used = [set(values_of(im)) for im in pictures]
            palettes = [im.getpalette() or [] for im in pictures]
            top = max((max(u, default=0) for u in used), default=0)
            colors = []
            if st.get("palette"):
                # a ready palette: every color of every frame brought to the nearest of it, the set the colors taken in
                # the palette's order, so its frames need not share their values
                set_id = self.add_set(name_of(st["name"]), palette=st["palette"])
                taken = set()
                for p, u, pal in zip(files, used, palettes):
                    for i in u - {0}:
                        if len(pal) < 3 * i + 3:
                            raise ValueError(f"{p}: value {i} has no color in its palette (of {len(pal) // 3})")
                        taken.add(self._bring(set_id, p, tuple(pal[3 * i:3 * i + 3])))
                top = len(self._take(set_id, taken))
            else:
                for i in range(1, top + 1):
                    said = {}  # the color -> the first picture that uses value i so
                    for p, u, pal in zip(files, used, palettes):
                        if i in u:
                            if len(pal) < 3 * i + 3:
                                raise ValueError(f"{p}: value {i} has no color in its palette (of {len(pal) // 3})")
                            said.setdefault(tuple(pal[3 * i:3 * i + 3]), p)
                    if len(said) > 1:
                        (a, pa), (b, pb) = list(said.items())[:2]
                        raise ValueError(f"set {st['name']}: value {i} is {a} in {pa}, {b} in {pb}: the frames of a set share their colors")
                    if said:
                        colors.append(next(iter(said)))
                    else:
                        colors.append(next((tuple(pal[3 * i:3 * i + 3]) for pal in palettes if len(pal) >= 3 * i + 3), (0, 0, 0)))
                set_id = self.add_set(name_of(st["name"]), colors)
            made[st["name"]] = set_id
            bits = 4 if top <= 15 else 8
            for fr, p, im in zip(frames, files, pictures):
                if (fr["width"], fr["height"]) != im.size:
                    raise ValueError(f"{path}: {fr['image']} is {im.size}, the marks are of {fr['width']}x{fr['height']}")
                ox, oy = fr["origin"]["x"], fr["origin"]["y"]
                image = self.add_png(pack_names[(st["name"], fr["image"])], set_id, p, origin=(ox, oy), bits=bits,
                                     by_index=not st.get("palette"))
                masks = fr.get("masks") or {}
                for key, m in masks.items():
                    index = int(key)
                    if index not in known:
                        raise ValueError(f"{path}: {fr['image']} has mask {index}, not described in the file")
                    if not m["width"] or not m["height"]:
                        continue  # drawn empty: this zone meets nothing in this frame
                    values = [(int(m["rows"][r][c // 4], 16) >> (3 - c % 4)) & 1 for r in range(m["height"]) for c in range(m["width"])]
                    self.add_mask(image, index, m["x"], m["y"], m["width"], m["height"], values)
                for pname, pt in (fr.get("points") or {}).items():
                    self.add_point(image, pname, pt["x"], pt["y"], pt.get("z", 1))
                if not masks and st.get("defaultMask") is not None:
                    w, h = im.size
                    self.add_mask(image, st["defaultMask"], -ox, -oy, w, h, [1 if v else 0 for v in values_of(im)])
            anim, tcl = os.path.join(here, f"{st['name']}.anim"), os.path.join(here, f"{st['name']}.tcl")
            if os.path.exists(tcl):
                if os.path.exists(anim):
                    raise ValueError(f"{path}: set {st['name']}: its scripts are in {st['name']}.anim and in {st['name']}.tcl: keep one of them")
                kinds.append((name_of(st["name"]), tcl))
            rules = {m.get("rules") for m in doc.get("maps", [])} - {None, ""}
            if os.path.exists(anim) and st["name"] not in rules:  # the rules of a map are the graph's (add_graph), not a kind
                with open(anim, encoding="utf-8") as f:
                    anims.append((name_of(st["name"]), f.read(), anim))
        # the animations of the sets together, in their order: each knows the others (sense, appear) and every picture
        bases, later = [], None
        if kinds:
            from dgx_ge_tcl import later_of
            shared = os.path.join(here, "scripts")
            bases = [os.path.join(shared, f) for f in sorted(os.listdir(shared)) if f.endswith(".tcl")] if os.path.isdir(shared) else []
            later = later_of(doc, here)
        if anims or kinds:
            self.add_both(anims, kinds, bases, commands, later)
        # palettes: sets of colors of no pictures (the 16 of the EGA, the colors of guards), named as sets: a piece's color
        # [name, n] may be of one, and the header names it (<PREFIX>_SET_<NAME>)
        for pal in doc.get("palettes", []):
            if any(name_of(pal["name"]) == name_of(n) for n in made):
                raise ValueError(f"{path}: palette {pal['name']}: a set of that name already (the header names them alike)")
            if not 1 <= len(pal["colors"]) <= 255:
                raise ValueError(f"{path}: palette {pal['name']}: 1 .. 255 colors")
            made[pal["name"]] = self.add_set(name_of(pal["name"]), [tuple(c) for c in pal["colors"]])
        # sets of tiles: pieces are pictures of the sets above; the names of their layers become slots, in order
        pictures = {im[0]: i for i, im in enumerate(self.images)}
        for ts in doc.get("tilesets", []):
            slots, tiles = [], []
            for t in ts.get("tiles", []):
                pieces = []

                def picture_of(ref):
                    picture = pack_names.get((ref["set"], ref["image"])) or name_of(f"{ref['set']}_{os.path.splitext(ref['image'])[0]}")
                    if picture not in pictures:
                        raise ValueError(f"{path}: tile {t['name']} of {ts['name']}: no picture {ref['set']}/{ref['image']}")
                    return pictures[picture]

                for pc in t.get("pieces", []):
                    if pc["layer"] not in slots:
                        slots.append(pc["layer"])
                    piece = {"dx": pc.get("dx", 0), "dy": pc.get("dy", 0), "slot": slots.index(pc["layer"]), "key": pc.get("key", 0)}
                    if pc.get("by_mod"):
                        piece["by_mod"] = [None if r is None else picture_of(r) for r in pc["by_mod"]]
                    elif pc.get("pick") is not None:
                        piece["pick"], piece["pictures"] = pc["pick"], [None if r is None else picture_of(r) for r in pc["pictures"]]
                    elif pc.get("draw") == "fill":
                        piece["size"] = pc["size"]
                    elif pc.get("cycle"):
                        piece["cycle"] = [(picture_of(r), r["ms"]) for r in pc["cycle"]]
                    else:
                        piece["image"] = picture_of(pc)
                    if pc.get("around"):
                        piece["around"] = pc["around"]
                    if pc.get("variant") is not None:
                        piece["variant"] = pc["variant"]
                    for field in ("with", "step", "draw", "when"):
                        if pc.get(field) is not None:
                            piece[field] = pc[field]
                    color = pc.get("color")
                    if isinstance(color, list):
                        # a color of another set, by its name in the file
                        if color[0] not in made:
                            raise ValueError(f"{path}: tile {t['name']} of {ts['name']}: no set {color[0]} for its color")
                        piece["color"] = (made[color[0]], color[1])
                    elif color is not None:
                        piece["color"] = color
                    pieces.append(piece)
                tile = {"name": t["name"], "kind": t.get("kind", 0), "solid": t.get("solid", {}), "pieces": pieces, "life": t.get("life"),
                        "seen_as": t.get("seen_as")}
                if t.get("closes") is not None:
                    tile["closes"] = t["closes"]
                if t.get("veil"):
                    tile["veil"] = t["veil"]
                if t.get("bodies"):
                    tile["bodies"] = [{k: b[k] for k in ("dx", "dy", "w", "h", "when", "for") if b.get(k) is not None} for b in t["bodies"]]
                if t.get("opening"):
                    tile["opening"] = {k: t["opening"][k] for k in ("dx", "dy", "w", "h", "when") if t["opening"].get(k) is not None}
                tiles.append(tile)
            self.add_tileset(name_of(ts["name"]), ts["cellWidth"], ts["cellHeight"], tiles, slots,
                             {n: tuple(f) for n, f in ts.get("fields", {}).items()})
        # styles of dialogs: how they look (add_style), the editor's keys
        for st in doc.get("styles", []):
            f, colors = {}, st.get("colors", {})
            for key, to in (("frame", "frame"), ("insets", "insets"), ("place", "place"), ("padding", "padding"), ("font", "font"),
                            ("scale", "scale"), ("important", "important"), ("scrollMs", "scroll_ms"), ("waitMs", "wait_ms"),
                            ("borderWidth", "border_width"), ("appear", "appear"), ("letterMs", "letter_ms"), ("showName", "show_name"),
                            ("portrait", "portrait"), ("portraitWidth", "portrait_width"), ("pen", "pen"), ("align", "align")):
                if st.get(key) is not None:
                    f[to] = st[key]
            if st.get("picture"):
                ref = st["picture"]
                f["picture"] = pack_names.get((ref["set"], ref["image"])) or name_of(f"{ref['set']}_{os.path.splitext(ref['image'])[0]}")
            for c in ("fill", "border", "text", "bar", "name"):
                if colors.get(c) is not None:
                    f["name_color" if c == "name" else c] = tuple(colors[c])
            self.add_style(st["name"], **f)
        # dialogs: dialogs/*.dlg next to the file, in the language given (po/<language>.po), if any
        if self.language and os.path.exists(os.path.join(here, "po", f"{self.language}.po")):
            self.translate(os.path.join(here, "po", f"{self.language}.po"))
        folder = os.path.join(here, "dialogs")
        for name in sorted(os.listdir(folder)) if os.path.isdir(folder) else []:
            if name.endswith(".dlg"):
                with open(os.path.join(folder, name), encoding="utf-8") as f:
                    self.add_dialog(f.read(), os.path.join(folder, name))
        # the game as a whole (its constants, timers, sounds, crops, shows, chases), its scenes, its graph of scenes
        self._add_game_of(doc, path, pack_names)
        if doc.get("screen"):
            self.screen = (int(doc["screen"]["width"]), int(doc["screen"]["height"]))
        # the links of the maps first: the scenes keep the numbers of their cells and the first links of their sources
        links = self._links_of(doc, path)
        for sc in doc.get("scenes", []):
            self._add_layout(sc, path, pack_names, links)
        for name, rows in links.blobs:
            self.add_links(name, rows)
        if doc.get("graph"):
            self._add_graph_of(doc, path, here, links)
        return made

    def _links_of(self, doc, path):
        """
        The links of the document's scenes (its scenes' links, and entries' fires) as the engine takes
        them (dgx_ge_links.h, dgx_ge_layout.h). The cells of a map are numbered through it: its scenes in the order of
        the file, a scene's grids in order, a grid row by row (firsts: by scene, the number of the first cell of each of
        its grids; a scene outside the maps is numbered on its own). The links of a map are one list, a blob
        <GRAPH>_<MAP>_LINKS (blobs: its name and rows of (cell, event, last, value)): by scene, in a scene by source in
        the order a source first comes in its links, each source's links together, the last of them marked. A source is
        a cell, an actor or a zone; its first link is kept by its scene (sources: by scene, rows of (kind, which,
        first)) and found for entries' fires (key: the source of a reference in a scene; fired: by (scene, source)). A
        link's target is a cell: the engine tells events of links to the lives of cells only.
        """
        from types import SimpleNamespace

        out = SimpleNamespace(firsts={}, sources={}, blobs=[], fired={}, key=None)
        scenes = doc.get("scenes", [])
        graph = (doc.get("graph") or {}).get("name")
        maps = [m["name"] for m in doc.get("maps", [])] if graph else []
        by_name = {sc["name"]: sc for sc in scenes}
        kinds = {"cell": 0, "actor": 1, "zone": 2}  # DGX_GE_LAYOUT_CELL, _ACTOR, _ZONE

        def objects(sc, kind):
            return [ob.get("name") or "" for layer in sc.get("layers", []) for ob in layer.get("objects", []) if ob.get("type") == kind]

        def number(group):
            n = 0
            for sc in group:
                out.firsts[sc["name"]] = []
                for gr in sc.get("grids", []):
                    out.firsts[sc["name"]].append(n)
                    n += int(gr["cols"]) * int(gr["rows"])
                if n > 0xFFFF:
                    raise ValueError(f"{path}: scene {sc['name']}: over 65535 cells in its map (links name cells by 16 bits)")

        def cell(sc, ref, where):
            grids = sc.get("grids", [])
            names = [gr.get("name") for gr in grids]
            if ref.get("grid") not in names:
                raise ValueError(f"{where}: no grid {ref.get('grid')} in the scene")
            gi = names.index(ref["grid"])
            col, row, cols, rows = int(ref.get("col", -1)), int(ref.get("row", -1)), int(grids[gi]["cols"]), int(grids[gi]["rows"])
            if not (0 <= col < cols and 0 <= row < rows):
                raise ValueError(f"{where}: cell {col},{row} is not in grid {ref['grid']} ({cols} x {rows})")
            return out.firsts[sc["name"]][gi] + row * cols + col

        def key(scene, ref, where):
            """The source a reference names in a scene: ("cell", its number in the map), ("actor" or "zone", its number in the scene)."""
            sc = by_name.get(scene)
            if sc is None:
                raise ValueError(f"{where}: no scene {scene}")
            if ref.get("object") is not None:
                name = ref["object"]
                for kind in ("actor", "zone"):
                    if name in objects(sc, kind):
                        return (kind, objects(sc, kind).index(name))
                for kind in ("picture", "entry"):
                    if name in objects(sc, kind):
                        raise ValueError(f"{where}: the {kind} {name} fires nothing: a source of links is a cell, an actor or a zone")
                raise ValueError(f"{where}: no object {name} in scene {scene}")
            if ref.get("grid") is not None:
                return ("cell", cell(sc, ref, where))
            raise ValueError(f"{where}: neither a cell (grid, col, row) nor an object")

        out.key = key
        for m in maps:
            number([sc for sc in scenes if sc.get("map") == m])
        for sc in scenes:
            if sc.get("map") not in maps:
                number([sc])
                if sc.get("links"):
                    raise ValueError(f"{path}: scene {sc['name']}: links outside a map of the graph (the links are a map's)")
        for m in maps:
            rows = []
            for sc in [sc for sc in scenes if sc.get("map") == m]:
                grouped = {}  # the source -> its links, in the order the sources first come
                for i, ln in enumerate(sc.get("links", [])):
                    where = f"{path}: scene {sc['name']}: link {i}"
                    to = ln.get("to") or {}
                    if to.get("object") is not None:
                        raise ValueError(f"{where}: its target {to['object']} is an object: a link's target is a cell (the engine tells events of "
                                         "links to the lives of cells; an object, an actor of a scene not shown, has none then)")
                    target = cell(sc, to, where)
                    value = ln.get("value")
                    if value is not None and not -32767 <= int(value) <= 32767:
                        raise ValueError(f"{where}: its value {value} is not -32767 .. 32767")
                    grouped.setdefault(key(sc["name"], ln.get("from") or {}, where), []).append((target, ln.get("event") or None, value))
                out.sources[sc["name"]] = []
                for source, links in grouped.items():
                    out.sources[sc["name"]].append((kinds[source[0]], source[1], len(rows)))
                    out.fired[(sc["name"], source)] = len(rows)
                    rows += [(target, event, j == len(links) - 1, value) for j, (target, event, value) in enumerate(links)]
            if rows:
                out.blobs.append((name_of(f"{graph}_{m}_LINKS"), rows))
        return out

    def _add_game_of(self, doc, path, pack_names):
        """
        The game as a whole of a document (its game, timers, sounds, crops, shows, chases): the same calls a game's
        script of building makes. A sound it names takes its samples from sounds/<name>.wav beside the document, if
        there is one (as add_sound with wav= and nothing more); with none it is a name only.
        """
        here = os.path.dirname(os.path.abspath(path))
        for c in doc.get("game", []):
            self.add_game(**{c["name"]: c["value"]})
        for t in doc.get("timers", []):
            self.add_timer(t["name"], once=t.get("once") or None, every=t.get("every") or None, until=t.get("until") or None,
                           reset=t.get("reset", "never"), event=t.get("event") or None, start=t.get("start") or None)
        for name in doc.get("sounds", []):
            wav = os.path.join(here, "sounds", f"{name}.wav")
            if os.path.isfile(wav):
                self.add_sound(name, wav=wav)
                self.sound_files[name] = wav
            else:
                self.add_sound(name)
        # its musics: the notes in music/<name>.mml beside the document, or a name only; on its synthesizer, with the
        # sets of instruments in music/sets/ beside it
        if doc.get("synth") is not None:
            self.set_music_synth(doc["synth"])
        if os.path.isdir(os.path.join(here, "music", "sets")):
            self.music_set_dirs.append(os.path.join(here, "music", "sets"))
        for name in doc.get("music", []):
            mml = os.path.join(here, "music", f"{name}.mml")
            if os.path.isfile(mml):
                with open(mml, encoding="utf-8") as f:
                    self.add_music(name, f.read(), mml)
            elif name not in self.musics:
                self.add_music(name)
        for c in doc.get("crops", []):
            picture = pack_names.get((c["set"], c["image"])) or name_of(f"{c['set']}_{os.path.splitext(c['image'])[0]}")
            self.add_crop(c["name"], picture, c["x"], c["y"], c["width"], c["height"], (c.get("originX", 0), c.get("originY", 0)))
        for sh in doc.get("shows", []):
            self.add_show(sh["name"], sh.get("pictures", []), sh.get("actors", []), [(q["at"], q["role"], q.get("event") or None) for q in sh.get("cues", [])])
        for ch in doc.get("chases", []):
            self.add_chase(ch["kind"], sense=ch.get("sense", "always"), sides=ch.get("sides", ()), hearing=ch.get("hearing", 0),
                           near=ch.get("near") or None, steps=ch.get("steps", 0), calm=ch.get("calm") or 0)

    @staticmethod
    def _turns(ob, where):
        """An object's rotation (degrees clockwise: 0, 90, 180, 270; any multiple of 90, -90 is 270; none: 0) in quarter turns."""
        value = ob.get("rotation", 0)
        if isinstance(value, bool) or not isinstance(value, int) or value % 90:
            raise ValueError(f"{where}: rotation {value!r}: 0, 90, 180 or 270 (degrees clockwise)")
        return value // 90 % 4

    def _add_layout(self, sc, path, pack_names, links):
        """
        A scene as the document lays it (its scenes) as a blob SCENE_<NAME>, "DGSC" (include/dgx_ge_layout.h):
        its paper (its background, "#rrggbb"; none when not given: the game's stays), its music (music: a music's name,
        named here if new, or "stop" for silence; none: what plays goes on; musicFade, ms, 500 unless said), layers, pictures, zones, entries,
        sources of links, actors and grids (each with the number of its first cell in its map, links: _links_of); the
        names of its objects into the header.
        """
        where = f"{path}: scene {sc.get('name')}"
        background, paper = sc.get("background"), bytes(3)
        if background is not None:
            try:
                paper = bytes.fromhex(background[1:]) if isinstance(background, str) and background[:1] == "#" else b""
            except ValueError:
                paper = b""
            if len(paper) != 3:
                raise ValueError(f"{where}: background {background!r} is not a color #rrggbb")
        music, fade = sc.get("music"), sc.get("musicFade", MUSIC_FADE_MS)
        if music is not None and (not isinstance(music, str) or not re.fullmatch(r"[A-Za-z_]\w*", music)):
            raise ValueError(f"{where}: music {music!r}: the name of a music, or stop")
        if isinstance(fade, bool) or not isinstance(fade, int) or not 0 <= fade <= 65535:
            raise ValueError(f"{where}: musicFade {fade!r}: 0..65535 ms")
        if music and music != "stop" and music not in self.musics:
            self.add_music(music)  # a name: its notes come with the document's music, or after
        music_bytes = struct.pack("<BBH", 0, 0, 0) if music is None else struct.pack("<BBH", 0, 2, fade) if music == "stop" else \
            struct.pack("<BBH", self.musics.index(music), 1, fade)
        layers = sc.get("layers", [])
        if not 1 <= len(layers) <= 8:
            raise ValueError(f"{where}: 1 .. 8 layers")
        images = {im[0]: i for i, im in enumerate(self.images)}
        blobs = {n: i for i, (n, _) in enumerate(self.blobs)}
        anims = {a[0]: a for a in self.anims}
        layer_of = {l["name"]: i for i, l in enumerate(layers)}
        names = {"LAYER": [l["name"] for l in layers], "PICTURE": [], "ACTOR": [], "ZONE": [], "ENTRY": [], "GRID": []}

        def i16(v, what):
            if not -32768 <= int(v) <= 32767:
                raise ValueError(f"{where}: {what} {v} is not 16-bit")
            return int(v)

        def picture_of(ob):
            picture = pack_names.get((ob["set"], ob["image"])) or name_of(f"{ob['set']}_{os.path.splitext(ob['image'])[0]}")
            if picture not in images:
                raise ValueError(f"{where}: no picture {ob['set']}/{ob['image']}")
            return images[picture]

        out_layers, pictures, zones, entries, actors = bytearray(), bytearray(), bytearray(), bytearray(), []
        for li, layer in enumerate(layers):
            out_layers += struct.pack("<hBB", i16(layer.get("factor", 256), "factor"), 1 if layer.get("order") == "key" else 0, 0)
            for ob in layer.get("objects", []):
                kind = ob.get("type")
                if kind == "picture":
                    clip = ob.get("clip") or {}
                    flags = (1 if ob.get("flip") else 0) | self._turns(ob, f"{where}: picture {ob.get('name')}") << 1
                    pictures += struct.pack("<HhhhBBhhhh", picture_of(ob), i16(ob.get("x", 0), "x"), i16(ob.get("y", 0), "y"), i16(ob.get("key", 0), "key"),
                                            li, flags, i16(clip.get("x", 0), "clip"), i16(clip.get("y", 0), "clip"),
                                            i16(clip.get("width", 0), "clip"), i16(clip.get("height", 0), "clip"))
                    names["PICTURE"].append(ob.get("name") or "")
                elif kind == "actor":
                    anim = name_of(ob["set"])
                    if anim not in anims or anim not in blobs:
                        raise ValueError(f"{where}: actor {ob.get('name')}: the set {ob['set']} has no animation")
                    _, scripts, _, params = anims[anim]
                    script = ob.get("script") or (scripts[0] if scripts else "")
                    if script not in scripts:
                        raise ValueError(f"{where}: actor {ob.get('name')}: no script {script} in {ob['set']}")
                    given = []
                    for pname, value in (ob.get("params") or {}).items():
                        if pname not in params:
                            raise ValueError(f"{where}: actor {ob.get('name')}: no param {pname} in {ob['set']}")
                        given.append(struct.pack("<BBh", params.index(pname), 0, i16(value, pname)))
                    flags = (1 if ob.get("flip") else 0) | self._turns(ob, f"{where}: actor {ob.get('name')}") << 1
                    actors.append(struct.pack("<HBBhhBB", blobs[anim], scripts.index(script), li, i16(ob.get("x", 0), "x"), i16(ob.get("y", 0), "y"),
                                              flags, len(given)) + b"".join(given))
                    names["ACTOR"].append(ob.get("name") or "")
                elif kind == "zone":
                    word = ob.get("kind") or ""
                    if word not in self.zone_kinds:
                        self.zone_kinds.append(word)
                    zones += struct.pack("<Hhhhh", self.zone_kinds.index(word), i16(ob.get("x", 0), "x"), i16(ob.get("y", 0), "y"),
                                         i16(ob.get("width", 0), "width"), i16(ob.get("height", 0), "height"))
                    names["ZONE"].append(ob.get("name") or "")
                elif kind == "entry":
                    entries += struct.pack("<hhBB", i16(ob.get("x", 0), "x"), i16(ob.get("y", 0), "y"), 1 if ob.get("flip") else 0, 0)
                    names["ENTRY"].append(ob.get("name") or "")
                else:
                    raise ValueError(f"{where}: an object of no known type {kind}")
        grids = []
        for gi, gr in enumerate(sc.get("grids", [])):
            ts = name_of(gr["tileset"])
            found = [t for t in self.tilesets if t[0] == ts]
            if not found or ts not in blobs:
                raise ValueError(f"{where}: grid {gr.get('name')}: no set of tiles {gr['tileset']}")
            _, tile_names, slots = found[0]
            cols, rows = int(gr["cols"]), int(gr["rows"])
            cells = gr.get("cells") or []
            if len(cells) != rows or any(len(r) != cols for r in cells):
                raise ValueError(f"{where}: grid {gr.get('name')}: its cells are not {rows} rows of {cols}")
            if any(not 0 <= c <= len(tile_names) for r in cells for c in r):
                raise ValueError(f"{where}: grid {gr.get('name')}: a cell of no tile of {gr['tileset']}")

            def by_cell(table, bits):
                values = [0] * (cols * rows)
                for key, v in (table or {}).items():
                    c, r = (int(x) for x in key.split(","))
                    if not (0 <= c < cols and 0 <= r < rows and 0 <= int(v) < 2 ** bits):
                        raise ValueError(f"{where}: grid {gr.get('name')}: {key}: {v} is not a cell's {bits}-bit value")
                    values[r * cols + c] = int(v)
                return values

            mods, variants = by_cell(gr.get("mods"), 8), by_cell(gr.get("variants"), 32)
            flags = (1 if any(mods) else 0) | (2 if any(variants) else 0)
            head = struct.pack("<HhhHHHBB", blobs[ts], i16(gr.get("x", 0), "x"), i16(gr.get("y", 0), "y"), cols, rows, links.firsts[sc["name"]][gi], flags,
                               len(slots))
            head += bytes(layer_of.get(sl, 0xFF) for sl in slots)
            grids.append((head, [c for r in cells for c in r], mods if flags & 1 else None, variants if flags & 2 else None))
            names["GRID"].append(gr.get("name") or "")
        for kind in ("ACTOR", "ZONE", "ENTRY", "GRID", "PICTURE", "LAYER"):
            seen = [name_of(n) for n in names[kind] if n]
            if len(seen) != len(set(seen)):
                raise ValueError(f"{where}: two {kind.lower()}s of one name (the header names them alike)")
        # laid out: the counts, the fixed records, the actors by offsets, the grids aligned
        n_pic, n_act, n_zone, n_entry = len(pictures) // 18, len(actors), len(zones) // 10, len(entries) // 6
        sources = b"".join(struct.pack("<BBHH", kind, 0, which, first) for kind, which, first in links.sources.get(sc["name"], []))
        head = struct.pack("<IHBBhhHHHHHHI3sB", 0x43534744, 5, len(layers), len(grids), i16(sc.get("width", 0), "width"),
                           i16(sc.get("height", 0), "height"), n_pic, n_act, n_zone, n_entry, len(sources) // 6, 0, 0, paper,
                           0 if background is None else 1) + music_bytes
        blob = bytearray(head) + out_layers + pictures + zones + entries + sources
        at = len(blob) + 2 * n_act
        offsets = bytearray()
        for a in actors:
            offsets += struct.pack("<H", at)
            at += len(a)
        if at > 0xFFFF:
            raise ValueError(f"{where}: its layers, pictures, zones, entries and actors over 64 KB")
        blob += offsets + b"".join(actors)
        blob += b"\0" * (-len(blob) % 4)
        struct.pack_into("<I", blob, 24, len(blob))  # where the grids begin
        for head, cells, mods, variants in grids:
            blob += head
            if len(blob) % 2:
                blob += b"\0"
            blob += struct.pack(f"<{len(cells)}H", *cells)
            if mods is not None:
                blob += bytes(mods)
            if variants is not None:
                blob += b"\0" * (-len(blob) % 4) + struct.pack(f"<{len(variants)}I", *variants)
            blob += b"\0" * (-len(blob) % 4)
        self.layouts.append((sc["name"], names))
        return self.add_blob(name_of(f"SCENE_{sc['name']}"), bytes(blob))

    def _add_graph_of(self, doc, path, here, links):
        """
        The document's graph of scenes and maps as a Graph, in the order of names it
        gives; an entry's fires, the first link of the source it names in its map (links: _links_of).
        """
        from dgx_ge_graph import Graph

        gd = doc["graph"]
        g = Graph(gd["name"])
        where = f"{path}: graph {gd['name']}"

        def rules_of(name):
            if not name:
                return None
            anim = os.path.join(here, f"{name}.anim")
            if not os.path.exists(anim):
                raise ValueError(f"{where}: the rules {name}: no {name}.anim next to the file")
            with open(anim, encoding="utf-8") as f:
                return f.read()

        for m in doc.get("maps", []):
            g.map(m["name"], data=m.get("data") or None, rules=rules_of(m.get("rules")), number=m.get("number", 0),
                  path=os.path.join(here, f"{m['rules']}.anim") if m.get("rules") else None)
        scenes = [sc for sc in doc.get("scenes", []) if sc.get("map")]
        index = {}
        for m in doc.get("maps", []):
            for sc in scenes:
                if sc["map"] == m["name"]:
                    index[sc["name"]] = g.scene(m["name"], sc.get("index", 0), sc.get("kind", "room"), sc.get("onEnter") or None)
        for sc in scenes:
            if sc["map"] not in [m["name"] for m in doc.get("maps", [])]:
                raise ValueError(f"{where}: scene {sc['name']}: no map {sc['map']}")

        def scene_of(name, what):
            if name not in index:
                raise ValueError(f"{where}: {what}: no scene {name} in a map")
            return index[name]

        def fires_of(sc, entry):
            """The first link of the source an entry fires as one comes: a source of a scene of its map; None: none."""
            ref = entry.get("fires")
            if not ref:
                return None
            what = f"{where}: entry {entry['name']} of {sc['name']} fires"
            other = [s for s in scenes if s["name"] == ref.get("scene")]
            if not other or other[0]["map"] != sc["map"]:
                raise ValueError(f"{what}: scene {ref.get('scene')} is not of its map {sc['map']}")
            first = links.fired.get((ref["scene"], links.key(ref["scene"], ref, what)))
            if first is None:
                raise ValueError(f"{what}: a source with no links")
            return first

        # the names in the order the editor shows them: by map; in a map its scenes, each its entries then its named exits;
        # then the map's exits
        for m in doc.get("maps", []):
            for sc in scenes:
                if sc["map"] != m["name"]:
                    continue
                a = index[sc["name"]]
                for layer in sc.get("layers", []):
                    for ob in layer.get("objects", []):
                        if ob.get("type") == "entry":
                            g.entry(a, ob["name"], ob.get("x", 0), ob.get("y", 0), left=bool(ob.get("flip")), arrive=ob.get("arrive") or None,
                                    fires=fires_of(sc, ob))
                for ex in sc.get("exits", []):
                    if ex.get("edge"):
                        if ex.get("scene"):
                            g.side(a, ex["edge"], scene_of(ex["scene"], f"exit {ex['edge']} of {sc['name']}"))
                    else:
                        g.exit(a, ex["name"], scene_of(ex["scene"], f"exit {ex.get('name')} of {sc['name']}"), ex["entry"], ex.get("transition", "cut"),
                               ex.get("ms"))
                for side, event in (sc.get("leave") or {}).items():
                    if event:
                        g.leave(a, side, event)
            for ex in m.get("exits", []):
                g.exit(m["name"], ex["name"], scene_of(ex["scene"], f"exit {ex['name']} of map {m['name']}"), ex["entry"], ex.get("transition", "cut"),
                       ex.get("ms"))
        start = gd.get("start") or {}
        if start.get("scene"):
            g.start(scene_of(start["scene"], "the start"), start["entry"])
        return self.add_graph(g)

    def add_tileset(self, name, cell_width, cell_height, tiles, slots, fields=None):
        """
        A set of tiles as a blob ("DGTS", see include/dgx_ge_tiles.h). tiles: a list
        of {name, kind, solid: {top, left, right, bottom}, closes: {top, left, right, bottom}, bodies, pieces, life, seen_as}: life,
        the name of an animation added before: what a cell of the tile does by itself (dgx_ge_cells.h); seen_as, the name of
        another tile its neighbours see it as (a button held down, a floor to them): where a condition names that one, it
        names this one too;
        solid what stops, closes what ends the open space an actor is seen in (as solid unless given); veil: how much a
        look through it costs (sense ... seen: 0 none, 1..6 a point through it costs 2..7, 7 nothing seen); bodies: what of the
        cell is solid, when given (solid then only for the conditions of pieces and for sight): a list of {dx, dy, w, h,
        when, for}, a box from the bottom-left point of the cell moved by dx, dy (dy up is negative), w right and h up of it;
        for: the masks it holds (numbers 0..15; none: every one), a body of the rules of some (a person's) beside one
        as drawn for the rest; opening: a box as a body is ({dx, dy, w, h, when}), what an actor gone into it (up the
        stairs behind a door, DGX_GE_ITEM_INSIDE) is seen through;
        numbers or expressions of mod, variant and fields, as dx, dy of a piece; a piece stands
        by its origin at the bottom-left point of the cell moved by dx, dy, in a
        slot: a layer the scene says which of its own. A piece is a tuple
        (picture, dx, dy, slot, key) or a dict of:

          image                  a picture; or
          by_mod: [pictures]     the picture by the modifier of the cell (the last for any above); None: no piece then; or
          pick: expr, pictures: [pictures]  the picture by an expression, as by_mod; or
          cycle: [(picture, ms)] pictures going round by the time of the scene alone, every cell in step
          dx, dy                 numbers, or expressions of mod, variant and fields: "-mod / 4"
          slot, key
          around: {side: what}   drawn only where its neighbours are so: side up, down, left, right,
                                 up_left, up_right, down_left, down_right; what "empty", a tile, [tiles],
                                 "solid_top" (left, right, bottom, any), and "not " before any of them
          variant: n             drawn only in cells of this variant of decoration
          when: expr             drawn only where it is not 0: "mod > 0 and variant == 0"
          with: side             laid when the grid lays the cell on that side (up, right...), not its own;
                                 its place, its rules are still those of its own cell
          step: n                its turn among the pieces laid with a cell, 0 first (0..255)
          draw: "card" | "silhouette" | "fill"  on a rectangle of its color hiding what is behind, its shape in one
                                 color, or a rectangle of its color alone (size: [w, h], its bottom-left at dx, dy; no picture)
          color: n | (set, n)    of a card, a silhouette or a fill: 0 the paper of the frame, n the color n of its own
                                 set or of another; n may be an expression

        fields: names for bits of the modifier and the variant of a cell, for expressions:
        {"middle_x": ("variant", 1, 3)} is bits 1..3 of the variant; mod and variant are there anyway.

        slots: the names of the slots, in order. Tile n of the grid is
        tiles[n - 1]; 0 is empty. The header gets <PREFIX>_<NAME>_TILE_<tile>
        (numbers from 1) and <PREFIX>_<NAME>_SLOT_<slot>.
        """
        from dgx_ge_anim import Expr

        tile_number = {t["name"]: i + 1 for i, t in enumerate(tiles)}
        sides = {"up": 0, "down": 1, "left": 2, "right": 3, "up_left": 4, "up_right": 5, "down_left": 6, "down_right": 7}
        solids = {"solid_top": 1, "solid_left": 2, "solid_right": 4, "solid_bottom": 8, "solid_any": 15}
        table, pieces, pictures, conds, tile_list, exprs = bytearray(), bytearray(), bytearray(), bytearray(), bytearray(), bytearray()
        bodies = bytearray()
        distinct = {}  # the pictures of the pack, each once, by the order they come in
        laid = bytearray()
        count = 0

        words = {"mod": 0, "variant": 1}
        names = {"mod": (0, 0, 8), "variant": (1, 0, 32)}
        from dgx_ge_anim import FUNCS, VELOCITY_NAMES, WORDS

        for n, (word, first, bits) in (fields or {}).items():
            if n in names or n in FUNCS or n in WORDS or n in VELOCITY_NAMES or n in ("t", "now") or not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", n):
                raise ValueError(f"tileset {name}: {n} cannot name a field")
            if word not in words or not 0 <= first < 32 or not 1 <= bits <= 32 - first:
                raise ValueError(f"tileset {name}: field {n}: bits {first}..{first + bits - 1} of {word}?")
            names[n] = (words[word], first, bits)

        def offset_of(value, where):
            """A number of a piece, or an expression of mod, variant and fields: (number, the place of the expression or 0xFFFF)."""
            if isinstance(value, (int, float)):
                return int(value), 0xFFFF
            e = Expr(str(value), {}, {}, False, where, names, actor=False)
            if e.constant() is not None:
                from dgx_ge_anim import half_away
                return half_away(e.constant()), 0xFFFF
            at = len(exprs)
            exprs.extend(e.code())
            return 0, at

        def condition(side, what, where):
            nonlocal tile_list
            negate = 0
            if isinstance(what, str) and what.startswith("not "):
                negate, what = 0x80, what[4:].strip()
            if what == "empty":
                return struct.pack("<BBHH", sides[side], 0 | negate, 0, 0)
            if isinstance(what, str) and what in solids:
                return struct.pack("<BBHH", sides[side], 2 | negate, solids[what], 0)
            names = what if isinstance(what, list) else [what]
            names = names + [t["name"] for t in tiles if t.get("seen_as") in names and t["name"] not in names]
            first = len(tile_list) // 2
            for n in names:
                if n not in tile_number:
                    raise ValueError(f"{where}: around {side}: no tile {n}")
                tile_list += struct.pack("<H", tile_number[n])
            return struct.pack("<BBHH", sides[side], 1 | negate, first, len(names))

        for t in tiles:
            solid = t.get("solid", {})
            bits = (1 if solid.get("top") else 0) | (2 if solid.get("left") else 0) | (4 if solid.get("right") else 0) | (8 if solid.get("bottom") else 0)
            if len(t["pieces"]) > 255:
                raise ValueError(f"tileset {name}: tile {t['name']} has {len(t['pieces'])} pieces, 255 at most")
            closes = t.get("closes", solid)  # for sight; as it is solid unless said
            seen = (1 if closes.get("top") else 0) | (2 if closes.get("left") else 0) | (4 if closes.get("right") else 0) | (8 if closes.get("bottom") else 0)
            if t.get("opening"):
                seen |= 16  # the record after its bodies is its opening
            veil = t.get("veil", 0)
            if not isinstance(veil, int) or not 0 <= veil <= 7:
                raise ValueError(f"tileset {name}: tile {t['name']}: veil 0..7, not {veil}")
            seen |= veil << 5  # how much it veils a look through it (sense ... seen)
            if len(t.get("bodies", [])) > 255:
                raise ValueError(f"tileset {name}: tile {t['name']} has more than 255 bodies")
            life = 0xFFFF
            if t.get("life"):
                found = [i for i, (n, _) in enumerate(self.blobs) if n == name_of(t["life"])]
                if not found:
                    raise ValueError(f"tile {t['name']}: no animation {t['life']} for its life (add it before the tiles)")
                life = found[0]
            table += struct.pack("<HBBHBBHH", t.get("kind", 0), bits, len(t["pieces"]), count, seen, len(t.get("bodies", [])), len(bodies) // 20,
                                 life)
            for b in t.get("bodies", []) + ([t["opening"]] if t.get("opening") else []):
                where = f"tileset {name}: tile {t['name']}: " + ("its opening" if b is t.get("opening") else "a body")
                if b is t.get("opening") and b.get("for"):
                    raise ValueError(f"{where}: holds no masks")
                values = [offset_of(b.get(k, 0), where) for k in ("dx", "dy", "w", "h")]
                when_e = 0xFFFF
                if b.get("when") is not None:
                    always, when_e = offset_of(str(b["when"]), where)
                    if when_e == 0xFFFF and not always:
                        raise ValueError(f"{where}: when {b['when']} is never")
                held = 0
                for m in b.get("for", []) or []:
                    if not 0 <= int(m) <= 15:
                        raise ValueError(f"{where}: holds mask {m}, 0..15")
                    held |= 1 << int(m)
                bodies += struct.pack("<hhhhHHHHHH", *[v for v, _ in values], *[e for _, e in values], when_e, held)
            steps_of = [0] * 9  # by the side it is laid with: a bit a step
            for pc in t["pieces"]:
                side = 0 if isinstance(pc, tuple) or pc.get("with", "self") == "self" else sides[pc["with"]] + 1
                step = 0 if isinstance(pc, tuple) else pc.get("step", 0)
                if step < 32:
                    steps_of[side] |= 1 << step
            laid += struct.pack("<9I", *steps_of)
            for pc in t["pieces"]:
                if isinstance(pc, tuple):
                    pc = {"image": pc[0], "dx": pc[1], "dy": pc[2], "slot": pc[3], "key": pc[4]}
                where = f"tileset {name}: tile {t['name']}"
                if not 0 <= pc.get("slot", 0) < len(slots):
                    raise ValueError(f"{where}: no slot {pc.get('slot')}")
                first = len(pictures) // 4
                pick_e = 0xFFFF
                if "by_mod" in pc:
                    mode, items = 1, [(p, 0) for p in pc["by_mod"]]
                elif "pick" in pc:
                    mode, items = 1, [(p, 0) for p in pc["pictures"]]
                    _, pick_e = offset_of(pc["pick"] if isinstance(pc["pick"], str) else str(pc["pick"]), where)
                    if pick_e == 0xFFFF:
                        raise ValueError(f"{where}: pick {pc['pick']} is a constant: give the image")
                elif pc.get("draw") == "fill":
                    mode, items = 0, [(None, 0)]
                elif "cycle" in pc:
                    mode, items = 2, [(p, ms) for p, ms in pc["cycle"]]
                else:
                    mode, items = 0, [(pc["image"], 0)]
                if mode == 1:
                    # the last stands for any modifier above: what repeats at the end is said once
                    while len(items) > 1 and items[-1] == items[-2]:
                        items.pop()
                if not items or len(items) > 255:
                    raise ValueError(f"{where}: a piece of {len(items)} pictures")
                for p, ms in items:
                    if p is not None and p not in distinct:
                        distinct[p] = len(distinct)
                    pictures += struct.pack("<HH", 0xFFFF if p is None else distinct[p], ms)
                dx, dx_e = offset_of(pc.get("dx", 0), where)
                dy, dy_e = offset_of(pc.get("dy", 0), where)
                cond_first = len(conds) // 6
                for side, what in pc.get("around", {}).items():
                    if side not in sides:
                        raise ValueError(f"{where}: no side {side}")
                    conds += condition(side, what, where)
                variant = pc.get("variant")
                with_side = 0 if pc.get("with", "self") == "self" else sides[pc["with"]] + 1
                draw = {"normal": 0, "card": 1, "silhouette": 2, "fill": 3}[pc.get("draw", "normal")]
                color = pc.get("color", 0)
                color_set, color = (0xFF, color) if isinstance(color, (int, str)) else color
                color_e = 0xFFFF
                if isinstance(color, str):
                    color, color_e = offset_of(color, where)
                when_e = 0xFFFF
                if pc.get("when") is not None:
                    always, when_e = offset_of(str(pc["when"]), where)
                    if when_e == 0xFFFF and always:
                        pass  # always drawn: no test
                    elif when_e == 0xFFFF:
                        raise ValueError(f"{where}: when {pc['when']} is never")
                fill_w, fill_h = pc.get("size", (0, 0)) if draw == 3 else (0, 0)
                if draw == 3 and not (0 < fill_w < 256 and 0 < fill_h < 256):
                    raise ValueError(f"{where}: a fill of size {fill_w} x {fill_h}")
                pieces += struct.pack("<HBBhhHHBBhHBBBBBBHHBBH", first, len(items), mode, dx, dy, dx_e, dy_e, pc.get("slot", 0),
                                      0xFF if variant is None else variant, pc.get("key", 0), cond_first, len(conds) // 6 - cond_first,
                                      with_side, pc.get("step", 0), draw, color_set, color, pick_e, color_e, fill_w, fill_h, when_e)
                count += 1
        header = struct.pack("<IHHHHHHHHHHHH", TILES_MAGIC, TILES_VERSION, cell_width, cell_height, len(tiles), len(slots), count,
                             len(conds) // 6, len(pictures) // 4, len(tile_list) // 2, len(exprs), len(distinct), len(bodies) // 20)
        images = b"".join(struct.pack("<H", p) for p in distinct)
        blob = header + bytes(table) + bytes(laid) + bytes(pieces) + images + bytes(pictures) + bytes(conds) + bytes(tile_list) + bytes(exprs) + bytes(bodies)
        self.tilesets.append((name, [t["name"] for t in tiles], list(slots)))
        return self.add_blob(name, blob)

    def add_links(self, name, links):
        """
        The links of a map (see include/dgx_ge_links.h) as a blob: a list of (cell, event, last, value): the cell its
        life is told (the game's number; None: nobody, a place kept), the event (a name of the pack's events; None: the
        one the source fires), whether it is the last of its source, the value given to own param 0 of the target's life
        first (None: none). A source names its first link.
        """
        out = struct.pack("<IHH", 0x4B4C4744, 1, len(links))
        for cell, event, last, value in links:
            if event is not None and event not in self.events:
                self.events.append(event)
            ev = 0xFF if event is None else self.events.index(event)
            if event is not None and ev > 254:
                raise ValueError(f"links {name}: 255 events at most")
            out += struct.pack("<HBBh", 0xFFFF if cell is None else cell, ev, 1 if last else 0, -32768 if value is None else value)
        return self.add_blob(name, out)

    def add_graph(self, graph):
        """
        A graph of scenes (dgx_ge_graph.py: Graph) as a blob named as the graph; the rules of its maps as animations
        (<GRAPH>_<MAP>_RULES), the blobs of their data added before. The header gets <PREFIX>_<GRAPH>_EXIT_<name>,
        _ENTRY_<name>, _MAP_<name>.
        """
        for name, data, rules, _ in graph.maps:
            if rules:
                self.add_anim(name_of(f"{graph.name}_{name}_RULES"), graph.rules_text(rules), graph.paths.get(name))
        names = {n: i for i, (n, _) in enumerate(self.blobs)}

        def blob_of(name):
            if name is None:
                return 0xFFFF
            if name_of(name) not in names:
                raise ValueError(f"graph {graph.name}: no blob {name}")
            return names[name_of(name)]

        def event_of(event):
            if event not in self.events:
                self.events.append(event)
            return self.events.index(event)

        blob = graph.blob(blob_of, event_of)
        self.graphs.append(graph)
        return self.add_blob(name_of(graph.name), blob)

    def add_game(self, **constants):
        """
        Constants of the game (include/dgx_ge_game.h): numbers the engine's parts take as they are (kinds, lives,
        records, boxes, ...) and the game's own; written in this order, the header names their places
        (<PREFIX>_GAME_<NAME>). Given again, a value is replaced, its place kept.
        """
        for name, value in constants.items():
            if not -2 ** 31 <= int(value) < 2 ** 31:
                raise ValueError(f"game {name}: {value} is no 32-bit number")
            self._not_a_variable(name, "game")
            for i, (n, _) in enumerate(self.game):
                if n == name:
                    self.game[i] = (name, int(value))
                    break
            else:
                self.game.append((name, int(value)))

    def add_timer(self, name, once=None, every=None, until=None, reset="never", event=None, start=None):
        """
        A timer of the game (include/dgx_ge_timers.h), by its name (timer(NAME) in expressions reads its milliseconds):
          once="5s"                 goes off once, so long after its start;
          every="1s"                every so often, until it is stopped;
          every="500ms", until="10s"  every so often, no longer than so long from its start;
          reset "never" | "scene" | "map": stopped as one leaves the scene, the map it was started in, or never;
          event: a name of the pack's events, sent to its owner as it goes off (None: none, a clock);
          start "game": going from the start of the game, its owner the game (None: started by the game or a script).
        Times: 500ms, 1s, 60s; the header gets <PREFIX>_TIMER_<NAME>.
        """
        def ms(text, what):
            m = re.fullmatch(r"(\d+)\s*(ms|s)", str(text).strip())
            if not m or not 1 <= int(m.group(1)) * (1000 if m.group(2) == "s" else 1) < 2 ** 32:
                raise ValueError(f"timer {name}: {what} is a time, 500ms or 1s, not {text}")
            return int(m.group(1)) * (1000 if m.group(2) == "s" else 1)

        if (once is None) == (every is None) or (until is not None and every is None):
            raise ValueError(f"timer {name}: once=<time>, every=<time> or every=<time>, until=<time>")
        if reset not in TIMER_RESETS or start not in (None, "game"):
            raise ValueError(f"timer {name}: reset is never, scene or map; start is game or nothing")
        if name in self.timer_defs:
            raise ValueError(f"timer {name} twice")
        kind = 0 if once is not None else 2 if until is not None else 1
        period = ms(once if once is not None else every, "its period")
        limit = ms(until, "its limit") if until is not None else 0
        if kind == 2 and limit < period:
            raise ValueError(f"timer {name}: until {until} is shorter than its period: it would never go off")
        if event is not None and event not in self.events:
            self.events.append(event)
        if name not in self.timers:
            self.timers.append(name)
        if len(self.timers) > 255:
            raise ValueError("255 timers at most")
        self.timer_defs[name] = (kind, period, limit, TIMER_RESETS.index(reset), event, start == "game")

    def _timers_blob(self):
        missing = [n for n in self.timers if n not in self.timer_defs]
        if missing:
            raise ValueError(f"timer {missing[0]} is read (timer({missing[0]})) but never described: add_timer")
        out = struct.pack("<IHH", 0x4D544744, 1, len(self.timers))  # "DGTM"
        for n in self.timers:
            kind, period, limit, reset, event, at_start = self.timer_defs[n]
            ev = 0xFF if event is None else self.events.index(event)
            if event is not None and ev > 254:
                raise ValueError(f"timer {n}: 255 events at most")
            out += struct.pack("<BBBBII", kind, reset, ev, 1 if at_start else 0, period, limit)
        return out

    def add_show(self, name, pictures=(), actors=(), cues=()):
        """
        A show (include/dgx_ge_show.h): a scene that plays by itself, its blob named so.
          pictures: its backdrop, [{"picture": a picture of the pack, "x", "y" (its origin), "layer", "flip", "rotation", "color"}];
          actors: [{"name": its role in the cues, "kind": an animation added before, "script": a script of it (its first:
            none), "x", "y", "flip", "rotation", "layer", "color" (of pictures of 1 bit)}];
          flip: mirrored (an actor facing left); rotation: then turned clockwise, 0, 90, 180 or 270 degrees (none: 0).
          cues: [(time, role, event)]: at so long from the start ("500ms", "2s", or ms), the actor of that role told an event
            (a name of the pack's events); the role "end": the show is over then. In any order: they are put in time.
        """
        def ms(t):
            if isinstance(t, (int, float)):
                return int(t)
            m = re.fullmatch(r"(\d+)\s*(ms|s)", str(t).strip())
            if not m:
                raise ValueError(f"show {name}: a time, 500ms or 2s, not {t}")
            return int(m.group(1)) * (1000 if m.group(2) == "s" else 1)

        images = {im[0]: i for i, im in enumerate(self.images)}
        blobs = {n: i for i, (n, _) in enumerate(self.blobs)}
        anims = {a[0]: a for a in self.anims}
        out = bytearray()
        for p in pictures:
            if p["picture"] not in images:
                raise ValueError(f"show {name}: no picture {p['picture']}")
            out += struct.pack("<HhhBBBB", images[p["picture"]], p.get("x", 0), p.get("y", 0), p.get("layer", 0), 1 if p.get("flip") else 0,
                               p.get("color", 0), self._turns(p, f"show {name}: picture {p['picture']}"))
        roles = []
        for a in actors:
            if a["kind"] not in anims:
                raise ValueError(f"show {name}: no animation {a['kind']} (add it before the show)")
            scripts = anims[a["kind"]][1]
            script = a.get("script", scripts[0])
            if script not in scripts:
                raise ValueError(f"show {name}: no script {script} of {a['kind']}")
            if a["name"] in roles or a["name"] == "end":
                raise ValueError(f"show {name}: a role {a['name']} twice, or named end")
            roles.append(a["name"])
            out += struct.pack("<HhhBBBB", blobs[a["kind"]], a.get("x", 0), a.get("y", 0), scripts.index(script), a.get("layer", 0),
                               (1 if a.get("flip") else 0) | self._turns(a, f"show {name}: actor {a['name']}") << 1, a.get("color", 0))
        timed = []
        for at, role, event in cues:
            if role == "end":
                timed.append((ms(at), 0xFF, 0))
                continue
            if role not in roles:
                raise ValueError(f"show {name}: a cue for no role {role}")
            if event not in self.events:
                raise ValueError(f"show {name}: no event {event} of the pack")
            timed.append((ms(at), roles.index(role), self.events.index(event)))
        if not any(r == 0xFF for _, r, _ in timed):
            raise ValueError(f"show {name}: no end")
        timed.sort(key=lambda c: (c[0], c[1] == 0xFF))  # at one moment the end comes last
        out += b"".join(struct.pack("<IBBxx", *c) for c in timed)
        return self.add_blob(name, struct.pack("<IHHHH", 0x48534744, 2, len(pictures), len(actors), len(timed)) + bytes(out))

    def add_crowd(self, name, places, bounds, kinds, groups=(), seed=1):
        """
        A crowd (include/dgx_ge_crowd.h): actors of kinds that live by their scripts, its blob named so.
          places: how many actors at once; bounds: (x, y, w, h) of the world, points of the scene (solid beyond);
          seed: of its dice (where the groups are strewn, rnd of its actors);
          kinds: [{"kind": an animation added before, "side": a number (who meets whom: own or foreign masks), "layer"
            (of the scene), "damage": a param of it a hit's damage is taken off (none: none), "color" (of pictures of 1 bit),
            "by_y": its key in the layer is its y (a world seen from above)}];
          groups: [{"kind": one of the kinds, "script" (its first: none), "count", "area": (x, y, w, h) they are strewn in,
            "flip": False, True or "either", "rotation": then turned clockwise, 0, 90, 180, 270 degrees (none: 0) or "any" (one of
            the four by the dice)}].
        """
        blobs = {n: i for i, (n, _) in enumerate(self.blobs)}
        anims = {a[0]: a for a in self.anims}
        x, y, w, h = bounds
        if not 1 <= places <= 0xFFFF or w <= 0 or h <= 0:
            raise ValueError(f"crowd {name}: places 1..65535 and bounds of some size")
        out, entries = bytearray(), []
        for k in kinds:
            if k["kind"] not in anims:
                raise ValueError(f"crowd {name}: no animation {k['kind']} (add it before the crowd)")
            if k["kind"] in entries:
                raise ValueError(f"crowd {name}: the kind {k['kind']} twice")
            params = anims[k["kind"]][3]
            damage = k.get("damage")
            if damage is not None and damage not in params:
                raise ValueError(f"crowd {name}: {k['kind']} has no param {damage}")
            entries.append(k["kind"])
            out += struct.pack("<HHBBBB", blobs[k["kind"]], k.get("side", 0), k.get("layer", 0), 0xFF if damage is None else params.index(damage),
                               k.get("color", 0), 1 if k.get("by_y") else 0)
        for g in groups:
            if g["kind"] not in entries:
                raise ValueError(f"crowd {name}: a group of {g['kind']}, not a kind of it")
            scripts = anims[g["kind"]][1]
            script = g.get("script", scripts[0])
            if script not in scripts:
                raise ValueError(f"crowd {name}: no script {script} of {g['kind']}")
            ax, ay, aw, ah = g.get("area", bounds)
            flip = g.get("flip", False)
            turns = 4 if g.get("rotation") == "any" else self._turns(g, f"crowd {name}: a group of {g['kind']}")
            out += struct.pack("<BBHhhHHBBxx", entries.index(g["kind"]), scripts.index(script), g.get("count", 1), ax, ay, aw, ah,
                               2 if flip == "either" else 1 if flip else 0, turns)
        head = struct.pack("<IHHHHhhHHI", 0x52434744, 2, places, len(kinds), len(groups), x, y, w, h, seed & 0xFFFFFFFF)
        return self.add_blob(name, head + bytes(out))

    def add_chase(self, kind, sense="always", sides=(), hearing=0, near=None, steps=0, calm=0):
        """
        How a kind (an animation added before) chases the hero out of its scene (include/dgx_ge_chase.h): its sense
        ("sight", "hearing", "always", "none"), the sides it follows by ("left", "right", "up", "down", "doors"), how near
        the hero it hears (hearing), how near a side it must be to follow by it (near: {side: n}; below 0: past it; not
        given: anywhere), how many scenes from home it goes (steps, 0 no end), how long out of its senses before it calms
        down (calm: ms, "5s"; 0 never). All of them go into one blob, CHASE, written with the pack.
        """
        senses = ("none", "sight", "hearing", "always")
        bit = {"left": 1, "right": 2, "up": 4, "down": 8, "doors": 16}
        if kind not in {n for n, _ in self.blobs}:
            raise ValueError(f"chase {kind}: no animation {kind} (add it before)")
        if sense not in senses or any(s not in bit for s in sides) or any(s not in bit or s == "doors" for s in (near or {})):
            raise ValueError(f"chase {kind}: sense {senses}, sides {tuple(bit)}")
        if isinstance(calm, str):
            m = re.fullmatch(r"(\d+)\s*(ms|s)", calm.strip())
            if not m:
                raise ValueError(f"chase {kind}: calm is a time, 500ms or 5s")
            calm = int(m.group(1)) * (1000 if m.group(2) == "s" else 1)
        if not 0 <= calm < 65536 or not 0 <= steps < 256:
            raise ValueError(f"chase {kind}: calm up to 65535 ms, steps up to 255")
        near = [(near or {}).get(s, 32767) for s in ("left", "right", "up", "down")]
        kind_id = [n for n, _ in self.blobs].index(kind)
        if any(k == kind_id for k, _ in self.chases):
            raise ValueError(f"chase {kind} twice")
        self.chases.append((kind_id, struct.pack("<HBBh4hBxH", kind_id, senses.index(sense), sum(bit[s] for s in sides), hearing, *near, steps, calm)))

    def add_meets(self, text):
        """
        Which masks meet (dgx_ge_meets_t), a pair a line, '#' to the end of a
        line is a comment:

            foreign BLADE BODY    # a blade of one side cuts a body of another
            foreign BLADE PARRY
            own STONE BODY        # a thrown stone may fall on its thrower

        own: bodies of one side, foreign: of different sides. A mask by its
        name (name_mask, before) or its index; the pair meets either way round.
        A pair not given does not meet. Given at all, these lines are all:
        nothing else meets. A pair given twice is an error.
        """
        names = {n: i for i, n in self.mask_names.items()}
        rows = {"own": [0] * 16, "foreign": [0] * 16}
        for number, raw in enumerate(text.splitlines(), 1):
            line = raw.split("#", 1)[0].split()
            if not line:
                continue
            if len(line) != 3 or line[0] not in rows:
                raise ValueError(f"meets, line {number}: 'own|foreign <mask> <mask>', not '{raw.strip()}'")
            pair = []
            for word in line[1:]:
                index = int(word) if word.isdigit() else names.get(name_of(word))
                if index is None or not 0 <= index <= 15:
                    raise ValueError(f"meets, line {number}: no mask {word}")
                pair.append(index)
            a, b = pair
            row = rows[line[0]]
            if row[a] >> b & 1:
                raise ValueError(f"meets, line {number}: {line[0]} {line[1]} {line[2]} given twice")
            row[a] |= 1 << b
            row[b] |= 1 << a
        self.meets = rows

    def name_mask(self, index, name):
        """The name of a mask index, for the header: <PREFIX>_MASK_<NAME>."""
        self.mask_names[index] = name

    def add_sound(self, name, wav=None, samples=None, rate=0, loop=False, codec="adpcm", stereo=False, side=1, gain=1.0):
        """
        A sound by its name, the next number (dgx_ge_sound.h): the header gets <PREFIX>_SOUND_<NAME>. Its samples, if
        any: a WAV file (PCM of 8 or 16 bits, mono or stereo, any rate) or samples given (signed 16-bit, at rate: a
        list of values, or of (left, right) pairs for stereo); kept mono unless stereo (a stereo one is then kept so,
        a mono one is mono anyway); as IMA ADPCM, 4 bits a sample (codec "adpcm"), or 8 bits unsigned ("pcm8"); loop:
        it goes round until stopped. Stereo is kept as the middle (L + R) / 2 at the full rate and the side (L - R) / 2
        at a 2^side-th of it (side=1: half; the two of one signal differ little), side=None: left and right as they
        are; channels that hardly differ are kept mono. gain: its loudness against the recording (0.5 half), made into
        its samples here (nothing at play). Without samples it is only a name: it plays nothing. A name given before
        without samples (a document names its sounds, add_sprites) gets them now, at its number; one whose samples a
        document's sounds/<name>.wav gave is refused (which of the two would it be?). Returns its number.
        """
        if name in self.sound_files:
            raise ValueError(f"sound {name}: its samples are taken from {self.sound_files[name]} beside the document already (add_sprites); "
                             "a sound given otherwise (other options, another file) keeps no file of its name there")
        at = self.sounds.index(name) if name in self.sounds else None
        if at is not None and (self.sound_data[at] is not None or (wav is None and samples is None)):
            raise ValueError(f"sound {name} twice")
        if wav is not None:
            samples, rate = read_wav(wav, stereo)
        if samples is not None and gain != 1.0:
            def g(v):
                return max(-32768, min(32767, int(round(v * gain))))
            samples = [(g(v[0]), g(v[1])) if isinstance(v, (tuple, list)) else g(v) for v in samples]
        if samples is not None and len(samples) and isinstance(samples[0], (tuple, list)):
            # stereo made mono when it is not asked for, or when its channels differ by less than a step of 8 bits
            if not stereo or max(abs(l - r) for l, r in samples) < 256:
                samples = [(l + r) // 2 for l, r in samples]
        if side is not None and not 0 <= side <= 3:
            raise ValueError(f"sound {name}: side 0..3 (its rate the sound's / 2^side) or None, not {side}")
        if samples is not None and (not rate or rate > 65535):
            raise ValueError(f"sound {name}: a rate of 1..65535, not {rate}")
        if codec not in SOUND_CODECS:
            raise ValueError(f"sound {name}: codec adpcm or pcm8, not {codec}")
        data = (list(samples), rate, loop, codec, side) if samples is not None and len(samples) else None
        if at is not None:
            self.sound_data[at] = data  # the name's samples
            return at
        self.sounds.append(name)
        self.sound_data.append(data)
        return len(self.sounds) - 1

    def set_music_synth(self, synth):
        """The project's synthesizer of music: fm (the default), chip or nes; a song's #synth overrides it (dgx_ge_music.py)."""
        from dgx_ge_music import SYNTHS

        if synth not in SYNTHS:
            raise ValueError(f"synth {synth!r}: chip, nes or fm")
        self.music_synth = synth

    def add_music_set(self, name, text, path=None):
        """
        A set of instruments of the project by its name (#set <name> of a song): its text, a #synth line and
        instruments only (dgx_ge_music.py), checked here (its errors name path); it goes before the engine's sets of
        the same name (tools/music_sets/). A document's sets are the files music/sets/<name>.mml beside it.
        """
        from dgx_ge_music import NAME, MusicError, read_set

        if not re.fullmatch(NAME, name) or name in self.music_sets:
            raise ValueError(f"music set {name!r}: a name (a letter, then letters, digits, _ or -), once")
        try:
            read_set(text, name)
        except MusicError as e:
            raise MusicError(f"{path or f'music set {name}'}: {e}") from None
        self.music_sets[name] = text

    def _music_set(self, name):
        """The text of a set of the project, or None (then the engine's)."""
        if name in self.music_sets:
            return self.music_sets[name]
        for d in self.music_set_dirs:
            p = os.path.join(d, f"{name}.mml")
            if os.path.isfile(p):
                with open(p, encoding="utf-8") as f:
                    return f.read()
        return None

    def add_music(self, name, text=None, path=None, synth=None):
        """
        A music by notes by its name, the next number: the header gets <PREFIX>_MUSIC_<NAME>. Its text is MML
        (dgx_ge_music.py: channels A..H, instruments @n = ..., notes, lengths, ties, repeats, the loop point $), made
        into a song of channels, instruments and notes; its errors name the file (path; none: the music) and the line
        and column. Without a text it is only a name (the same as a script's music <name> before it): it plays
        nothing; a name given before without notes gets them now, at its number. synth: its synthesizer (chip, nes, fm;
        None: the project's, set_music_synth), unless the text says its own (#synth); its #set is a set of the project
        (add_music_set, a document's music/sets/) or the engine's. The songs go with the sounds' samples (the blob
        SOUNDS, its version 2; Pack.write's sounds_path): a board without sound carries none. Returns its number.
        """
        from dgx_ge_music import MusicError, assemble

        if name in ("stop", "volume") or not re.fullmatch(r"[A-Za-z_]\w*", name):
            raise ValueError(f"music {name!r}: a name as scripts write it (a letter or _, then letters, digits, _), not stop or volume")
        at = self.musics.index(name) if name in self.musics else None
        if at is not None and (at < len(self.music_data) and self.music_data[at] is not None or text is None):
            raise ValueError(f"music {name} twice")
        song = None
        if text is not None:
            try:
                song = assemble(text, synth or self.music_synth, self._music_set)
            except MusicError as e:
                raise MusicError(f"{path or f'music {name}'}: {e}") from None
        if at is None:
            if len(self.musics) == 255:
                raise ValueError(f"music {name}: 255 musics at most (255 is a script's music stop)")
            self.musics.append(name)
            self.music_data.append(None)
            at = len(self.musics) - 1
        while len(self.music_data) < len(self.musics):  # names the scripts gave
            self.music_data.append(None)
        self.music_data[at] = song
        return at

    def _sounds_blob(self):
        """
        SOUNDS: 'DGSN', version 1, the count; for each sound 12 bytes: the offset of its data from the start of the
        blob, its samples, its rate, its codec (bits 0-3; bit 5: middle and side, bit 6: stereo, bit 7: it goes
        round), the side's rate as a shift (its samples: samples >> shift, rounded up); then the data: a stream for
        each channel one after the other (left and right, or the middle and the side), an ADPCM sound from the
        predictor (int16), step index (byte) and a byte 0 of each stream, then each stream's nibbles from a byte of
        its own (the first in the low half).
        """
        # with music, version 2: the count of the musics after that of the sounds, 8 bytes a music after the sounds'
        # entries (the offset of its song, its size; 0: a name only), its songs after the samples; without, version 1
        musics = self.musics if any(self._music_songs()) else []
        head = struct.pack("<IHHHH", 0x4E534744, 2, len(self.sounds), len(musics), 0) if musics else struct.pack("<IHH", 0x4E534744, 1, len(self.sounds))
        data, entries = b"", []
        at = len(head) + 12 * len(self.sounds) + 8 * len(musics)
        for d in self.sound_data:
            if d is None:
                entries.append(struct.pack("<IIHBB", 0, 0, 0, 0, 0))
                continue
            samples, rate, loop, codec, side = d
            stereo, shift = isinstance(samples[0], (tuple, list)), 0
            if not stereo:
                streams = [samples]
            elif side is None:
                streams = [[l for l, _ in samples], [r for _, r in samples]]
            else:
                # the side at a 2^side-th of the rate: the mean of each run of its samples
                shift, mid, dif = side, [(l + r) // 2 for l, r in samples], [(l - r) // 2 for l, r in samples]
                k = 1 << shift
                streams = [mid, [sum(dif[i:i + k]) // len(dif[i:i + k]) for i in range(0, len(dif), k)]]
            if codec == "adpcm":
                coded = [ima_adpcm_stream(st) for st in streams]
                body  = b"".join(struct.pack("<hBB", p, i, 0) for (p, i), _ in coded) + b"".join(n for _, n in coded)
            else:
                body = b"".join(bytes((max(-32768, min(32767, v)) >> 8) + 128 for v in st) for st in streams)
            flags = SOUND_CODECS[codec] | (0x20 if stereo and side is not None else 0) | (0x40 if stereo else 0) | (0x80 if loop else 0)
            entries.append(struct.pack("<IIHBB", at + len(data), len(samples), rate, flags, shift))
            data += body
        for song in self._music_songs() if musics else []:
            entries.append(struct.pack("<II", at + len(data) if song else 0, len(song or b"")))
            data += song or b""
        return head + b"".join(entries) + data

    def _music_songs(self):
        """The songs of the musics by their numbers, None a name only (a script's music <name> named it last)."""
        return [self.music_data[i] if i < len(self.music_data) else None for i in range(len(self.musics))]

    def add_blob(self, name, data):
        """
        Bytes the game makes sense of itself; returns its number. A name once: it is a number of the header. The names
        of the blobs the packer adds itself (OWN_BLOBS: STRINGS, GAME, ...) are not for others.
        """
        self._new_blob_name(name)
        self.blobs.append((name, bytes(data)))
        return len(self.blobs) - 1

    def _new_blob_name(self, name):
        if name_of(name) in OWN_BLOBS + (TCL_BLOBS if self.tcl else ()):
            raise ValueError(f"a blob named {name}: the packer's own blob {name_of(name)} has that name (an animation, a dialog, a blob)")
        if any(n == name for n, _ in self.blobs):
            raise ValueError(f"a blob named {name} twice (an animation and a dialog of one name?)")

    def _own_blob(self, name, data):
        """A blob the packer makes as it writes the pack: made again by a second write, in its place."""
        for i, (n, _) in enumerate(self.blobs):
            if n == name:
                self.blobs[i] = (name, bytes(data))
                return
        self.blobs.append((name, bytes(data)))

    def add_constants(self, **constants):
        """
        Names of numbers of the game its scripts and the conditions of its dialogs write instead of the numbers (the
        ticks of a second, the frame of a cut scene, the numbers of its tiles, its signals, the bits of what a board
        can): in the text as people read it, numbers in the pack, the packer makes one of the other; and the game's C
        reads them in the header, <PREFIX>_<NAME> (one name of the header for two things is refused, header). Given
        before the animations and dialogs that write them; the same name again: its value replaced, its place kept.
        A value is a whole 32-bit number, as the scripts' numbers are (83, or 83.0 as a JSON writer may give it): 2.5,
        "83", True are refused, not cut to a number the text did not say.
        """
        for name, value in constants.items():
            whole = not isinstance(value, bool) and (isinstance(value, int) or isinstance(value, float) and value.is_integer())
            if not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", name) or not whole or not -2 ** 31 <= value < 2 ** 31:
                raise ValueError(f"constant {name}: a name and a whole 32-bit number, not {value!r}")
            self._not_a_variable(name, "constant")
            self.constants[name] = int(value)

    def add_variable(self, name, value=0):
        """
        A variable of the game (include/dgx_ge_game.h): a number that changes as the game plays and belongs to no actor
        (a setting, a score, the state of the game's rules), the value it begins with a whole 32-bit number. Numbered in
        the order declared; the header names them, <PREFIX>_GAME_VAR_<NAME> and <PREFIX>_GAME_VAR_COUNT; the blob
        VARIABLES (added when the pack is written) holds the values they begin with. Scripts and dialogs read it as
        game_var.<name>, scripts write it (set, add game_var.<name>), dialogs' controls edit it: declared before the
        animations and dialogs that name it. A name once; not a name of a constant (add_constants), of a number of the
        game (add_game) or of a question to the game an animation declares (game <name>): one name, one thing.
        """
        whole = not isinstance(value, bool) and (isinstance(value, int) or isinstance(value, float) and value.is_integer())
        if not isinstance(name, str) or not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", name) or not whole or not -2 ** 31 <= value < 2 ** 31:
            raise ValueError(f"variable {name}: a name and a whole 32-bit number, not {value!r}")
        if any(name_of(n) == name_of(name) for n, _ in self.variables):
            raise ValueError(f"variable {name}: declared already (names alike in upper case are one name of the header)")
        for n in self.constants:
            if name_of(n) == name_of(name):
                raise ValueError(f"variable {name}: {n} is a constant (add_constants): give the variable another name")
        for n, _ in self.game:
            if name_of(n) == name_of(name):
                raise ValueError(f"variable {name}: {n} is a number of the game (add_game): give the variable another name")
        for kind, questions in self.games.items():
            for n in questions:
                if name_of(n) == name_of(name):
                    raise ValueError(f"variable {name}: {n} is a question to the game of {kind} (game.{n}): give the variable another name")
        if len(self.variables) == VARS_MAX:
            raise ValueError(f"variable {name}: {VARS_MAX} variables at most")
        self.variables.append((name, int(value)))

    def _not_a_variable(self, name, what):
        """A name of another thing that is not to be a variable's too."""
        for n, _ in self.variables:
            if name_of(n) == name_of(name):
                raise ValueError(f"{what} {name}: {n} is a variable of the game (add_variable): give it another name")

    def _variable_names(self):
        return [n for n, _ in self.variables]

    def add_field(self, name, size, keyboard=None, letters=None):
        """
        A text field of the game, which a dialog's answer edits (field <name>): <PREFIX>_FIELD_<NAME>, its number (the
        game's dgx_ge_field_t of the cast by it), and <PREFIX>_FIELD_<NAME>_SIZE, the bytes the game gives it, the 0
        at the end too (2..255). What can be typed into it, and the caret '_', a font that shows it must have (a font
        typed, add_font: typed_letters()): keyboard, the JSON of a layout of DGX-DI's keyboard (its editor's: each key's
        label, else its character and its character with shift, as DGX-DI draws them; its labels drawn in that font
        too); letters, a string of them (typed otherwise). Given before the dialogs that edit it. Its number.
        """
        if not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", name) or any(n == name for n, _ in self.fields):
            raise ValueError(f"field {name}: a name, once")
        if not 2 <= int(size) <= 255:
            raise ValueError(f"field {name}: its size 2..255 bytes, the 0 at the end too, not {size}")
        if keyboard:
            with open(keyboard, encoding="utf-8") as f:
                layout = json.load(f)
            if layout.get("format") != "dgx-di-keyboard":
                raise ValueError(f"field {name}: {keyboard} is not a layout of DGX-DI's keyboard")
            for page in layout.get("pages", []):
                for row in page.get("rows", []):
                    for key in row:
                        if key.get("label"):
                            self.field_letters.update(key["label"])
                        elif "char" in key:
                            self.field_letters.update(key["char"] + key.get("upper", ""))
        self.field_letters.update(letters or "")
        self.field_letters.add("_")
        self.fields.append((name, int(size)))
        return len(self.fields) - 1

    def script_points(self):
        """The points by the names scripts give them: as the header knows them, and in small letters."""
        return dict(self.point_names, **{n.lower(): v for n, v in self.point_names.items()})

    def script_masks(self):
        """The masks an animation's text may name where a mask goes: by their names, as in meets."""
        return {n: i for i, n in self.mask_names.items()}

    def add_anim(self, name, text, path=None):
        """
        Scripts of animation (see dgx_ge_anim.py) as a blob; the pictures they
        name are those added before. Events are the pack's: one name, one
        number for every kind, so a hit of one kind means the same to another.
        The header gets the numbers of the scripts, events and params:
        <PREFIX>_<NAME>_SCRIPT_<script>, <PREFIX>_<NAME>_EVENT_<event> (and
        <PREFIX>_EVENT_<event>), <PREFIX>_<NAME>_PARAM_<param>, and the
        questions to the game it declares: <PREFIX>_<NAME>_GAME_<name>.
        path: the file the text is of, for its errors (none: they name the animation).
        """
        from dgx_ge_anim import assemble

        images = {im[0]: i for i, im in enumerate(self.images)}
        points = self.script_points()
        # kinds (shots, draw, count) by the names of the blobs added before
        kinds = {n: i for i, (n, _) in enumerate(self.blobs)}
        # the params of the kinds added before (its. of a sense of them), and this one as a kind of its own
        kind_params = {n: list(ps) for n, _, _, ps in self.anims}
        with _errors_of(path, f"animation {name}"):
            done = assemble(text, images, points, self.events, kinds, self.timers, kind_params, (name, len(self.blobs)), self.constants,
                            self.script_masks(), musics=self.musics, game_vars=self._variable_names(), late_talks=True)
            self._questions_not_variables(done.games)
        self.anims.append((name, done.scripts, done.events, done.params))
        self.games[name] = done.games
        number = self.add_blob(name, done.blob)
        self.late_talks += [(number, at, talk) for at, talk in done.talks]
        self._number_known_talks()
        return number

    def add_anims(self, anims):
        """
        Animations that sense one another (a wolf and the sheep it hunts): [(name, text)] or [(name, text, path)], as
        add_anim each, but every one knows the others as kinds (sense, shoot, appear, count) and their params (its.),
        whatever their order: their blobs are numbered first, in this order, then each is made. Returns their numbers.
        """
        return self.add_both(anims)

    def add_both(self, anims, kinds=(), bases=(), commands=(), later=None):
        """
        Kinds of both languages that name one another, whatever their order: anims as add_anims takes them, the rest as
        add_kinds does. Each knows the others and their params, and a timer or a music that one names the others may name
        too. The blobs of anims are numbered first, then those of kinds. Returns their numbers.
        """
        from dgx_ge_anim import assemble

        anims = [(a[0], a[1], a[2] if len(a) > 2 else None) for a in anims]
        names = [n for n, _, _ in anims]
        if len(set(names)) != len(names) or any(n == b for n in names for b, _ in self.blobs):
            raise ValueError(f"animations {names}: a name twice")
        if kinds and not self.tcl:
            from dgx_ge_tcl import Scripts
            for name in (n for n, _ in self.blobs if name_of(n) in TCL_BLOBS):
                raise ValueError(f"a blob named {name}: in a pack with kinds of Tcl {name_of(name)} is the packer's own blob: the game's needs another name")
            self.tcl = Scripts()
        for name in names:
            self._new_blob_name(name)
        first = len(self.blobs)
        for name in names:
            self.blobs.append((name, None))  # a number now, the blob below
        for name, _ in kinds:
            self._new_blob_name(name)
            self.blobs.append((name, None))
        images = {im[0]: i for i, im in enumerate(self.images)}
        points = self.script_points()
        known = {n: i for i, (n, _) in enumerate(self.blobs)}
        kind_params = {n: list(ps) for n, _, _, ps in self.anims}
        for name, text, _ in anims:  # the params each declares, in order: param <name> <value>
            kind_params[name] = [m.group(1) for m in (re.match(r"\s*param\s+(\w+)\b", line.split("#")[0]) for line in text.splitlines()) if m]
        if kinds:
            self.tcl.add(kinds, bases, commands, later, len(self.images))
            if anims:
                kind_params.update(self.tcl.params(self, [text for _, text, _ in anims]))
        for i, (name, text, path) in enumerate(anims):
            with _errors_of(path, f"animation {name}"):
                done = assemble(text, images, points, self.events, known, self.timers, kind_params, (name, first + i), self.constants,
                                self.script_masks(), musics=self.musics, game_vars=self._variable_names(), late_talks=True)
                self._questions_not_variables(done.games)
            self.anims.append((name, done.scripts, done.events, done.params))
            self.games[name] = done.games
            self.blobs[first + i] = (name, done.blob)
            self.late_talks += [(first + i, at, talk) for at, talk in done.talks]
        self._number_known_talks()
        if kinds:
            self.tcl.compile(self)
        for name, _ in kinds:
            scripts, params, games = self.tcl.anim(name)
            self._questions_not_variables(games, f"{self.tcl.module.homes[name]}: ")
            self.anims.append((name, scripts, list(self.events), params))
            self.games[name] = games
        return list(range(first, first + len(anims) + len(kinds)))

    def add_kinds(self, kinds, bases=(), commands=(), later=None):
        """
        Kinds whose scripts are Tcl: [(name, path)], the class <name> in each file; bases: files of classes and procedures
        they share, compiled before them; commands: .tcmd files of the game's own commands in C; later: names the scripts
        use of what is added after them, {"talk": [...], "exit": [...], "timer": [...], "music": [...]}. The variables of the
        game they name, ::game(<name>), are declared before them (add_variable). Returns their numbers.

        They are kinds as those of add_anims are, for all that names one, and the header gets the same names of them; kinds
        of the two languages that name one another are added together (add_both). The pictures they name are those added
        before, a series of them (WALK_1, WALK_2, ... one after another) as WALK. All the scripts of a pack are one module,
        the blob SCRIPTS, made as the pack is written, when all has its number. The blob PARAM_NAMES beside it has the
        names of the params of the kinds of .anim, which the scripts read by their names (its) and give (appear -with).
        """
        return self.add_both((), kinds, bases, commands, later)

    def _questions_not_variables(self, questions, where=""):
        """The questions to the game an animation declares: none named as a variable (alike in upper case too); where: before the error."""
        for q in questions:
            for n, _ in self.variables:
                if name_of(n) == name_of(q):
                    raise ValueError(f"{where}game {q}: {n} is a variable of the game (game_var.{n}), not a question to it")

    def translate(self, po_path):
        """The language of the pack: translations of msgid in contexts (a gettext .po). Before the dialogs."""
        from dgx_ge_dialog import read_po
        self.strings.translations.update(read_po(po_path))

    def add_dialog(self, text, path=None):
        """
        A dialog (see dgx_ge_dialog.py) as a blob named as the dialog; the kinds
        its roles name are animations added before. Its strings go into the
        strings of the pack (one blob, STRINGS, added when the pack is written).
        The header gets <PREFIX>_<DIALOG>_ROLE_<role> and <PREFIX>_STYLE_<style>.
        path: the file the text is of, for its errors (none: they name the dialog).
        """
        from dgx_ge_dialog import assemble_dialog
        kinds = {n: i for i, (n, _) in enumerate(self.blobs)}
        params = {name: {p: (i, 0) for i, p in enumerate(ps)} for name, _, _, ps in self.anims}
        named = re.search(r"^\s*dialog\s+(\w+)", text, re.M)
        with _errors_of(path, f"dialog {named.group(1)}" if named else "a dialog"):
            done = assemble_dialog(text, self.strings, kinds, params, self.events, self.styles, {im[0]: i for i, im in enumerate(self.images)},
                                   self.timers, self.constants, {n: i for i, (n, _) in enumerate(self.fields)}, self._variable_names())
        self.dialogs.append((done.name, done.roles))
        number = self.add_blob(name_of(done.name), done.blob)
        self._number_talks(name_of(done.name), number)
        return number

    def _number_known_talks(self):
        """The talks waiting that name a blob there is already (named otherwise than as the header names it: found)."""
        for _, _, talk in list(self.late_talks):
            known = [i for i, (n, _) in enumerate(self.blobs) if n is not None and name_of(n) == name_of(talk)]
            if known:
                self._number_talks(talk, known[0])

    def _number_talks(self, name, number):
        """The talks of take that named this blob before it was added (as the header names it: found, FOUND): its number written in."""
        for blob, at, talk in [t for t in self.late_talks if name_of(t[2]) == name_of(name)]:
            n, data = self.blobs[blob]
            self.blobs[blob] = (n, data[:at] + struct.pack("<H", number) + data[at + 2:])
        self.late_talks = [t for t in self.late_talks if name_of(t[2]) != name_of(name)]

    def add_font(self, name, points=None, mono=False, family=None, postscript=None, source=None, dgx=None, file=None, letters=None,
                 texts=True, typed=False):
        """
        A font of the game by name, in the table in this order (<PREFIX>_FONT_<NAME>); styles name it. Given how, it is
        a request of DGX's fonts (write_fonts: DGX makes it for the board, or takes it as it is): made, at points of the
        frame (times the board's scale), mono, of a family (a pattern of the rules) or a face by its PostScript name, or
        of a font file (source); as it is, one of DGX's own (dgx) or a font of the game (file, a .c it compiles). letters:
        characters it must have besides; texts: whether it must have the letters the pack prints (its dialogs); typed:
        whether it shows the game's text fields (the style of a dialog that edits them; a keyboard's labels): it must
        have what can be typed into them (typed_letters). A name only: the font named, its request given before or
        after, or by the game itself.
        """
        if not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", name):
            raise ValueError(f"font {name}: a C identifier (DGX names the font dgx_font_{name})")
        if name not in self.fonts:
            self.fonts.append(name)
        how = {k: v for k, v in (("points", points), ("mono", mono), ("family", family), ("postscript", postscript), ("source", source),
                                 ("dgx", dgx), ("file", file), ("letters", letters)) if v}
        if how:
            made, kept = bool(points or source), bool(dgx or file)
            if made == kept or (dgx and file) or (kept and (mono or family or postscript)) or (family and postscript):
                raise ValueError(f"font {name}: made (points, with mono, family or postscript; or a source) or kept as it is (dgx or file)")
            how["texts"], how["typed"] = texts, typed
            if self.font_requests.get(name, how) != how:
                raise ValueError(f"font {name}: told twice, differently")
            self.font_requests[name] = how
        return self.fonts.index(name)

    def write_fonts(self, path, letters_path=None):
        """
        The requests of the game's fonts (add_font) as DGX's file of requests (DGX's font2c/dgx_fonts.py; the words a
        contract with DGX): a need a font in the order of the table, paths from the file's directory; a font that must
        have what the pack prints takes letters_path as its text (write_letters); a font typed, besides, what can be typed
        into the game's fields, a file written beside letters_path (<name>.typed). Read by the game's build through the
        engine (dgx_ge_fonts in its project_include.cmake) and by a host's (dgx_fonts.py build).
        """
        here = os.path.dirname(os.path.abspath(path))
        typed_path = None
        if letters_path and self.field_letters and any(how.get("typed") for how in self.font_requests.values()):
            typed_path = os.path.splitext(letters_path)[0] + ".typed"
            write_files([(typed_path, self.typed_letters() + "\n")])
        lines = ["# The fonts of the game, as requests of DGX's fonts: made by dgx_ge_pack.py (Pack.add_font), not to be edited."]
        for name in self.fonts:
            how = self.font_requests.get(name)
            if not how:
                continue
            lines.append(f"need {name}")
            if how.get("points"):
                lines.append(f"size {how['points']}pt")
            if how.get("mono"):
                lines.append("mono 1")
            for key in ("family", "postscript", "dgx"):
                if how.get(key):
                    lines.append(f"{key} {how[key]}")
            for key in ("source", "file"):
                if how.get(key):
                    lines.append(f"{key} {os.path.relpath(os.path.abspath(how[key]), here)}")
            if how["texts"] and letters_path:
                lines.append(f"text {os.path.relpath(os.path.abspath(letters_path), here)}")
            if how.get("typed") and typed_path:
                lines.append(f"text {os.path.relpath(os.path.abspath(typed_path), here)}")
            if how.get("letters"):
                lines.append(f"letters {how['letters']}")
        write_files([(path, "\n".join(lines) + "\n")])

    def add_style(self, name, **f):
        """
        How a dialog in this style looks (see include/dgx_ge_talk_view.h). Fields, all may be left out:
          frame "fill" | "picture" | "none"; picture (a picture of the pack), insets [l, t, r, b];
          place [x, y, w, h] (x, y below 0: from the right, the bottom; w, h 0 or below: the frame's size less so much);
          padding [l, t, r, b]; font (a name of the game's fonts); scale [max, min] (a handwritten font: the heights of a
          line in points, the largest the text goes into; a font of pixels is drawn at its own size); important (bool);
          scroll_ms, wait_ms; fill, border, text, bar, name_color: colors (r, g, b); border_width;
          appear "now" | "letters", letter_ms (a letter every so many ms); show_name (the name of the one speaking above the line);
          pen "soft" | "hard" (a handwritten font: soft, its edges mixed with what lies under it; a font of pixels as it is);
          portrait "left" | "right" | "none", portrait_width (the room for it: the text narrower by so much and the left padding);
          align "left" | "middle" | "right" (each line of the text in its field).
        A frame of a picture: its insets cut it into nine pictures (corners, edges, the middle; <STYLE>_FRAME_0..8, row
        after row), the corners drawn as they are, the edges and the middle laid again and again; each at least a point.
        """
        if f.get("frame") == "picture":
            f = dict(f, picture_first=self._cut_frame(name, f.get("picture"), f.get("insets", (0, 0, 0, 0))))
        if name not in self.styles:
            self.styles.append(name)
        if f.get("font") and f["font"] not in self.fonts:
            self.fonts.append(f["font"])
        self.style_data[name] = f

    def add_crop(self, name, picture, x, y, width, height, origin=(0, 0)):
        """A part of a picture of the pack as a picture of its own, of the same set (a head out of a frame: a portrait); its number."""
        found = [im for im in self.images if im[0] == picture]
        if not found:
            raise ValueError(f"crop {name}: no picture {picture}")
        _, set_id, w, h, _, _, bits, data = found[0]
        if x < 0 or y < 0 or width < 1 or height < 1 or x + width > w or y + height > h:
            raise ValueError(f"crop {name}: {x}, {y}, {width} x {height} is not inside {picture} ({w} x {h})")
        values = unpack_pixels(data, w, h, bits)
        return self._image(name, set_id, width, height, [values[(y + j) * w + x + i] for j in range(height) for i in range(width)], bits, origin)

    def _cut_frame(self, style, picture, insets):
        """The nine pictures of a frame cut out of a picture of the pack by insets l, t, r, b: the number of the first."""
        found = [i for i, im in enumerate(self.images) if im[0] == picture]
        if not found:
            raise ValueError(f"style {style}: no picture {picture} for its frame")
        name, set_id, w, h, ox, oy, bits, data = self.images[found[0]]
        values = unpack_pixels(data, w, h, bits)
        l, t, r, b = insets
        if min(l, t, r, b) < 1 or w - l - r < 1 or h - t - b < 1:
            raise ValueError(f"style {style}: insets {insets} do not cut {picture} ({w} x {h}) into nine pictures of a point at least")
        cols, rows = ((0, l), (l, w - r), (w - r, w)), ((0, t), (t, h - b), (h - b, h))
        first = len(self.images)
        for i, (y0, y1) in enumerate(rows):
            for j, (x0, x1) in enumerate(cols):
                piece = [values[y * w + x] for y in range(y0, y1) for x in range(x0, x1)]
                self._image(f"{name_of(style)}_FRAME_{3 * i + j}", set_id, x1 - x0, y1 - y0, piece, bits, (0, 0))
        return first

    def _styles_blob(self):
        images = {im[0]: i for i, im in enumerate(self.images)}
        out = struct.pack("<IHH", 0x54534744, 1, len(self.styles))  # "DGST", version, count
        for name in self.styles:
            f = self.style_data.get(name)
            if f is None:
                out += bytes([0xFF]) + bytes(47)  # named, not made: the engine's default
                continue
            frame = {"none": 0, "fill": 1, "picture": 2}[f.get("frame", "fill")]
            appear = {"now": 0, "letters": 1}[f.get("appear", "now")] | (0x80 if f.get("pen") == "soft" else 0)
            picture = f["picture_first"] if f.get("picture_first") is not None else images[f["picture"]] if f.get("picture") else 0xFFFF
            x, y, w, h = f.get("place", (4, -4, -8, 44))
            hi, lo = f.get("scale", (1, 1))

            def rgb(k, d):
                return bytes(f.get(k, d))[:3]
            out += struct.pack("<BBH4B4h4BBBBBHH", frame, appear, picture, *f.get("insets", (0, 0, 0, 0)), x, y, w, h, *f.get("padding", (6, 4, 6, 4)),
                               self.fonts.index(f["font"]) if f.get("font") else 0, hi, lo, 1 if f.get("important") else 0,
                               f.get("scroll_ms", 1200), f.get("wait_ms", 0))
            out += rgb("fill", (16, 16, 48)) + bytes([f.get("border_width", 1)]) + rgb("border", (200, 200, 220)) + bytes([f.get("letter_ms", 40)])
            side = {"none": 0, "left": 1, "right": 2}[f.get("portrait", "none")]
            out += rgb("text", (240, 240, 240)) + bytes([side]) + rgb("bar", (64, 64, 140)) + bytes([f.get("portrait_width", 0)])
            out += rgb("name_color", (255, 220, 120))
            align = {"left": 0, "middle": 1, "right": 2}[f.get("align", "left")]
            out += bytes([(1 if f.get("show_name") else 0) | align << 1])
        return out

    def write_pot(self, path):
        """Every msgid of the dialogs in its context: the template a translation is made from."""
        write_files([(path, self.strings.pot())])

    def letters(self):
        """
        The letters the pack can print: those of its strings in its language (the lines of its dialogs and their forms,
        the names of roles, the answers), a hole of a number in them ({minutes}) as the digits and the minus it may
        print. Control characters (a line's end) are no letters; a space is one. What a font made for the game must
        have, and no more: DGX's font requests take it as a text (TEXTS <pack>.letters).
        """
        shown = set()
        for text in self.strings.texts:
            for part in re.split(r"(\{(?:game_var\.)?\w*\})", text):
                if re.fullmatch(r"\{(?:game_var\.)?\w*\}", part):
                    shown.update("0123456789-")
                else:
                    shown.update(c for c in part if c.isprintable())
        return "".join(sorted(shown))

    def typed_letters(self):
        """What can be typed into the game's text fields (add_field) and the caret: what a font typed must have besides."""
        return "".join(sorted(c for c in self.field_letters if c.isprintable()))

    def write_letters(self, path):
        """The letters the pack can print (letters()) as a text, a line of them."""
        write_files([(path, self.letters() + "\n")])

    def build(self):
        """
        The bytes of the pack. Its fingerprint (a save of a game knows its data by it) is the CRC-32 of the same pack with
        a header of 52 bytes, which has no names in it, the fingerprint 0 meanwhile: it depends on what the pack holds
        alone, and a pack made again of the same has the one it had before its header came to have the names.
        """
        pack = self._laid_out(HEADER_BYTES)
        struct.pack_into("<II", pack, 48, zlib.crc32(self._laid_out(ID_HEADER_BYTES)), self.names())
        return bytes(pack)

    def _laid_out(self, header_bytes):
        """The pack with a header of so many bytes, 0 where its fingerprints are."""
        tables = len(self.sets) * 8 + len(self.images) * 16 + len(self.blobs) * 8 + len(self.masks) * 16 + len(self.points) * 8
        data_at = header_bytes + tables
        data = bytearray()

        def place(chunk):
            at = data_at + len(data)
            data.extend(_align4(chunk))
            return at

        sets = b"".join(struct.pack("<IHH", place(b"".join(bytes(c) for c in colors)), len(colors), 0) for _, colors in self.sets)
        images = b"".join(
            struct.pack("<HHhhBBHI", w, h, ox, oy, bits, 0, s, place(pixels)) for _, s, w, h, ox, oy, bits, pixels in self.images
        )
        blobs = b"".join(struct.pack("<II", place(blob), len(blob)) for _, blob in self.blobs)
        masks = b"".join(struct.pack("<HBBhhHHI", im, index, 0, x, y, w, h, place(bits))
                         for im, index, x, y, w, h, bits in sorted(self.masks, key=lambda m: (m[0], m[1])))
        points = b"".join(struct.pack("<HBbhh", im, number, z, x, y) for (im, number), (x, y, z) in sorted(self.points.items()))
        sets_at = header_bytes
        images_at = sets_at + len(sets)
        blobs_at = images_at + len(images)
        masks_at = blobs_at + len(blobs)
        points_at = masks_at + len(masks)
        meets_at = place(struct.pack("<32H", *self.meets["own"], *self.meets["foreign"])) if self.meets else 0
        size = data_at + len(data)
        header = struct.pack("<IHHIHHHHIIIIIHHI", MAGIC, VERSION, header_bytes, size, len(self.sets), len(self.images), len(self.blobs),
                             len(self.masks), sets_at, images_at, blobs_at, masks_at, points_at, len(self.points), 0, meets_at)
        return bytearray(header + bytes(header_bytes - len(header)) + sets + images + blobs + masks + points + bytes(data))

    def names(self):
        """
        The fingerprint of the names and numbers of the pack (dgx_ge_pack_names): the CRC-32 of the lines #define of its C
        header, in their order, but for the one that says it; what else is there, checks of the build and comments, does not
        count. A program built with another number was built with other numbers than the pack's. 0 when the header would give
        a name twice: there is none then.
        """
        try:
            lines = self.header(self.prefix, names=0).splitlines(True)
        except _NameClash:
            return 0  # no header, so no program built with one; the pack is made as it is, header() refuses
        own = f"#define {self.prefix}_PACK_NAMES "
        return zlib.crc32("".join(line for line in lines if line.startswith("#define ") and not line.startswith(own)).encode())

    def _map_bytes(self):
        """
        The bytes for the maps of all the sets one after another (dgx_ge_frame_pack_colors): a byte a color, and room for a
        whole map after them. DGX reads 15 bytes of a map for a picture of 4 bits and 255 for one of 8, however few colors
        the set has. The room is by the pictures of the whole pack, since one may be drawn by the map of another set. A
        color more is a byte more always, so the fingerprint of the names (names) changes with it.
        """
        if not self.sets:
            return 0
        return sum(len(colors) for _, colors in self.sets) + (255 if any(image[6] == 8 for image in self.images) else 15)

    def header(self, guard, names=None):
        """The C header of the pack; names: what it says their fingerprint is, self.names() when not given."""
        if names is None:
            names = self.names()
        lines = [f"/* Made by dgx_ge_pack.py: the numbers of {self.prefix.lower()}.pack. Do not edit. */", "#pragma once",
                 f"#define {self.prefix}_PACK_NAMES 0x{names:08x}u", ""]
        for kind, items in (("SET", self.sets), ("IMG", self.images), ("BLOB", self.blobs)):
            for i, item in enumerate(items):
                lines.append(f"#define {self.prefix}_{kind}_{name_of(item[0])} {i}")
            lines.append(f"#define {self.prefix}_{kind}_COUNT {len(items)}")
            if kind == "SET":
                lines.append(f"#define {self.prefix}_SET_COLOR_COUNT {self._map_bytes()}")
            lines.append("")
        for name, tiles, slots in self.tilesets:
            for i, t in enumerate(tiles):
                lines.append(f"#define {self.prefix}_{name_of(name)}_TILE_{name_of(t)} {i + 1}")
            for i, sl in enumerate(slots):
                lines.append(f"#define {self.prefix}_{name_of(name)}_SLOT_{name_of(sl)} {i}")
            lines.append("")
        for i, (n, _) in enumerate(self.game):
            lines.append(f"#define {self.prefix}_GAME_{name_of(n)} {i}")
        if self.game:
            lines.append("")
        # the game's variables: their numbers in its store (dgx_ge_vars_t: values[]), how many
        variable_lines = set()  # a name of the header for one of them and another thing is refused even with the same number
        for i, (n, _) in enumerate(self.variables):
            variable_lines.add(f"#define {self.prefix}_GAME_VAR_{name_of(n)} {i}")
            lines.append(f"#define {self.prefix}_GAME_VAR_{name_of(n)} {i}")
        if self.variables:
            variable_lines.add(f"#define {self.prefix}_GAME_VAR_COUNT {len(self.variables)}")
            lines += [f"#define {self.prefix}_GAME_VAR_COUNT {len(self.variables)}", ""]
        variable_macros = {line.split()[1] for line in variable_lines}
        # the game's constants (add_constants) for its C, as its scripts name them: the number itself (a negative one in
        # parentheses, the least as C can write it)
        constant_of, constant_line = {}, {}  # macro -> the constant's name, its line: for the clash below
        for name, value in self.constants.items():
            macro = f"{self.prefix}_{name_of(name)}"
            if macro in constant_of:
                raise _NameClash(f"constant {name}: its name in the header, {macro}, is the constant {constant_of[macro]}'s too (names "
                                 "alike in upper case); give one of them another name")
            constant_of[macro] = name
            constant_line[macro] = f"#define {macro} " + (str(value) if value >= 0 else f"({value})" if value > -2 ** 31 else "(-2147483647 - 1)")
            lines.append(constant_line[macro])
        if self.constants:
            lines.append("")
        for g in self.graphs:
            for kind, names in (("EXIT", g.exit_names), ("ENTRY", g.entry_names), ("MAP", [m[0] for m in g.maps])):
                for i, n in enumerate(names):
                    lines.append(f"#define {self.prefix}_{name_of(g.name)}_{kind}_{name_of(n)} {i}")
            lines.append("")
        for index, name in sorted(self.mask_names.items()):
            lines.append(f"#define {self.prefix}_MASK_{name_of(name)} {index}")
        if self.mask_names:
            lines.append("")
        for name, number in self.point_names.items():
            lines.append(f"#define {self.prefix}_POINT_{name_of(name)} {number}")
        if self.point_names:
            lines.append("")
        for i, n in enumerate(self.sounds):
            lines.append(f"#define {self.prefix}_SOUND_{name_of(n)} {i}")
        if self.sounds:
            lines.append(f"#define {self.prefix}_SOUND_COUNT {len(self.sounds)}")
            lines.append("")
        for i, n in enumerate(self.musics):
            lines.append(f"#define {self.prefix}_MUSIC_{name_of(n)} {i}")
        if self.musics:
            lines.append(f"#define {self.prefix}_MUSIC_COUNT {len(self.musics)}")
            lines.append("")
        for i, n in enumerate(self.timers):
            lines.append(f"#define {self.prefix}_TIMER_{name_of(n)} {i}")
        if self.timers:
            lines.append("")
        for i, e in enumerate(self.events):
            lines.append(f"#define {self.prefix}_EVENT_{name_of(e)} {i}")
        if self.events:
            lines.append("")
        if self.anims:
            # the params an actor of the pack keeps at most: the engine is built with DGX_GE_ANIM_PARAMS no fewer
            # (dgx_ge_params_of_pack, project_include.cmake); an animation with more than it keeps does not open, so a
            # build that keeps fewer stops here (the engine's default from its header). Two at least: the lives of cells
            # keep a cell's modifier and tile in the first two (dgx_ge_cells.c)
            params = max(max(len(p) for *_, p in self.anims), 2)
            lines += [f"#define {self.prefix}_ANIM_PARAMS {params}", '#include "dgx_ge_anim.h"', f"#if DGX_GE_ANIM_PARAMS < {self.prefix}_ANIM_PARAMS",
                      f'#error "the actors of this pack keep {params} params, the build fewer (DGX_GE_ANIM_PARAMS): '
                      'dgx_ge_params_of_pack(<this header>) in the game\'s main/CMakeLists.txt"', "#endif", ""]
            in_tcl = {name for name, _ in self.tcl.kinds} if self.tcl else ()
            if any(name not in in_tcl for name, *_ in self.anims):  # not defined: a build that knows nothing of it has the machine
                lines += ["#if defined(DGX_GE_ANIM) && !DGX_GE_ANIM",
                          '#error "this pack has kinds, or rules of a map, in .anim, the build has no machine for them: CONFIG_DGX_GE_ANIM=y"', "#endif", ""]
        if self.tcl:
            lines += self.tcl.header(self.prefix)
        for name, scripts, events, params in self.anims:
            for kind, items in (("SCRIPT", scripts), ("EVENT", events), ("PARAM", params), ("GAME", self.games.get(name, ()))):
                for i, item in enumerate(items):
                    lines.append(f"#define {self.prefix}_{name_of(name)}_{kind}_{name_of(item)} {i}")
            lines.append("")
        for i, s in enumerate(self.styles):
            lines.append(f"#define {self.prefix}_STYLE_{name_of(s)} {i}")
        for i, s in enumerate(self.fonts):
            lines.append(f"#define {self.prefix}_FONT_{name_of(s)} {i}")
        if self.fonts:  # the fonts by name in the order of the table: X(NAME, name) each, for a table of &dgx_font_<name> by name
            lines.append(f"#define {self.prefix}_FONTS(X) " + " ".join(f"X({name_of(s)}, {s})" for s in self.fonts))
        if self.fonts:
            lines.append(f"#define {self.prefix}_FONT_COUNT {len(self.fonts)}")  # the game's fonts by these numbers: so many
        for i, (name, size) in enumerate(self.fields):
            lines += [f"#define {self.prefix}_FIELD_{name_of(name)} {i}", f"#define {self.prefix}_FIELD_{name_of(name)}_SIZE {size}"]
        if self.fields:
            lines.append(f"#define {self.prefix}_FIELD_COUNT {len(self.fields)}")
        for name, roles in self.dialogs:
            for i, r in enumerate(roles):
                lines.append(f"#define {self.prefix}_{name_of(name)}_ROLE_{name_of(r)} {i}")
        if self.screen:
            lines += ["", f"#define {self.prefix}_SCREEN_WIDTH {self.screen[0]}", f"#define {self.prefix}_SCREEN_HEIGHT {self.screen[1]}"]
        for i, w in enumerate(self.zone_kinds):
            if w:
                lines.append(f"#define {self.prefix}_ZONE_{name_of(w)} {i}")
        for scene, names in self.layouts:
            lines.append("")
            for kind, items in names.items():
                for i, n in enumerate(items):
                    if n:
                        lines.append(f"#define {self.prefix}_SCENE_{name_of(scene)}_{kind}_{name_of(n)} {i}")
        # names given alike (stand-1 and stand_1, a set named COUNT): one name of the header for two things
        seen = {}
        for line in lines:
            if line.startswith("#define "):
                macro = line.split()[1].split("(")[0]
                if macro in seen and macro in constant_of:  # a constant is refused even with the same number: alike by chance
                    other = line if seen[macro] == constant_line[macro] else seen[macro]  # the line of the other thing
                    raise _NameClash(f"constant {constant_of[macro]}: its name in the header, {macro}, is another thing's: {other!r}; "
                                     "give the constant another name")
                if macro in seen and macro in variable_macros:  # alike by chance: still two things of one name
                    other = line if seen[macro] in variable_lines else seen[macro]
                    raise _NameClash(f"the header names a variable of the game and another thing {macro}: {other!r}; give one of them "
                                     "another name")
                if macro in seen and seen[macro] != line:
                    raise _NameClash(f"the header names two things {macro}: {seen[macro]!r} and {line!r} (names alike once letters "
                                     "other than A-Z and 0-9 are _)")
                seen[macro] = line
        return "\n".join(lines).rstrip("\n") + "\n"  # a C file ends with a line's end

    def write(self, pack_path, header_path=None, sounds_path=None, lines_path=None):
        """
        The pack, and its header. sounds_path: the samples of the sounds (the blob SOUNDS) written there apart, not in
        the pack: a board without sound leaves them out of its flash; the sounds' names and numbers stay in the header.
        lines_path: the tables of lines of the scripts in Tcl, if there are any, written there and not in the pack: an
        error on the board then gives places dgx_tclc -w turns into lines by them.
        """
        files = []  # all made first, then written together (write_files): a refusal or a file that cannot be written changes none
        for blob, _, talk in self.late_talks:
            # a blob of that name added in another way than as a dialog (add_blob): numbered so too; none: refused
            known = [i for i, (n, _) in enumerate(self.blobs) if name_of(n) == name_of(talk)]
            if not known:
                raise ValueError(f"animation {self.blobs[blob][0]}: take ... talk {talk}: no dialog or blob of that name in the pack")
            self._number_talks(talk, known[0])
        if self.strings.texts:
            self._own_blob("STRINGS", self.strings.blob())  # the strings of the dialogs, once, last
        if self.game:
            self._own_blob("GAME", struct.pack("<IHH", 0x4D474744, 1, len(self.game)) + b"".join(struct.pack("<i", v) for _, v in self.game))
        if self.chases:
            self._own_blob("CHASE", struct.pack("<IHH", 0x48434744, 1, len(self.chases)) + b"".join(r for _, r in self.chases))
        if self.timers:
            self._own_blob("TIMERS", self._timers_blob())   # the timers of the game, by their names
        if self.styles:
            self._own_blob("STYLES", self._styles_blob())   # the styles dialogs name
        for name, song in zip(self.musics, self._music_songs()):
            if song is None:
                self.warnings.append(f"music {name}: named, never given its notes (Pack.add_music): it plays nothing")
        sounding = any(self.sound_data) or any(self._music_songs())
        if sounding and sounds_path:
            files.append((sounds_path, self._sounds_blob()))  # the samples of the sounds apart: a file of the board that plays them
        elif sounding:
            self._own_blob("SOUNDS", self._sounds_blob())   # the samples of the sounds, one blob
        if self.variables:
            # the game's variables: the values they begin with, by their numbers (dgx_ge_vars_open); last, the other blobs keep theirs
            # for scripts of Tcl, version 2: their names after them, each with a NUL
            names = b"".join(n.encode() + b"\0" for n, _ in self.variables) if self.tcl else b""
            self._own_blob("VARIABLES", struct.pack("<IHH", VARS_MAGIC, 2 if self.tcl else 1, len(self.variables))
                           + b"".join(struct.pack("<i", v) for _, v in self.variables) + names)
        if self.tcl:
            # the scripts of all the kinds of Tcl, one module, compiled now that every name has its number
            self.tcl.compile(self, final=True, lines=lines_path)
            names = self.tcl.param_names(self)
            if names:
                self._own_blob("PARAM_NAMES", names)
            self._own_blob("SCRIPTS", self.tcl.module.bytes)
            self.warnings += self.tcl.module.warnings
            if lines_path:
                files.append((lines_path, self.tcl.module.lines))
        blob = self.build()
        files.append((pack_path, blob))
        if header_path:
            files.append((header_path, self.header(self.prefix)))
        write_files(files)
        self._palette_warnings()
        for w in self.warnings:
            print("warning:", w, file=sys.stderr)
        return len(blob)
