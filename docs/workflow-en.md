# From data to a board: how a game of DGX-GE is made

[По-русски](workflow-ru.md)

A game of DGX-GE is two things: data and a little C. The data are pictures
with their colors, animation scripts, scenes, dialogs and the game's numbers;
the C is what the data cannot say. The engine does not care where the data
come from. I made a sprite editor for it,
[dgx-ge-editor](https://github.com/jef-sure/dgx-ge-editor), but the engine knows nothing of that editor. It reads one file, the
pack, and the game's C reads one header of numbers beside it, and both are
made by one program, the packer `tools/dgx_ge_pack.py`. Whatever makes the
data, my editor or another one, a Python script, a generator of levels, a
converter from some other format, comes in through that one door.

This document follows a game from the engine's side, from data lying in files
to a firmware running on a board. It says what a game is made of, the three
ways data get into the packer, what comes out of it and why, how a build makes
the pack again by itself, what a game's C does with the pack, how the firmware
and the computer build are put together, what a day of work looks like, and
what goes wrong at each step. It does not go through the engine's parts one by
one: that is the overview, [overview-en.md](overview-en.md). How scripts are
written is in [animation-en.md](animation-en.md), the build for the computer
in [host-en.md](host-en.md), and the smallest whole game is the example
[hello](../examples/hello/README.md).

The way described here was checked by following it from nothing: two small
games, one with a pack script of its own and one with an editor's document,
were built and run on the computer with nobody at it, and both were built for
the CYD with ESP-IDF 6.0.1. Their scripts and dialogs were in the languages the
engine had up to 0.8 then; those shown here say the same in Tcl, and the packer made
the packs whose sizes and errors are quoted. The other output quoted below comes from those runs,
made on the engine's own board of the computer before the boards became
jef-sure/boards', and from `examples/hello` on jef-sure/boards 0.0.5, the
same again on 0.1.4 (long paths shortened to `…`). On
jef-sure/boards 0.2.12 with DGX 0.13.3, dgx-ui 0.2.0 and DGX-DI 0.3.0
(ESP-IDF 6.0.1) `examples/hello` was built for the four boards and the
computer, and not run on the boards.

## Contents

1. [The whole picture](#1-the-whole-picture)
2. [The data: three ways in](#2-the-data-three-ways-in)
3. [What comes out](#3-what-comes-out)
4. [The pack made again by the build](#4-the-pack-made-again-by-the-build)
5. [The C side](#5-the-c-side)
6. [Building](#6-building)
7. [The loop of work](#7-the-loop-of-work)
8. [When something goes wrong](#8-when-something-goes-wrong)

---

## 1. The whole picture

### What a game is made of

| Data | What it is | In the pack | Read on the board with |
| --- | --- | --- | --- |
| pictures and sets | PNGs of a palette; a set is pictures that share colors (15 for 4-bit pictures, up to 255 for 8-bit ones), value 0 transparent | a table of sets, a table of pictures, their pixels | `dgx_ge_pack_image`, `dgx_ge_pack_set_colors` (`dgx_ge_pack.h`) |
| origins, masks, points | where a picture stands; its zones for collisions (index 0..15); its named points (a hand) | in the picture's record; tables of masks and points; which masks meet | `dgx_ge_pack_masks`, `dgx_ge_pack_point`, `dgx_ge_pack_meets` |
| scripts of actors | a file `<KIND>.tcl` a kind: its scripts, events, params, rules ([animation-en.md](animation-en.md)) | a blob a kind; the code of all kinds and dialogs in one blob `SCRIPTS` | `dgx_ge_scripts_open` once, then `dgx_ge_kind` |
| tilesets | tiles of pictures with their rules (solid sides, pieces drawn by neighbours, lives of cells) | a blob a set | `dgx_ge_tiles.h` |
| scenes | layers, pictures on them, actors, zones, entries, grids of tiles | a blob `SCENE_<NAME>` a scene | `dgx_ge_layout.h` |
| the scene graph and maps | which scene leads where; a map's rules (a kind); its links (a plate opens a gate) | blobs `<GRAPH>`, `<GRAPH>_<MAP>_LINKS`; the rules are a kind | `dgx_ge_graph.h`, `dgx_ge_links.h` |
| dialogs and translations | a file `<name>.tcl` a dialog ([animation-en.md, 18](animation-en.md#18-dialogs)); `.po` files of the language chosen | a blob a dialog, the strings in one blob `STRINGS` | `dgx_ge_dialog.h`, `dgx_ge_talk_view.h` |
| styles, fonts | how a dialog looks; which fonts the game needs | a blob `STYLES`; the font requests in a file beside the pack | `dgx_ge_talk_view.h`; DGX's `&dgx_font_<name>` |
| the game's numbers | constants, variables, timers, sounds, shows, chases, crops, crowds, text fields | blobs `GAME`, `VARIABLES`, `TIMERS`, `SOUNDS`, `CHASE`, one a show, one a crowd; crops are pictures | `dgx_ge_game.h`, `dgx_ge_timers.h`, `fm_synth_mixer.h` (of fm-synthesizer), `dgx_ge_show.h`, `dgx_ge_chase.h`, `dgx_ge_crowd.h` |
| raw blobs | bytes only the game makes sense of | a blob | `dgx_ge_pack_blob` |

The code of a game is C, and the engine's rule is to keep it small: as much as
possible as data, as little special C as possible. What typically stays C:

- the board and the frame: which display, how large the frame is shown
  (`boards.h` of jef-sure/boards, `dgx_ge_frame_fit`);
- the loop and the clock: read the input, move the actors on to now, draw;
- what the input means: buttons and touches made events of actors;
- the answers to what scripts say (`say`): play a sound, count a signal,
  put a shot into the world, take an actor away;
- what is the game's own idea and cannot be said as data: where an enemy
  aims, when a row of a puzzle is full, what the hero's next cell holds;
- where saves are kept (NVS, a file).

What should not stay C: anything a script, a timer, a link, a tile's rules or a
dialog can say. A door that opens when a plate is trodden on is a link and a
life of a cell, not an `if` in the game; "an hour to finish" is a timer, not a
counter of frames; the lives of the hero are a param of a script. Such data
are checked by the packer before the game runs, and the C that would do the
same is checked by nobody until it misbehaves.

### The way of the data

```
  ON THE COMPUTER                                               ON THE BOARD

  PNGs, .tcl, .po ────────┐
  an editor's document ───┼─► the packer (Pack) ─► mygame.pack ──────► the firmware ─► flash, read in place
  numbers of a script ────┘   tools/dgx_ge_pack.py  mygame_pack.h ───► the game's C: numbers by name
                                                    mygame.fonts ────► DGX makes the fonts for the board
                                                    mygame.letters      (the letters the fonts must have)
                                                    mygame.pot ──────► translators ─► po/<lang>.po ─► the packer
                                                    mygame.sounds ───► (optional) the samples, apart

  the firmware: idf.py build flash                    (ESP-IDF, a board of jef-sure/boards)
  the computer: idf.py --preset host_cyd_s028r build   (its board host_cyd_s028r: the same main.c in a window of DGX)
```

The pack and the header always come together and always from the packer. The
rest of this document is about the arrows.

---

## 2. The data: three ways in

The packer is a Python class, `Pack`, in `tools/dgx_ge_pack.py`. Every kind of
data has its `add_…` method, and `write` makes the pack and its header. There
are three ways to feed it, and they mix freely.

### 2.1. A script of your own

The plainest way: a short Python script of the game finds its files and calls
the packer. For a made-up `mygame`:

```
mygame/
  art/hero_stand.png, art/hero_step.png, art/ground.png    PNGs of a palette
  scripts/HERO.tcl                                         the hero's scripts
  tools/mygame_pack.py                                     the pack script
  main/main.c                                              the game
  main/assets/                                             what the pack script writes
```

`tools/mygame_pack.py`:

```python
"""
The pack of mygame: main/assets/mygame.pack and mygame_pack.h from art/ and scripts/.
python3 tools/mygame_pack.py [<engine>]   (the engine: managed_components/jef-sure__dgx-ge unless given)
"""
import math
import os
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
engine = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "managed_components", "jef-sure__dgx-ge")
sys.path.insert(0, os.path.join(engine, "tools"))
from dgx_ge_pack import Pack  # noqa: E402

pack = Pack("MYGAME")
pack.add_constants(STEP=3, STRIDE=1)    # names the script writes for numbers, MYGAME_STEP in C too
pack.add_game(walk_edge=12)             # a number the C reads: MYGAME_GAME_WALK_EDGE

hero = pack.add_set("HERO", [(230, 80, 60), (250, 220, 120), (40, 40, 60)])
pack.add_png("HERO_STAND", hero, os.path.join(ROOT, "art", "hero_stand.png"), origin=(4, 9))
pack.add_png("HERO_STEP", hero, os.path.join(ROOT, "art", "hero_step.png"), origin=(4, 9))
land = pack.add_set("LAND", [(70, 160, 60), (0, 0, 0), (90, 60, 40)])
pack.add_png("GROUND", land, os.path.join(ROOT, "art", "ground.png"), origin="top-left")
pack.add_set("UI", [(150, 205, 250)])   # the sky: the paper of the frame

pack.add_kinds([("HERO", os.path.join(ROOT, "scripts", "HERO.tcl"))])

rate = 22050
tick = [int(8000 * math.sin(2 * math.pi * 900 * t / rate) * (1 - t / 600)) for t in range(600)]
pack.add_sound("STEP", samples=tick, rate=rate)

out = os.path.join(ROOT, "main", "assets")
os.makedirs(out, exist_ok=True)
size = pack.write(os.path.join(out, "mygame.pack"), os.path.join(out, "mygame_pack.h"))
print(f"mygame.pack: {size} bytes")
```

`scripts/HERO.tcl`:

<!-- file HERO.tcl -->
```tcl
# The hero: stands, walks while told to, and says each stride to the game.
enum event go halt

oo::class create HERO {
    variable strides
    constructor {} {set strides 0}

    method stand {} {
        frame HERO_STAND 500
    }

    method walk {} {
        frame HERO_STEP 120
        dx $STEP
        frame HERO_STAND 120
        dx $STEP
        incr strides
        signal $STRIDE           ;# a stride made
        sound 0                  ;# the pack's first sound, STEP
        branch
    }
}

on go stand walk now
on halt walk stand branch
```

Run it with the system's `python3` (it needs Pillow), and it prints
`mygame.pack: 3896 bytes`. The packer compiles the scripts with the compiler of
DGX, so it has to know where DGX lies. Under a build of ESP-IDF it is told; by
hand it finds a DGX beside the engine (`managed_components/` has both), or give
it the folder: `DGX_DIR=<dgx> python3 tools/mygame_pack.py`. The compiler itself
is built once, by the computer's C compiler (`cc`), into `~/.cache/dgx-ge/`.

The samples of the sounds and the songs are made by the tools of
[fm-synthesizer](https://github.com/jef-sure/esp32-component-fm-synthesizer),
the component that plays them. It is found the same way: a build of ESP-IDF
sets `FM_SYNTHESIZER_DIR` to the copy the firmware is built with; by hand the
packer looks in the project's `components/`, beside the engine, in
`managed_components/` and for a checkout `esp32-component-fm-synthesizer`
beside that of the engine, or takes the folder it is given:
`FM_SYNTHESIZER_DIR=<fm-synthesizer> python3 tools/mygame_pack.py`. A pack
with no samples and no notes does without it.

The methods, each described in full in its docstring:

| Method | What it adds |
| --- | --- |
| `Pack("MYGAME")` | a pack; the prefix begins every name of the header (capitals, digits, `_`) |
| `add_set(name, colors)`, `add_set(name, palette=…)` | a set of colors, RGB; returns its number. `palette`: instead of colors, a ready palette by name (`nes`, `gameboy`, `pico8` of the engine's `tools/palettes/`, or a document's `palettes`, which go first) or as colors: the set holds those of its colors its pictures take, in the palette's order |
| `add_png(name, set, path, origin=…)` | a picture from a PNG of a palette: its colors found in the set by RGB (a color the set lacks: the nearest, with a warning), or `by_index=True` as they are; in a set of a ready palette every color is brought to the palette's nearest (CIE76) and `write` warns how many were and the farthest; origin `"bottom-left"` (default), `"top-left"` or `(x, y)` |
| `add_image(name, set, w, h, values, bits)` | a picture from values, made by the script itself; in a set of a ready palette they are the numbers of the palette's colors, 1 its first |
| `add_mask`, `name_mask`, `add_meets` | collision masks of a picture, their names, which of them meet |
| `add_point(image, name, x, y, z)` | a named point of a picture (a hand) |
| `add_constants(**names)` | names of numbers the scripts and dialogs write; the C reads them as `<P>_<NAME>` |
| `add_kinds(kinds, bases, commands, later)` | the kinds in Tcl, `[(name, path)]`, all of the pack's in one call or several. `bases`: files of classes they share (`superclass`). `commands`: `.tcmd` files that describe commands of the game's own in C ("Commands of your own", section 5). `later`: names the scripts use and the pack gets only after them, `{"talk": ["HELLO"], "timer": […], "exit": […], "music": […], "kind": […]}`; a kind is named so when the life of a cell lets it appear and it is added after the tiles |
| `add_tileset(name, w, h, tiles, slots)` | a set of tiles and their rules |
| `add_links`, `add_graph(Graph)` | a map's links; a graph of scenes (`tools/dgx_ge_graph.py`) |
| `add_game(**numbers)` | the game's constants, read in C by place |
| `add_variable(name, value)` | a variable of the game and the value it begins with: `$::game(<name>)` in scripts, `{game_var.<name>}` in a line of a dialog, `<P>_GAME_VAR_<NAME>` in C; before the scripts and dialogs that name it |
| `add_who(*names)` | the names scripts send events to, `send strike -to knight`; the C has their numbers, `<P>_WHO_<NAME>`, `<P>_WHO_COUNT`; before the kinds that write them ([animation-en.md, 13](animation-en.md#13-what-the-game-hears)) |
| `add_timer(name, once=/every=/until=…)` | a timer of the game |
| `add_sound(name, wav= or samples=, rate=…)` | a sound by name and number; with no samples, a name only |
| `add_music(name, text, path, synth=None)` | a music by notes, its text in MML (overview-en.md, 2.16), by name and number (`<P>_MUSIC_<NAME>`); with no text, a name only. `synth`: its synthesizer (`chip`, `nes`, `fm`) unless the text says its own (`#synth`); not given, the project's |
| `set_music_synth(synth)` | the project's synthesizer of music, `fm` unless said (a document's `synth`) |
| `add_music_set(name, text, path)` | a set of instruments of the project (`#synth` and instruments only), which a song takes by `#set <name>`; before a ready set of fm-synthesizer (`msx-music`, `chip`) of the same name |
| `add_show`, `add_crowd`, `add_chase`, `add_crop` | a cut scene, a crowd, how a kind chases, a part of a picture as a picture |
| `translate(po)`, `add_dialogs(paths, bases, commands, later)` | the language of the pack; the dialogs, a file each, the others as in `add_kinds` |
| `add_style(name, **fields)`, `add_font(name, …)`, `add_field(name, size)` | how dialogs look; a font the game needs; a text field a dialog edits |
| `add_blob(name, bytes)` | bytes of the game's own |
| `add_sprites(json)` | everything an editor's document holds (2.2) |
| `write(pack, header, sounds_path=None, lines_path=None)` | the pack and its header, both or neither. `lines_path`: the tables of lines of the scripts into a file of their own and not into the pack ([animation-en.md, 19](animation-en.md#19-when-something-is-wrong)) |
| `write_fonts`, `write_letters`, `write_pot` | the font requests, the letters printed, the template for translators (section 3) |

The order matters only where one thing names another, and then the packer says
so: sets before their pictures; pictures and `add_constants` before the scripts
that name them; a kind before the dialogs, tiles (a life), graphs (a map's rules),
shows, crowds and chases that name it; `translate` and `add_field` before the
dialogs; the data blob of a map before its graph. A script's `sound 0` is a
number, the order of `add_sound`, so a sound added first is sound 0.

### 2.2. A document of an editor

The second way: a tool writes one JSON document, and the packer reads all of
it with one call, `Pack.add_sprites(<document>)`. The format is named
`dgx-ge-sprites` (version 1). My sprite editor,
[dgx-ge-editor](https://github.com/jef-sure/dgx-ge-editor), writes it, and any other editor or generator may write
it too. The smallest game made so is `examples/hello`: its `game_data/` is
the folder the editor keeps, its `tools/pack.py` the whole packer. The format is described in full beside that editor,
[sprite-format.md](https://github.com/jef-sure/dgx-ge-editor/blob/main/sprite-format.md); what the engine goes by is
the packer itself (`add_sprites` and the methods it calls, with their
docstrings) and the engine's tests, which write such documents and check what
the packer makes of them: `test/host/test_sprites.py` (sets, frames, masks,
points, tiles, styles, dialogs and a translation) and `test/host/test_scenes.py`
(scenes, the graph, maps, links and the game's numbers).

The document lies in a folder with what it refers to:

```
mygame/game_data/
  mygame.json              the document
  HERO/stand.png           the pictures of a set, in a folder of the set's name (or beside the document)
  HERO/step.png
  LAND/ground.png
  HERO.tcl                 the scripts of the set HERO (a kind), by the set's name
  scripts/                 what several kinds share: classes for superclass, each in a .tcl
  LEVEL.tcl                the rules of a map (a kind), by the name the map gives them
  dialogs/hello.tcl        the dialogs, every .tcl of this folder
  po/ru.po                 the translation, when the pack's language is ru
  sounds/step.wav          the samples of a sound the document names, by its name
  music/theme.mml          the notes of a music the document names (its music)
  music/sets/bells.mml     a set of instruments the songs may take (#set bells)
```

A small document of a whole scene:

```json
{
  "format": "dgx-ge-sprites", "formatVersion": 1, "name": "mygame",
  "masks": [],
  "constants": {"STEP": 3, "STRIDE": 1},
  "game": [{"name": "walk_edge", "value": 12}],
  "screen": {"width": 320, "height": 200},
  "sets": [
    {"name": "HERO", "frames": [
      {"image": "stand.png", "width": 8, "height": 10, "origin": {"x": 4, "y": 9}},
      {"image": "step.png", "width": 8, "height": 10, "origin": {"x": 4, "y": 9}}]},
    {"name": "LAND", "frames": [
      {"image": "ground.png", "width": 320, "height": 16, "origin": {"x": 0, "y": 0}}]}
  ],
  "palettes": [{"name": "UI", "colors": [[150, 205, 250]]}],
  "styles": [{"name": "talk", "font": "text", "place": [8, 6, -16, 30],
              "colors": {"fill": [24, 16, 8], "border": [200, 160, 80], "text": [255, 240, 200]}}],
  "scenes": [
    {"name": "room", "width": 320, "height": 200, "layers": [
      {"name": "back", "objects": [
        {"type": "picture", "name": "ground", "set": "LAND", "image": "ground.png", "x": 0, "y": 184}]},
      {"name": "actors", "objects": [
        {"type": "actor", "name": "hero", "set": "HERO", "script": "stand", "x": 40, "y": 183},
        {"type": "zone", "name": "goal", "kind": "exit", "x": 280, "y": 150, "width": 30, "height": 34}]}
    ]}
  ]
}
```

And its dialog, `dialogs/hello.tcl`:

<!-- file dialogs/hello.tcl -->
```tcl
enum role game hero

oo::class create hello {
    method start {} {
        style talk
        say hero "Hello! I am going for a walk."
    }
}

cast hero HERO -name "Hero"
```

The format in outline, key by key:

| Key | What the packer makes of it |
| --- | --- |
| `format`, `formatVersion` | `"dgx-ge-sprites"`, 1; anything else is refused |
| `masks`, `meets` | the names of mask indices (`<PREFIX>_MASK_<NAME>`); which masks meet, as `add_meets` text |
| `constants` | `add_constants`: names of numbers for the scripts and dialogs, and `<PREFIX>_<NAME>` for the C |
| `variables` | `[{"name", "value"}]`, numbered in this order: `add_variable` each, before the dialogs and scripts of the document |
| `who` | `["knight", "level"]`: `add_who`, the names for `send … -to` |
| `sets` | a set of colors each, or of a ready palette when it says `palette` (`"nes"`, `"gameboy"`, `"pico8"`, or the name of one of the document's `palettes`); its `frames` pictures `<SET>_<FILE>` (or a frame's `packName`) with `origin`, drawn `masks` (rows of hex), `points`; `defaultMask`: a mask made of a picture's own pixels where none is drawn |
| `palettes` | sets of colors with no pictures, named as sets; a set's `palette` may name one |
| `tilesets` | `add_tileset`: tiles and their pieces, which name pictures by set and file; a piece's `layer` becomes a slot |
| `styles` | `add_style`, in the editor's key names (`scrollMs`, `letterMs`, `colors.fill`, …) |
| `game`, `timers`, `sounds`, `crops`, `shows`, `chases` | `add_game`, `add_timer`, `add_sound` (a name, its samples from `sounds/<name>.wav` beside the document if there is one), `add_crop`, `add_show`, `add_chase` |
| `music` | the names of the musics: `add_music` with the text of `music/<name>.mml` beside the document, a name only when there is no such file; a song's `#set <name>` takes the set `music/sets/<name>.mml` beside the document, or a ready one of fm-synthesizer |
| `synth` | the project's synthesizer of music: `"fm"` (unless said), `"chip"` or `"nes"` (`set_music_synth`); a song may say its own (`#synth`) |
| `screen` | `<PREFIX>_SCREEN_WIDTH`, `_HEIGHT` |
| `scenes` | a blob `SCENE_<NAME>` each: its paper (`background`, `"#rrggbb"`; none when not given), its music (`music`: a music's name, or `"stop"` for silence; none: what plays goes on; `musicFade`, ms, 500 when not given), layers, objects of type `picture`, `actor` (each with `flip` and `rotation`), `zone`, `entry`, grids of tiles; exits, links, a map |
| `graph`, `maps` | the graph of scenes and its maps (`add_graph`), a map's rules, a kind whose scripts are `<rules>.tcl` beside the document; an exit of a scene or of a map with `"newGame": true` begins the whole game from its start |

Keys the packer does not know are left alone, so an editor may keep its own
there. A few rules a writer of such documents should know:

- **Colors are taken by index.** A frame's PNG values are the set's values as
  they are, its palette gives their colors, and the frames of one set must
  agree: a value that is red in one PNG and green in another is refused. Value
  0 is transparent. A set whose pictures use no value above 15 is 4-bit, else
  8-bit. A set of a ready palette (`palette`) is the other way: there the
  colors count, not the values. Every color a frame uses is brought to the
  nearest of the palette, the frames need not agree on their values, and the
  set holds the palette's colors they took, in the palette's order (its color
  numbers, which a tile's piece may name, are those). The packer warns once
  for the set how many colors of its frames were not the palette's and the
  farthest, by picture.
- **Names.** A picture is `<SET>_<FILE>` in capitals (`HERO/stand.png` is
  `HERO_STAND`, `MYGAME_IMG_HERO_STAND` in the header), the name the scripts use
  too. Scene objects are named in the header by scene and kind:
  `MYGAME_SCENE_ROOM_ACTOR_HERO`.
- **Scripts.** A set with a `<SET>.tcl` beside the document is a kind. All of them are
  added together, so they know each other whatever their order. A file `.anim` or
  `.dlg`, of the languages the engine had up to 0.8, stops the packer, which names the
  command that translates it.
- **Facing.** A scene's `picture` and `actor`, and a show's pictures and
  actors, say how they lie: `"flip": true` mirrored (an actor faces left),
  `"rotation"` then turned clockwise, 0, 90, 180 or 270 degrees (any whole
  multiple of 90, -90 being 270; none: 0). Any other rotation is refused. A
  crowd's group (`add_crowd`) takes a `"rotation"` too, or `"any"` for one of
  the four by the crowd's dice.
- **The language.** `pack.language = "ru"` before `add_sprites` makes it read
  `po/ru.po` before the dialogs; with no language the dialogs keep their
  msgids.

### 2.3. Both: a document and a script

An editor does not hold everything. `add_sprites` takes no font requests, no
text fields, no crowds and no blobs of the game's own, and of the sounds' samples
only those whose files lie in `sounds/` beside the document. The third way is a
script that reads the document first and adds what the document lacks. That is what a
game made in an editor normally has, `tools/pack.py`:

```python
"""
The pack of mygame from game_data/ (a document of the editor, its pictures, <SET>.tcl, dialogs/, po/) and what the
document has not: the samples of the sounds, the fonts' requests. python3 tools/pack.py <engine> [<language>]
"""
import math
import os
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
sys.path.insert(0, os.path.join(sys.argv[1], "tools"))
from dgx_ge_pack import Pack  # noqa: E402

pack = Pack("MYGAME")
pack.language = sys.argv[2] if len(sys.argv) > 2 else None   # po/<language>.po beside the document
pack.add_sprites(os.path.join(ROOT, "game_data", "mygame.json"))

# what the document has not
rate = 22050
pack.add_sound("STEP", samples=[int(8000 * math.sin(2 * math.pi * 900 * t / rate) * (1 - t / 600)) for t in range(600)], rate=rate)
pack.add_font("text", points=8, mono=True)                   # the font the style "talk" names

out = os.path.join(ROOT, "main", "assets")
os.makedirs(out, exist_ok=True)
pack.write_letters(os.path.join(out, "mygame.letters"))
pack.write_fonts(os.path.join(out, "mygame.fonts"), os.path.join(out, "mygame.letters"))
pack.write_pot(os.path.join(out, "mygame.pot"))
size = pack.write(os.path.join(out, "mygame.pack"), os.path.join(out, "mygame_pack.h"))
print(f"mygame.pack: {size} bytes")
```

A sound the document names (its `sounds`) takes its samples from
`sounds/<name>.wav` beside the document when that file is there, read as
`add_sound(name, wav=…)` reads it with nothing more: mono, IMA ADPCM, played
once, at the loudness of the recording. A sound with no such file is only a
name, and the script may give it samples: a later `add_sound` of the same
name gives them to it, at the number the document gave it, so `sound 0` of a
script still means the same sound. A sound whose file was taken from
`sounds/` is refused a later `add_sound` (`ValueError: sound STEP: its samples
are taken from …/sounds/STEP.wav beside the document already`): two sources
for one sound would leave it unclear which one plays. A sound that has to go
round or be quieter keeps its file elsewhere and is given by the script with
those options. A sound that already has samples is refused a second time
too (`ValueError: sound STEP twice`).

### 2.4. Why not write the pack directly

It can be done. The pack is a plain binary file, and each part of it is
versioned and laid out in a header of the engine: the pack in
`include/dgx_ge_pack.h`, an animation in `dgx_ge_anim.h`, a tileset in
`dgx_ge_tiles.h`, a scene in `dgx_ge_layout.h`, and so on. The engine opens
a part only when its magic and version are its own. A tool that writes
these bytes itself loses everything the packer checks, though: that every name
a script, a dialog, a scene or a tile gives exists, that the frames of a set
agree on their colors, that the rules of a script do not contradict each
other, that the header names no two things alike, that the params an actor
needs fit the build. And when the engine changes a format, the packer changes
with it in the same release, while a writer of its own falls behind. So my
advice is to keep the packer as the one door: generate files the packer reads
(PNGs, `.tcl` texts, a document) or call its API from a script,
and let it write the bytes.

### 2.5. What the packer refuses

The packer stops at the first thing it cannot make sense of, and writes
nothing then (`write` puts the pack and the header in place together, or
neither). Its errors name the file and the line where there is one. Some, from
the checks of this text:

```text
ValueError: HERO.tcl:13: bad image "HERO_STEPP": must be HERO_STAND, HERO_STEP, LAND_GROUND, or none
ValueError: HERO.tcl:26: walk on halt is given otherwise at HERO.tcl:25
ValueError: dialogs/hello.tcl:10: bad kind "HEROO": must be HERO, HELLO, any, or cell
ValueError: …/game_data/mygame.json: no picture step.png of set HERO
ValueError: dialogs/hello.tcl:6: hello: '{n} Привет! Я иду гулять.' shows {n}, a number the line 'Hello! I am going for a walk.' has not
```

The first is a typo in a picture's name; the second, two rules that give one
script two answers to one event; the third, a dialog's role played by a kind
that does not exist; the fourth, a frame whose file is missing; the fifth, a
translation that shows a `{name}` its line does not have. Others: a
picture whose value has no color in its set, the frames of a set that disagree
on a color, two names that make the same name of the header (`stand-1` and
`stand_1`), a blob named like one the packer makes itself (`STRINGS`, `GAME`,
`TIMERS`, `STYLES`, `CHASE`, `SOUNDS`, `VARIABLES`, `SCRIPTS`), a constant whose header name is
another thing's or whose value is not a whole number, a variable named like a
constant, a number of the game or a question, a variable of the game never declared, a
sound given samples twice, a timer read and never described.
Every one of them would otherwise be a game misbehaving on a board; here it is
a line to fix before anything is built.

One mistake of a script gets through: a `$name` misspelt is found when the
script comes to it. The game's log names the line
([animation-en.md, 19](animation-en.md#19-when-something-is-wrong)).

What is only likely to be a mistake is a warning, printed by `write`, and the
pack is made anyway: a color of a PNG that its set does not have, taken as the
nearest one; the colors of a set of a ready palette its pictures were not
drawn in, once for the set, with how many there were and the farthest
(`set SHIP: 3 colors of its pictures not in palette nes, each taken as the
nearest; the farthest (200, 0, 0) of …/one.png as (163, 24, 0), distance
16.7 (CIE76)`). A distance under 5 is hard to see; one of 20 and more is
another color, which the artist should draw again in a color of the palette.

---

## 3. What comes out

| File | What it is | Who reads it |
| --- | --- | --- |
| `mygame.pack` | the pack: a table of sets, pictures, blobs, masks, points, which masks meet, then the data; its header has two fingerprints, of what the pack holds and of its names ("The fingerprints", below) | the firmware, embedded whole (`dgx_ge_embed_pack`), or a partition of its own (section 6) |
| `mygame_pack.h` | the numbers of everything in the pack, by name | the game's C; the build (`dgx_ge_params_of_pack`) |
| `mygame.fonts` | the game's fonts as requests of DGX's fonts (`write_fonts`) | DGX, which makes the fonts at build time (`dgx_ge_fonts`) |
| `mygame.letters` | the letters the pack can print in its language (`write_letters`) | the font requests: a font made has these letters and no more |
| `mygame.typed` | what can be typed into the game's text fields (written by `write_fonts` when a font is `typed`) | the request of that font |
| `mygame.pot` | every line of the dialogs in its context, untranslated (`write_pot`) | translators: it becomes `po/<language>.po` |
| `mygame.sounds` | the samples of the sounds, when `write` is given a third path | a board that plays them embeds it; one without sound leaves it out of its flash |

**The pack lies in flash and is read in place.** A board has hundreds of
kilobytes of RAM and megabytes of flash, so nothing of the pack is copied:
`dgx_ge_pack_open` checks its header and keeps a pointer, a picture is a
pointer to its pixels, a blob a pointer and a size, and the scripts run where
they lie. The pack of `mygame` with the scene, a dialog and a sound is 4528 bytes.

**The fingerprints.** The packer writes two numbers into the pack.

- `dgx_ge_pack_id` is of what the pack holds, a CRC-32 (which bytes it counts is
  in `include/dgx_ge_pack.h`). A saved game is tied to it: a save
  made with one pack is refused by a game with another, so a changed picture or
  script makes old saves unreadable, rightly, since their numbers may mean other
  things now. The same data packed again give the same number, by a newer packer
  too, as long as the content comes out the same.
- `dgx_ge_pack_names` is of the names and numbers in the header, `<P>_PACK_NAMES`
  there. A picture painted anew leaves it as it was; a new picture, script or
  number changes it. It tells whether a pack and a program are of one build,
  which matters when they are flashed apart (section 6, "The pack in a partition
  of its own").

**The header names everything by number.** The C never writes a number of the
pack; it writes the name, and a name changed in the data is a compile error in
the code, not a wrong picture on the board. The header of the document of 2.2
begins so:

```c
/* Made by dgx_ge_pack.py: the numbers of mygame.pack. Do not edit. */
#pragma once
#define MYGAME_PACK_NAMES 0xb05167d8u

#define MYGAME_SET_HERO 0
#define MYGAME_SET_LAND 1
#define MYGAME_SET_UI 2
#define MYGAME_SET_COUNT 3

#define MYGAME_IMG_HERO_STAND 0
#define MYGAME_IMG_HERO_STEP 1
#define MYGAME_IMG_LAND_GROUND 2
#define MYGAME_IMG_COUNT 3

#define MYGAME_BLOB_HERO 0
#define MYGAME_BLOB_HELLO 1
#define MYGAME_BLOB_SCENE_ROOM 2
#define MYGAME_BLOB_STRINGS 3
#define MYGAME_BLOB_GAME 4
#define MYGAME_BLOB_STYLES 5
#define MYGAME_BLOB_SOUNDS 6
#define MYGAME_BLOB_SCRIPTS 7
#define MYGAME_BLOB_COUNT 8
```

(`MYGAME_PACK_NAMES` is the fingerprint of the names, above. After
`MYGAME_SET_COUNT` the header also gives `MYGAME_SET_COLOR_COUNT`:
the bytes for the maps of all the sets; section 5.)

The kinds of names:

| Name | What |
| --- | --- |
| `<P>_SET_<NAME>`, `<P>_IMG_<NAME>`, `<P>_BLOB_<NAME>`, each with `_COUNT` | sets, pictures, blobs (a kind's script, a dialog, a scene, a tileset are blobs) |
| `<P>_SET_COLOR_COUNT` | the bytes for the maps of all the sets (`dgx_ge_frame_pack_colors`): their colors together and room for one whole map, which drawing reads: 15, or 255 with a picture of 8 bits in the pack |
| `<P>_<KIND>_SCRIPT_<s>`, `_EVENT_<e>`, `_PARAM_<p>`, `_GAME_<q>` | a kind's scripts, events, params, questions to the game |
| `<P>_EVENT_<e>` | the pack's events, one number for every kind |
| `<P>_GAME_<NAME>`, `<P>_TIMER_<NAME>`, `<P>_SOUND_<NAME>` | the game's constants, timers, sounds |
| `<P>_GAME_VAR_<NAME>`, `<P>_GAME_VAR_COUNT` | the game's variables: their numbers in its store (`dgx_ge_vars_t`), how many |
| `<P>_<NAME>` | the names of numbers the scripts write (`add_constants`, a document's `constants`), with the number itself |
| `<P>_MASK_<NAME>`, `<P>_POINT_<NAME>` | masks and points |
| `<P>_<TILESET>_TILE_<t>`, `_SLOT_<s>` | tiles (from 1; 0 is empty) and slots |
| `<P>_<GRAPH>_EXIT_`, `_ENTRY_`, `_MAP_` | names of the scene graph |
| `<P>_SCENE_<SCENE>_ACTOR_<n>`, `_ZONE_`, `_ENTRY_`, `_GRID_`, `_PICTURE_`, `_LAYER_`; `<P>_ZONE_<WORD>` | objects of a scene from a document, the kinds of zones |
| `<P>_STYLE_<s>`, `<P>_FONT_<f>`, `<P>_FONTS(X)`, `<P>_FONT_COUNT` | styles, fonts, the table of fonts by name |
| `<P>_<DIALOG>_ROLE_<r>`, `<P>_FIELD_<NAME>` (`_SIZE`) | roles of a dialog, text fields |
| `<P>_SCREEN_WIDTH`, `_HEIGHT` | the screen the document was laid for |

**The params an actor keeps** are the one number the build itself takes from
the header. Every actor has room for `DGX_GE_ANIM_PARAMS` params (4 unless
the build says otherwise, 8 bytes each), and a kind that declares more does not
open. So the header says how many the pack needs, and stops a build that keeps
fewer:

```c
#define MYGAME_ANIM_PARAMS 2
#include "dgx_ge_anim.h"
#if DGX_GE_ANIM_PARAMS < MYGAME_ANIM_PARAMS
#error "the actors of this pack keep 2 params, the build fewer (DGX_GE_ANIM_PARAMS): dgx_ge_params_of_pack(<this header>) in the game's main/CMakeLists.txt"
#endif
```

`dgx_ge_params_of_pack(assets/mygame_pack.h)` in `main/CMakeLists.txt` hands
the number to the whole build, the engine included, for a board and for the
computer alike. Every actor then costs as much as the pack needs and no more.

Of the scripts the header says two things more, and the same call hands them
on: how many local names a script keeps, 5 bytes each in every actor
(`MYGAME_ACTOR_CELLS`), and which commands the scripts call
(`MYGAME_TCL_COMMANDS`). The firmware gets those commands and no others.

**The fonts, the letters and the translation** come from the dialogs. For the
document of 2.2 with its Russian `.po`:

```text
$ cat main/assets/mygame.fonts
# The fonts of the game, as requests of DGX's fonts: made by dgx_ge_pack.py (Pack.add_font), not to be edited.
need text
size 8pt
mono 1
text mygame.letters
$ cat main/assets/mygame.letters
 !.ГПЯвгдеийлортуья
```

---

## 4. The pack made again by the build

The pack has to follow its data without anyone remembering to run the pack
script. In projects made this way the build runs it itself, the same for a
board and for the computer (the computer, the board `host_<board>`, is a
build of ESP-IDF too).

`main/CMakeLists.txt` runs the pack script while the build
is configured (`execute_process`) and lists the data among the files whose
change configures it again (`CMAKE_CONFIGURE_DEPENDS`). After a change of the
data, `idf.py build` configures again, which makes the pack, and the
firmware embeds the new one:

```cmake
# the pack made as the build is configured; a change of its sources configures it again
# (engine: where the engine is, idf_build_get_property(engine MYGAME_ENGINE), section 6)
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
    set(game ${CMAKE_CURRENT_LIST_DIR}/..)
    find_program(GAME_PYTHON NAMES python3 PATHS /usr/bin /usr/local/bin NO_DEFAULT_PATH)
    if(NOT GAME_PYTHON)
        find_program(GAME_PYTHON NAMES python3 python REQUIRED)
    endif()
    file(GLOB inputs ${game}/tools/mygame_pack.py ${game}/scripts/*.tcl ${game}/art/*.png)
    execute_process(COMMAND ${GAME_PYTHON} ${game}/tools/mygame_pack.py ${engine} RESULT_VARIABLE packed)
    if(NOT packed EQUAL 0)
        message(FATAL_ERROR "the pack could not be made (tools/mygame_pack.py, see above)")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${inputs})
endif()
```

For a document, the inputs are its folder: `file(GLOB_RECURSE inputs
${game}/game_data/*)`. Three details matter:

- **The system's `python3`, not ESP-IDF's.** In an ESP-IDF shell, `python3`
  is ESP-IDF's own, which has no Pillow (`ModuleNotFoundError: No module
  named 'PIL'`). The `find_program` above looks in the system's directories
  first.
- **Not in the early expansion.** ESP-IDF reads every `CMakeLists.txt` of the
  components twice, once early only to learn what they require. The pack is
  made in the real pass alone.
- **New files.** The list is taken when the build is configured: a change of a
  file in it reconfigures, a file added to the folder becomes known at the
  next configure (`idf.py reconfigure`). In practice an added picture comes
  with a changed script or document, which reconfigures anyway.

A build may make the pack by a command of its own (`add_custom_command`)
rather than as it is configured. `DGX_DIR` and `FM_SYNTHESIZER_DIR` are set
only for what runs while the build is configured; a command run later has
neither, and its packer finds DGX and fm-synthesizer only where it looks by
itself (2.1). Hand them on, and it takes those of the build wherever they are:

```cmake
COMMAND ${CMAKE_COMMAND} -E env DGX_DIR=$ENV{DGX_DIR} FM_SYNTHESIZER_DIR=$ENV{FM_SYNTHESIZER_DIR}
        ${GAME_PYTHON} ${game}/tools/mygame_pack.py ${engine}
```

After one changed line of `HERO.tcl`, `idf.py build` shows:

```text
[0/1] Re-running CMake...
mygame.pack: 4528 bytes
…
[7/13] Building C object esp-idf/main/CMakeFiles/__idf_main.dir/main.c.obj
```

`examples/hello/main/CMakeLists.txt` does the same with its `tools/pack.py`
over `game_data/`.

---

## 5. The C side

A game is an ESP-IDF program whose `app_main` sets the board up, opens the
pack and runs a loop. The same `main.c` builds for every board and for the
computer, because it talks to the hardware only through `boards.h` of
jef-sure/boards, and asks for the parts by kind. Its parts, in the order they run, with the names of
the engine (the whole of the loop and its reasons are in
[overview-en.md, 2.18](overview-en.md#218-the-whole-game-loop)):

1. **The board**: `board_display_init(&display)` and
   `board_dgx_screen(&display)` give a DGX screen in landscape, its size in
   millimetres in `display.mm_w`, `mm_h`. `board_touch_start` (where
   `CONFIG_BOARD_TOUCH` says the board has one), `board_sound_init` and
   `board_button` say what else the board has; a part it has not answers
   `false`. What the game does over them is the engine's: the touch, the
   pad and the keyboard on the display (`dgx_ge_di_start`, `dgx_ge_pad_*`,
   `dgx_ge_keyboard_*`); the sound is that of fm-synthesizer (`fm_synth_output_open`)
   ([overview-en.md, 2.17](overview-en.md#217-the-board)).
2. **The pack**: the build embeds it (`dgx_ge_embed_pack`), and the game takes
   its bytes by the symbols of the file's name, `_binary_mygame_pack_start` and
   `_end`, then `dgx_ge_pack_open`.
3. **The frame**: `dgx_ge_frame_fit(lcd, 320, 200, 0, band)` makes it at
   the game's own size (320x200 points), as large as the display shows it
   whole, in the middle of the display, sent in bands of `band` bytes (128 KB
   to a panel of MIPI-DSI, 0, a strip, to a panel on a bus). The
   colors of all the sets go into the frame at once
   (`dgx_ge_frame_pack_colors`), which gives each set a map of its values to
   the frame's indices, `map_of[set]`.
4. **The scene**: `dgx_ge_scene_create(frame, layers, set, actors)`; its set
   (what does not move) given once, by hand (`dgx_ge_scene_add`) or as a
   document laid it (`dgx_ge_layout_open`, `dgx_ge_layout_scene`).
5. **Scripts, kinds and actors**: the scripts of the pack are opened by one call,
   `dgx_ge_scripts_open`, and given to the kinds ("The scripts", below). A kind is
   the blob of its name: `dgx_ge_kind` gives it, opened once. A game of one actor may do without the store of kinds:
   `dgx_ge_scripts_kind(&scripts, &anim, MYGAME_BLOB_HERO)`.
   `dgx_ge_actor_start(&hero, anim, MYGAME_HERO_SCRIPT_STAND, x, y, now)`, or
   `dgx_ge_layout_actor_start(&room, MYGAME_SCENE_ROOM_ACTOR_HERO, &hero, &kinds,
   now)` for an actor the document placed.
6. **The loop**: the input (`dgx_ge_input_update(&input, dgx_ge_pad_buttons())`),
   then every actor moved on to now (`dgx_ge_actor_advance`), then the
   decisions, sent as events (`dgx_ge_actor_event`), then the frame's actors
   (`dgx_ge_scene_actors_begin`, `dgx_ge_scene_show_actor`) and
   `dgx_ge_scene_render`, which draws what changed and sends it. At the end
   `dgx_ge_pace`: the rest of the step waited, and at least one tick given up
   (on a board other tasks need it, and on the computer that is where the
   window is shown and the input read).
7. **`say`**: what scripts tell the game as their steps are made comes to one
   function of the game, `say(actor, what, value, at_ms, ctx)`: a sound
   (`DGX_GE_ANIM_SOUND`), a signal (`DGX_GE_ANIM_SIGNAL`), a shot, an actor
   that appears or vanishes, a timer started. The game does what only it can.

The heart of the game of 2.2 (the whole file is about 150 lines). It was built and
run on the computer on 0.8, with stubs in place of the board and no sound; the line
`hello.scripts` has come since. The lines that open the scripts are told of under the
next heading:

```c
#include "assets/mygame_pack.h"
#include "boards.h"
#include "boards_dgx.h"
#include "dgx_fonts.h"
#include "dgx_ge_layout.h"
#include "dgx_ge_pockets.h"
#include "dgx_ge_scripts.h"
#include "dgx_ge_talk_view.h"
/* … the other headers of the engine (dgx_ge_glue.h, dgx_ge_pace.h and dgx_ge_input_di.h among them), those of the sound
   (fm_synth_freertos.h), esp_timer.h */

extern const uint8_t pack_start[] asm("_binary_mygame_pack_start");
extern const uint8_t pack_end[] asm("_binary_mygame_pack_end");

static void say(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    if (what == DGX_GE_ANIM_SOUND) fm_synth_output_play(&sound, value);
    if (what == DGX_GE_ANIM_SIGNAL && value == MYGAME_STRIDE) ++strides;
}

void app_main(void)
{
    board_display_t display;
    if (!board_display_init(&display)) return;
    if (!dgx_ge_pack_open(&pack, pack_start, (size_t)(pack_end - pack_start))) return;
    /* … the frame (dgx_ge_frame_fit on board_dgx_screen(&display)), the scene of 2 layers (the talk is no layer: a tree of dgx-ui over the frame), every set's colors into the
       frame (dgx_ge_frame_pack_colors: map_of[set]); the touch and the pad, the sound (overview-en.md, 2.17) */

    /* the scripts, then the kinds that live by them */
    if (!dgx_ge_scripts_open(&scripts, &pack, MYGAME_BLOB_SCRIPTS, 32 * 1024, NULL)) return; /* the log says why */
    dgx_ge_kinds_init(&kinds, &pack, 8);
    kinds.scripts = &scripts;

    /* the scene as the document lays it: its layers and pictures, its actor started by its name */
    size_t         size;
    const uint8_t *laid = dgx_ge_pack_blob(&pack, MYGAME_BLOB_SCENE_ROOM, &size);
    uint32_t       now  = (uint32_t)(esp_timer_get_time() / 1000);
    dgx_ge_scene_reset(scene, 0);
    if (!laid || !dgx_ge_layout_open(&room, laid, size) || !dgx_ge_layout_scene(&room, scene, &pack, map_of, pictures) ||
        !dgx_ge_layout_actor_start(&room, MYGAME_SCENE_ROOM_ACTOR_HERO, &hero, &kinds, now))
        return;
    dgx_ge_layout_zone(&room, MYGAME_SCENE_ROOM_ZONE_GOAL, &goal, NULL);

    /* the game's numbers by their names */
    const uint8_t *numbers = dgx_ge_pack_blob(&pack, MYGAME_BLOB_GAME, &size);
    const int      edge    = numbers && dgx_ge_game_open(&game, numbers, size) ? dgx_ge_game_value(&game, MYGAME_GAME_WALK_EDGE, 10) : 10;

    /* the dialog: the game's fonts by the names the pack gives them, the styles, the strings, the talk */
    static const dgx_font_t *fonts[MYGAME_FONT_COUNT];
    static bool              made[MYGAME_FONT_COUNT]; /* made for this board's scale: drawn as they are */
#define FONT_OF(N, n) fonts[MYGAME_FONT_##N] = &dgx_font_##n, made[MYGAME_FONT_##N] = DGX_FONT_##N##_MADE && frame->scale16 == DGX_FONTS_SCALE16;
    MYGAME_FONTS(FONT_OF)
#undef FONT_OF
    const uint8_t *styles = dgx_ge_pack_blob(&pack, MYGAME_BLOB_STYLES, &size);
    dgx_ge_talk_view_init(&view, styles, size, frame, fonts, MYGAME_FONT_COUNT);
    dgx_ge_talk_view_fonts(&view, made);
    /* … dgx_ge_strings_open (MYGAME_BLOB_STRINGS), dgx_ge_dialog_open (MYGAME_BLOB_HELLO) */
    hello.scripts = &scripts;
    dgx_ge_actor_t *const cast[1] = {[MYGAME_HELLO_ROLE_HERO] = &hero};
    /* the talk's moment and the world's: one and the same here, nothing stops the world */
    dgx_ge_talk_start(&talk, &hello, &(dgx_ge_cast_t){.roles = cast}, MYGAME_STYLE_TALK, now, now, say, NULL);

    dgx_ge_input_t input = {0};
    for (;;) {
        const int64_t t0 = esp_timer_get_time();
        now              = (uint32_t)(t0 / 1000);
        dgx_ge_input_update(&input, dgx_ge_pad_buttons());
        dgx_ge_talk_view_play(&view, &talk, &strings, now, now);
        dgx_ge_actor_advance(&hero, now, say, NULL);
        const bool on = (input.held & DGX_GE_KEY_RIGHT) && dgx_ge_actor_x(&hero) < FRAME_W - edge;
        dgx_ge_actor_event(&hero, on ? MYGAME_HERO_EVENT_GO : MYGAME_HERO_EVENT_HALT, now, say, NULL);

        dgx_ge_scene_actors_begin(scene);
        static dgx_image_t hero_picture; /* the hero as an item of the frame: its picture, its place, the map of its set */
        dgx_ge_scene_show_actor(scene, &hero, LAYER_ACTORS, &pack, map_of, &hero_picture);
        dgx_ge_talk_view_show(&view, &talk, scene); /* the talk's tree over the frame while it is on */
        dgx_ge_scene_render(scene);
        dgx_ge_pace(t0, 20000); /* a pass every 20 ms at most, a tick given up at least */
    }
}
```

`examples/hello/main/main.c` is the same, written out whole and with every
step explained, with a label, a sound, the pointer and a count kept in NVS.

### The scripts

<!-- same -->
```c
#include "dgx_ge_scripts.h"

static dgx_ge_vars_t    vars;    /* the variables of the game, if the pack has any */
static dgx_ge_scripts_t scripts; /* they stay where they are while the game runs */
static dgx_ge_kinds_t   kinds;

size_t         size;
const uint8_t *blob = dgx_ge_pack_blob(&pack, MYGAME_BLOB_VARIABLES, &size);
dgx_ge_vars_open(&vars, blob, size);
dgx_ge_game_vars = &vars;
if (!dgx_ge_scripts_open(&scripts, &pack, MYGAME_BLOB_SCRIPTS, 48 * 1024, &vars)) return;
dgx_ge_kinds_init(&kinds, &pack, 16);
kinds.scripts = &scripts; /* before the first kind is asked for */
```

- A pack with no variables: `NULL` in place of `&vars`, and the lines about them
  are not there.
- `48 * 1024` is the most of the heap the scripts may take, not what they take at
  once; 0 is no limit. The scripts of `hello` take about 6 KB, counted on the
  computer.
- When it answers `false`, the log says why, in a line that begins with
  `scripts:`.
- `kinds.scripts` is set before anything asks for a kind. A kind that could not be
  opened is remembered as such and not tried again.
- A dialog is given the same scripts once it is open, `hello.scripts = &scripts`.

**Commands of your own.** A script can call C of the game: the command is
described in a file `.tcmd`, as those of the engine are in `src/tcl/`, and the
packer is given the file (`add_kinds(…, commands=[…])`, `add_sprites(…,
commands=[…])`). Such a game sets the interpreter up itself, adds its commands and
opens the scripts by `dgx_ge_scripts_load` (`include/dgx_ge_scripts.h`); how a
command is written in C is in DGX's
[C API of Tcl](https://github.com/jef-sure/esp32-component-dgx/blob/main/docs/tcl-c-api-en.md).
Most games need none: a `signal`, a question (`[game near]`) and `send … -to` go a
long way.

A command may take the words of the engine's commands, an event, a dialog, a picture
and the rest, and a misspelt one stops the build. In `own.tcmd` and in the C of the
game:

<!-- same -->
```tcl
prefix game_
command person strike {who enum kid guard} {e event} {-line talk -1}
```

<!-- same -->
```c
#include "dgx_ge_command.h"
#include "own_tcl.h"

dgx_tcl_status_t game_person_strike(dgx_tcl_call_t *call, game_who_t who, int32_t e, int32_t line)
{
    int32_t          event;
    dgx_tcl_status_t end;
    if (!dgx_ge_command_step(call, "person strike", &end)) return end;
    if (!dgx_ge_command_event(call, "person strike", e, &event)) return DGX_TCL_ERROR;
    if (line >= 0) ask_for_talk(line);
    dgx_ge_actor_event(people[who], event, dgx_ge_command_moment(call), say, NULL);
    return DGX_TCL_OK;
}
```

A script writes `person strike guard hurt -line who_is_there`. What
`include/dgx_ge_command.h` has is for this: `dgx_ge_command_step` begins a command that
does something, `dgx_ge_command_event` gives the number the event has in the pack (a
file numbers its events itself), `dgx_ge_command_moment` the moment of the step, which
may be earlier than that of the frame. The line `dgx_tcl_commands(own.tcmd)` in
`main/CMakeLists.txt`, after `idf_component_register`, makes `own_tcl.h`. A build of your own names the engine's
descriptions too:
`dgx_tclc -H own.tcmd -c <engine>/src/tcl/dgx_ge_actor.tcmd -c …/dgx_ge_music.tcmd -c …/dgx_ge_timer.tcmd`.

### More than one scene

Beyond one scene, the same pattern holds for every part of the engine: the
game opens a blob by its name in the header and hands it to the part that reads
it.

- **A world larger than one scene.** The scene graph (`dgx_ge_graph_open` on
  `<P>_BLOB_<GRAPH>`) says where an exit leads; a scene left is not lost: what
  lies or lives in it is kept as records of the world (`dgx_ge_world.h`), a
  few bytes each, and becomes actors again, moved on to now, when the scene is
  shown again ([overview-en.md, 2.10](overview-en.md#210-a-living-world)).
- **Dialogs**: a talk (`dgx_ge_talk_start`) goes on by itself; the game sends
  it the interface's events (`dgx_ge_talk_view_event`, `_pointer`) and shows
  it (`dgx_ge_talk_view_show`); a dialog that pauses the game says so
  (`dgx_ge_talk_pauses`) ([overview-en.md, 2.12](overview-en.md#212-text-labels-dialogs-fonts)).
- **Saving**: the game begins a save with the pack's fingerprint
  (`dgx_ge_save_begin(&s, buffer, size, dgx_ge_pack_id(&pack), now)`), each
  part writes its own chunk (`dgx_ge_world_save`, `dgx_ge_timers_save`, …),
  the game its own, and keeps the bytes where it likes (NVS, a file of an
  SD card) ([overview-en.md, 2.15](overview-en.md#215-saving-the-game)).

---

## 6. Building

### The firmware

The engine is an ESP-IDF component in the registry; DGX comes with it. The
boards are [jef-sure/boards](https://github.com/jef-sure/esp32-component-boards),
which brings what the board chosen needs and nothing else: DGX-DI for a
touch screen, the drivers of its sound. A game adds both:

```sh
idf.py add-dependency "jef-sure/dgx-ge"
idf.py add-dependency "jef-sure/boards^0.2.11"
```

With no version the engine is the newest; `dependencies.lock.<board>` keeps
the versions taken until `idf.py update-dependencies`.

What this section writes by hand, `tools/dgx_ge_new.py` writes for a new
game at once, from `examples/hello` or from a game of the editor, in a folder
anywhere, for every board the example has and for the computer
(`python3 tools/dgx_ge_new.py ../mygame [--from <a game's folder>]`; the
README's Getting started). What follows is what its files do.

The boards are chosen once, by `tools/board_select.py` of jef-sure/boards
(a checkout of it, or `managed_components/jef-sure__boards/tools/` after a
first build):

```sh
python3 <boards>/tools/board_select.py cyd_s028r .
```

The files of a firmware project for the CYD:

```
mygame/
  CMakeLists.txt                  the project: the board's ESP-IDF settings, the engine's place, project(mygame)
  CMakePresets.json               a preset a board, building in build/<board> (board_select.py)
  sdkconfig.defaults.cyd_s028r    the board's settings: its chip, memory, flash, the line that chooses it (board_select.py)
  sdkconfig.defaults              the game's own settings, over the board's
  sdkconfig.defaults.linux        those the computer has otherwise, over both
  main/CMakeLists.txt             the touch of the engine, the pack, the component
  main/idf_component.yml          the engine and the boards
  main/main.c
```

`CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.22)
# BOARD=<board>, which the preset of a board sets: the board's ESP-IDF settings first, the game's own over them
set(BOARD "" CACHE STRING "a board of this project: its file sdkconfig.defaults.<board>")
if(NOT SDKCONFIG_DEFAULTS AND BOARD)
    set(SDKCONFIG_DEFAULTS "sdkconfig.defaults.${BOARD};sdkconfig.defaults")
endif()
# where the engine is: a clone, by links in components/jef-sure__dgx-ge, else the registry's download
set(MYGAME_ENGINE ${CMAKE_CURRENT_LIST_DIR}/components/jef-sure__dgx-ge)
if(NOT EXISTS ${MYGAME_ENGINE}/dgx_ge_di.cmake)
    set(MYGAME_ENGINE ${CMAKE_CURRENT_LIST_DIR}/managed_components/jef-sure__dgx-ge)
endif()
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# each board its lock of the components
if(BOARD)
    idf_build_set_property(DEPENDENCIES_LOCK ${CMAKE_CURRENT_LIST_DIR}/dependencies.lock.${BOARD})
endif()
# for main/CMakeLists.txt: a property of the build reaches it even where ESP-IDF reads it early
idf_build_set_property(MYGAME_ENGINE ${MYGAME_ENGINE})
project(mygame)
```

`main/CMakeLists.txt` (the part that makes the pack is in section 4):

```cmake
idf_build_get_property(engine MYGAME_ENGINE)
# the touch of the display as the game's, the engine's over DGX-DI: every board, one without touch too
include(${engine}/dgx_ge_di.cmake)

# … the pack made as the build is configured (section 4)

idf_component_register(
    SRCS "main.c" ${DGX_GE_DI_SRCS}
    INCLUDE_DIRS "."
    REQUIRES jef-sure__dgx-ge jef-sure__dgx
    PRIV_REQUIRES esp_timer nvs_flash
)
# the pack in the firmware, at an address its scripts can be run from
dgx_ge_embed_pack(assets/mygame.pack)
# what the actors of the pack need of the build: the params they keep, the commands their scripts call
dgx_ge_params_of_pack(assets/mygame_pack.h)
# the events at once an actor's own step may send, waiting in turn: the engine's default, said aloud
dgx_ge_now_events(4)
# the synthesizers of music the firmware carries: the default of fm-synthesizer, said aloud
fm_synth_use(fm)
# the fonts the pack asks for, made by DGX for this board's display at the frame's scale
dgx_ge_fonts(assets/mygame.fonts)
dgx_fonts_board(PIXELS ${BOARD_PIXELS} MM ${BOARD_MM})
dgx_fonts_scale(1)
dgx_fonts_rules(../fonts.rules)
```

`sdkconfig.defaults` has, for the scripts:

```
CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192
```

and `sdkconfig.defaults.linux`, which ESP-IDF reads after it for the computer:

```
CONFIG_ESP_MAIN_TASK_STACK_SIZE=16384
```

`main/idf_component.yml`:

```yaml
dependencies:
  jef-sure/dgx-ge: "*"
  jef-sure/dgx: "^0.13.3"
  jef-sure/boards: "^0.2.11"
```

Why each piece:

| Piece | Why |
| --- | --- |
| `sdkconfig.defaults.<board>`, by `BOARD` | DGX builds only what the `sdkconfig` turns on; jef-sure/boards turns on the board's display, its bus and driver, and the engine its virtual screens. The board's file comes before the game's own, which may change what it says ([overview-en.md, 2.17](overview-en.md#217-the-board)) |
| `MYGAME_ENGINE` as a property of the build | `main/CMakeLists.txt` is also read early, only to learn what `main` requires. In that early reading a component's properties are not there yet (`idf_component_get_property` on the engine fails), but a property of the build is |
| `dgx_ge_di.cmake` | the touch of the display as the game's, the pad and the keyboard on it (`DGX_GE_DI_SRCS`: a file of `main`'s build directory that includes the engine's, so that `main` builds no file of the engine's directory, which ESP-IDF 6 would warn of). On a board without touch the same functions with nothing behind them |
| `dgx_ge_embed_pack` | the pack in the firmware's flash; `mygame.pack` gives the symbols `_binary_mygame_pack_start` and `_end`. The scripts run where they lie and need an address divisible by 4, which this call gives. (`EMBED_FILES` of `idf_component_register`, the way of older games, does not promise one) |
| `dgx_ge_params_of_pack` | from the header (section 3), for the whole build: the params an actor keeps, the local names of its scripts, the commands the firmware carries. After `idf_component_register` |
| `CONFIG_ESP_MAIN_TASK_STACK_SIZE` | the stack of `app_main`, which runs the scripts: 8 KB on a chip, more on the computer (there as well) |
| `dgx_ge_now_events` | `DGX_GE_ANIM_NOW_EVENTS` for the whole build: how many `now` events the game may send to an actor from that actor's own step, taken in turn ([animation-en.md, 7](animation-en.md#7-events)); 2 bytes a place in every actor; 1 to 255, 4 if not said. The number is written out so the reader sees where it is set |
| `fm_synth_use` | a call of fm-synthesizer, `FM_SYNTH_<NAME>=1` for the whole build: the synthesizers of music the firmware carries (`chip`, `nes`, `fm`, those the songs play on; overview-en.md, 2.16); the others are not in the flash, a song of one of them plays nothing. FM alone if not said; written out so the reader sees where it is set |
| `dgx_ge_fonts` and DGX's `dgx_fonts_*` | the game's font requests handed to DGX with the display (`BOARD_PIXELS`, `BOARD_MM`: jef-sure/boards gives them for the board chosen), the frame's scale and the rules of which faces may be taken; DGX makes them at build time, a constant `dgx_font_<name>` each, given as `&dgx_font_<name>`. A game without fonts of its own leaves these out |

Then, with ESP-IDF 6, which reads the presets:

```sh
idf.py build flash monitor
```

ESP-IDF 5: `idf.py -B build/cyd_s028r -D SDKCONFIG=build/cyd_s028r/sdkconfig
-D BOARD=cyd_s028r build flash monitor`. The CYD build of `examples/hello`,
its touch and its sound included:

```text
hello.bin binary size 0x9ed60 bytes. Smallest app partition is 0x100000 bytes. 0x612a0 bytes (38%) free.
```

**Another board, or several.** `board_select.py` names them all at once
(`board_select.py cyd_s028r jc8012p4a1c jc4827w543c .`), each a file of
settings and a preset; the first is the current one, `idf.py build`'s, the
others `idf.py --preset <board> build`, each in `build/<board>`.
`board_select.py --current <board> .` makes another the current one. A board
jef-sure/boards does not know is described as data in the project
(its docs), or the game gives its own DGX screen straight to
`dgx_ge_frame_fit`.

**The engine from a clone.** To build against a clone of the engine instead
of the registry's, make a folder `components/jef-sure__dgx-ge` with a link to
each part of the clone:

```sh
mkdir -p components && mkdir components/jef-sure__dgx-ge &&
    (cd components/jef-sure__dgx-ge && ln -s ../../../esp32-component-dgx-ge/* .)   # the path from that folder
idf.py reconfigure
```

ESP-IDF takes a component of the project over the registry's, and
`MYGAME_ENGINE` above finds it there; the folder removed, the registry's is
back. A clone of fm-synthesizer goes in the same way, as
`components/jef-sure__fm-synthesizer`. `tools/dgx_ge_new.py` makes both
folders in a new game.

A file or a folder added to the clone later has no link yet: run the second line
again, it complains only of the links already there.

Two shorter ways do not work. One link to the whole clone puts the engine into
the build twice: the component manager adds the folder the link leads to,
`esp32-component-dgx-ge`, beside the link. `tools/dgx_ge_new.py` made such a link
up to 0.7, and `mkdir` stops at it: remove it first, `rm
components/jef-sure__dgx-ge` with no slash at the end. And with
`override_path` ESP-IDF names the component after its folder, and the
component manager then does not find `jef-sure__dgx-ge`.

### The scripts in the firmware

The scripts are run by the interpreter of DGX, and the firmware has it with only
those of its commands and the engine's that the scripts of the pack call: that is what
`dgx_ge_params_of_pack` hands on. `examples/hello` for the CYD is 650 592 bytes, and
about 150 KB of them are the interpreter and the commands. What scripts come after
cost their own text.

**Faster steps.** The actors step once a tick. The drawing between two ticks
pushes their code out of the instruction cache, so every tick reads it from flash
again, and that takes most of the time of a step. Two settings keep this code in
IRAM, where it needs no cache:

```text
CONFIG_DGX_GE_TCL_IN_IRAM=y
CONFIG_DGX_TCL_IN_IRAM=y
```

The first is the engine's part, the second the interpreter's, in the DGX that has
it. The interpreter is the larger one: turn on both, the engine's part alone gives
little. An ESP32 at 240 MHz, flash at 80 MHz and four lines, `-O2`, medians:

| | Both off | The engine's | Both |
| --- | --- | --- | --- |
| `hello`, a step of its robot | 202 µs | 175 µs | 33 µs |
| `hello`, a frame | 932 µs | 868 µs | 574 µs |
| `hello`, code in IRAM | 54 655 bytes | 63 159 bytes | 106 331 bytes |
| a larger game, a step of the cells of a room | 640 µs | 440 µs | 110 µs |
| a larger game, a frame | 4602 µs | 4079 µs | 3540 µs |
| a larger game, code in IRAM | 52 695 bytes | 65 279 bytes | 110 159 bytes |

An ESP32 has 128 KB of IRAM apart from the heap, so the heap stays as it was; when
it is not enough, the build stops with `IRAM0 segment data does not fit`. On an
ESP32-S3, S31 or P4 the memory is taken from the heap. The engine's part is up to
18 KB, when the scripts call every command.

With Wi-Fi both do not fit on an ESP32 as ESP-IDF sets it: `hello` with a station
is 17 KB over. Wi-Fi keeps code of its own in IRAM, for the speed of the network.
Without that `hello` fits, with 8 KB left, and the network is slower:

```text
CONFIG_ESP_WIFI_IRAM_OPT=n
CONFIG_ESP_WIFI_RX_IRAM_OPT=n
```

A larger game may not fit even so, and has to choose between Wi-Fi and the faster
steps. On an ESP32-S3 `hello` with Wi-Fi and both settings fits as it is.

Look at the flash first. For an ESP32 ESP-IDF sets it to 40 MHz and two lines, about
as slow as it gets. Most boards work at 80 MHz and four lines, and everything that
runs from flash gets faster with it, the drawing too:

```text
CONFIG_ESPTOOLPY_FLASHMODE_QIO=y
CONFIG_ESPTOOLPY_FLASHFREQ_80M=y
```

**The stack.** The scripts run in the task that moves the actors, on its stack:
in `app_main`, when the loop is there. The interpreter takes some of it, the
engine under it some more, and then a script calls the game's `say`, which may
write a log or NVS. ESP-IDF gives `app_main` 3584 bytes, and that is too few: give
it 8192, `CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192`. A loop in a task of its own gets as
much in `xTaskCreate`. How much is really used the game can say itself:

```c
ESP_LOGI(TAG, "stack never used: %u bytes", (unsigned)uxTaskGetStackHighWaterMark(NULL));
```

Called from the loop after a while of play, it tells the least that was ever left
of the stack of that task. With less than about 1 KB left, give more. The computer
needs a stack of its own size, 16384 (words of 8 bytes there), for SDL.
`board_select.py` writes it into the board's file, but the game's
`sdkconfig.defaults` is read after that and would put 8192 in its place; so it
stands once more in `sdkconfig.defaults.linux`, which ESP-IDF reads last. An
`sdkconfig.<board>` made before keeps the old number: delete it.

**DGX.** The engine needs DGX 0.13.3 or newer and asks the registry for it, so an older
one is met only where DGX is a copy of a checkout in the project's `components/`, or
the build is not of ESP-IDF. The build then stops: `DGX-GE needs DGX 0.13.3 or newer
(jef-sure/dgx), and this build has an older one`. The packer says it too, with the
folder of that DGX.

### The pack in a partition of its own

A pack inside the firmware is flashed with it, all of it, every time. A large pack
may lie in a partition apart: then a changed picture is flashed alone, and a
changed line of C without the pack. DGX has a file system for such a partition,
[romfs](https://github.com/jef-sure/esp32-component-dgx/blob/main/docs/romfs-en.md),
whose files are read where they lie. This was built from `hello` and run for the
computer, and built for the CYD.

`partitions.csv`, with `CONFIG_PARTITION_TABLE_CUSTOM=y` in `sdkconfig.defaults`:

```
# Name,   Type, SubType,   Offset, Size
nvs,      data, nvs,       ,       0x6000
phy_init, data, phy,       ,       0x1000
factory,  app,  factory,   ,       1536K
res,      data, undefined, ,       1M
```

`main/CMakeLists.txt`, after `idf_component_register`, in place of
`dgx_ge_embed_pack`:

```cmake
# a folder with the pack alone: main/assets has the header too
configure_file(assets/hello.pack ${CMAKE_BINARY_DIR}/res/hello.pack COPYONLY)
dgx_romfs_create_partition_image(res ${CMAKE_BINARY_DIR}/res FLASH_IN_PROJECT)
dgx_ge_params_of_pack(assets/hello_pack.h)
```

`main.c`:

```c
#include "dgx_romfs.h"

static dgx_romfs_t res; /* open as long as the game runs */

dgx_romfs_file_t file;
if (dgx_romfs_open_partition("res", &res) != ESP_OK || dgx_romfs_find(&res, "hello.pack", &file) != ESP_OK) {
    ESP_LOGE(TAG, "no pack in the partition res: idf.py res-flash writes it");
    return;
}
const uint8_t *data = dgx_romfs_data(&res, &file); /* NULL when it is not mapped */
if (!data || !dgx_ge_pack_open(&pack, data, file.size)) {
    ESP_LOGE(TAG, "the pack does not hold together");
    return;
}
if (!dgx_ge_pack_fits(&pack, HELLO_PACK_NAMES)) return; /* the log says why */
```

`idf.py flash` writes both, `idf.py res-flash` the pack alone, `idf.py app-flash`
the program alone. On the computer the partition is a folder of the build:

```sh
DGX_ROMFS_DIR=build/host_jc8012p4a1c/dgx_romfs ./build/host_jc8012p4a1c/hello.elf
```

**Why `dgx_ge_pack_fits`.** The program knows pictures and scripts by number, from
the header it was compiled with. Flash a pack with one more picture and not the
program, and every number after it means something else. So the program asks
whether the pack has the names it was built with. If not, the answer is `false`
and the log has

```text
the pack is of another build of the game: its names are 2c8d0276, the program's 2c8d0275
```

The game should not go on then: say so on the display if you like, and stop.
Flash both. A picture painted anew, a script with another number in it, leave the
names as they were, and the pack alone is enough.

### The computer

The same `main.c` builds for Linux as the computer of jef-sure/boards, the
board `host_<board>` named for the board it shows:
ESP-IDF builds the project for its `linux` target, a window of DGX shows the
display of the board named, the mouse is a finger, the keys are buttons. All of it is in
[host-en.md](host-en.md); the essentials are the board chosen, and two lines
in `CMakeLists.txt` before `project.cmake`:

```sh
python3 <boards>/tools/board_select.py host --as cyd_s028r .
```

```cmake
# the computer: main and what it requires (not every component of ESP-IDF builds there); the computer's linker
if(BOARD MATCHES "^host_")
    set(COMPONENTS main)
    set(CMAKE_EXE_LINKER_FLAGS "-B/usr/bin/")
endif()
```

```sh
idf.py --preset host_cyd_s028r build
./build/host_cyd_s028r/mygame.elf
```

It builds in the same shell as the firmware, with ESP-IDF activated, and
needs SDL2 (`libsdl2-dev`).

---

## 7. The loop of work

| You changed | Run | What it shows |
| --- | --- | --- |
| a picture, a script, a dialog, the document | the pack script, or just `idf.py --preset host_cyd_s028r build` | the packer's checks pass: names, colors, rules, the header |
| anything | `idf.py --preset host_cyd_s028r build`, `./build/host_cyd_s028r/mygame.elf` | the game in a window, played by hand: the keys its buttons, the mouse a finger |
| anything, before a commit | a run with nobody at the computer (below) | the game still does what it did: its log, its exit status, a picture |
| something heavy (more actors, a larger scene, a new font) | `idf.py build flash monitor` | what only the board can tell: RAM free, the time of a frame |
| a line of a dialog | `.pot` → `.po` → the pack | the translation is in, its letters in the fonts |

**Without anyone at the computer.** SDL's dummy drivers, a script of keys
and mouse presses, an end after so many milliseconds and a picture of the
display at the end ([host-en.md, 7](host-en.md#7-with-nobody-at-the-computer)).
`examples/hello`, walking right for a second and hopping twice with A
(Space), by a script `hops.script` of section 7 of host-en.md:

```text
$ SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy DGX_HOST_SCRIPT=hops.script DGX_HOST_QUIT_MS=3500 \
  DGX_HOST_SHOT=hello.ppm ./build/host_jc8012p4a1c/hello.elf
I (…) hello: hops 0
I (…) hello: a frame of 320x200, x4, on a display of 1280x800 of host; sound, a pointer, buttons
I (…) hello: hops 1
I (…) hello: hops 2
```

Run again, it starts at `hops 2`: NVS is kept in
`build/host_jc8012p4a1c/flash.bin`. A
check is such a run and a look at what it left (the log, the picture, what
it kept), in a script of the project. On the engine's own board of the
computer, before jef-sure/boards, the game of 2.1, the right arrow held for
1.2 seconds, logged five strides of 240 ms, six points each: real time, not
frames. The game of 2.2, the right arrow held for twelve seconds, logged
`the goal, after 40 strides` as the hero reached the zone the document
placed.

**Translations.** The dialogs are written in one language, their msgids. The
pack script writes `mygame.pot`, every line in its dialog's context. A
translation is an ordinary gettext `.po`: `msginit -i mygame.pot -l ru -o
po/ru.po` makes a new one (of UTF-8, as the `.pot`'s header says), `msgmerge --update
po/ru.po mygame.pot` brings an old one up to the dialogs, and any editor of
`.po` files will do for the rest. Its header's `Plural-Forms` says how many
forms a line of a number has. The language is chosen when the pack is made
(`pack.translate(path)` before the dialogs, or `pack.language` for a
document), so a pack is of one language; a game in two languages is two packs,
or two builds. Two packs in one firmware are made of the same scripts and dialogs
and differ in their texts alone, so their header is the same: `main/CMakeLists.txt`
embeds both and calls `dgx_ge_params_of_pack` once, with either header. Two packs
of different scripts cannot be in one build, and a second call says so.

**Fonts.** A game names the fonts it needs (`add_font`) and the packer
writes them as DGX's requests, with the letters the pack can print. DGX makes
them at build time for the display and scale the build gives, from the faces
of the computer that the rules allow (`fonts.rules`), so a font has exactly
the letters of the game, at the size of the board: 8 points of the frame are 8
pixels on the CYD and 32 on a display four times larger. A changed line of a
dialog changes the letters, and the next build makes the fonts again.
`python3 <dgx>/font2c/dgx_fonts.py list fonts.rules 16` shows which faces the
rules would take at a size.

**On the board.** The computer cannot tell whether the game fits and keeps up
([host-en.md, 8](host-en.md#8-what-the-computer-cannot-tell-and-what-it-has-not-yet)). Log
`heap_caps_get_free_size(MALLOC_CAP_8BIT)` after the game is set up and the
time a pass of the loop takes; the CYD has no PSRAM, and every actor, scene
and record of the world comes out of its internal RAM. `idf.py size` tells
what the firmware itself takes.

**Saves.** A save is tied to the pack's fingerprint (`dgx_ge_pack_id`). Every
change of the data changes it, and the saves made before are refused by
`dgx_ge_load_open`: on a board under development, expect to start from zero
after a change of the data. The same data packed again keep it, and the saves.

---

## 8. When something goes wrong

| Where | What you see | Why, what to do |
| --- | --- | --- |
| the packer | `ValueError` with a file and a line | a name that does not exist, two rules in conflict, a missing picture (2.5); fix the data |
| the packer | `ModuleNotFoundError: No module named 'PIL'` | the pack script ran under ESP-IDF's Python; run it with the system's `python3`, and let the build find that one (section 4) |
| the packer | `ValueError: set SHIP: no palette 'c64'; there are gameboy, nes, pico8` | a set names a palette neither the project (a document's `palettes`) nor the engine (`tools/palettes/`) has: take one of those named, or add it to the document's `palettes` |
| the packer | `ValueError: sound STEP twice` | samples given to one sound twice (by two `add_sound` calls with samples); a sound the document only names takes them once (2.3) |
| the packer | `ValueError: sound STEP: its samples are taken from …/sounds/STEP.wav beside the document already` | the script gives samples to a sound whose file `add_sprites` took from `sounds/`: drop that `add_sound`, or keep the file elsewhere (2.3) |
| the build, configuring | `the pack could not be made (tools/mygame_pack.py, see above)` | the game's own message: the packer's error is printed above it |
| the build, configuring | `include could not find requested file: …/dgx_ge_di.cmake` | the engine is not where `MYGAME_ENGINE` points: no folder of it in `components/`, and nothing downloaded yet, or an engine older than this document, whose boards were its own |
| the build, configuring | `no sdkconfig.defaults.<board> here: run board_select.py <board> . of jef-sure/boards` | the board named is not among the project's: `board_select.py <board> .` |
| the build, configuring | `the board <board> was asked for, but the configuration chose …` | the `sdkconfig` in `build/<board>` is another board's, or the build was not started by the board's preset: remove that `sdkconfig`, build with `idf.py --preset <board> build` |
| the packer | `ValueError: animation HERO: scripts and dialogs are in Tcl from 0.9 on: python3 …` | a script or a dialog in a language the engine had up to 0.8: the command there translates it ([animation-en.md, 21](animation-en.md#21-going-over-from-anim-and-dlg)) |
| the packer | `ValueError: HERO.tcl:13: …` | a mistake in a script, with its line ([animation-en.md, 19](animation-en.md#19-when-something-is-wrong)) |
| the packer | `ValueError: the scripts in Tcl need DGX 0.13.3 or newer, and … is older: …`, or `ValueError: the DGX in … has no compiler of Tcl (tools/dgx_tclc_build.py): the scripts of kinds in Tcl need DGX 0.13.3 or newer` | the DGX in that folder is older than the engine needs for Tcl: take a newer one (section 6) |
| the packer | `ValueError: HERO.tcl:18: bad field "lives" of game: the pack declares no variables of the game: …` | the script names a variable of the game the pack has not: `add_variable` before the scripts, or the document's `variables` |
| the packer | `ValueError: the compiler of the scripts in Tcl cannot be kept in … (Permission denied): …` | the packer builds DGX's compiler once and keeps it in `~/.cache/dgx-ge`; where that cannot be written, name another folder: `XDG_CACHE_HOME=<folder>` |
| the build, configuring | `dgx_ge_params_of_pack(…): call it from main/CMakeLists.txt, after idf_component_register()` | the call stands in the project's `CMakeLists.txt`, or before the component is registered |
| the build, configuring | `dgx_ge_params_of_pack(…): the pack is made by an engine older than 0.9: pack it again` | a pack and its header made before the engine was changed: run the pack script |
| the build, configuring | `dgx_ge_params_of_pack(…): … is told already, and a build has one pack with scripts; …` | two packs with scripts in one build: one pack of them all; packs of the same scripts in several languages need one call (section 7) |
| the packer | `ValueError` that names `DGX_DIR` | the packer was run by hand and does not know where DGX is: `DGX_DIR=<dgx> python3 tools/pack.py …` |
| the packer | `ValueError: no fm-synthesizer beside the engine (…): FM_SYNTHESIZER_DIR says where it is; …` | the pack has sounds or music, and the packer, run by hand or by a command of the build, does not know where fm-synthesizer is: `FM_SYNTHESIZER_DIR=<fm-synthesizer> python3 tools/pack.py …` (2.1; for a command of the build, section 4) |
| compiling | `#error "the actors of this pack keep N params, the build fewer (DGX_GE_ANIM_PARAMS)…"` | the build was not told the pack's params: `dgx_ge_params_of_pack` in `main/CMakeLists.txt` |
| compiling | `MYGAME_…` undeclared | a name changed in the data: the header follows the data, the code must follow too |
| linking | `undefined reference to '_binary_my_game_pack_start'` | the symbols come from the embedded file's name: `mygame.pack` gives `_binary_mygame_pack_start`; a `-` or `.` becomes `_` |
| running | `the pack does not hold together` (the game's own log after `dgx_ge_pack_open` failed) | the bytes embedded are not a pack of this engine's version: a pack made by an older packer than the engine, or the wrong file embedded |
| running | `scripts: …` in the log, `dgx_ge_scripts_open` gives `false` | the line says why: the pack at an address not divisible by 4 (`dgx_ge_embed_pack`), variables of the game not opened before, too little memory |
| running | a kind does not open (`dgx_ge_kind` gives nothing) | the log says why: the kinds have no scripts to run it (`kinds.scripts`), it is not of this version, it declares more params than the build keeps, or there is no place left for kinds (`kinds: no place for the kind of blob …`): raise the capacity given to `dgx_ge_kinds_init` |
| running | a talk ends at once, and the log has `a dialog without its scripts: set dialog.scripts, open, before a talk begins` | the line `hello.scripts = &scripts` of section 5 is missing |
| running | an actor freezes, and the log has a line such as `HERO.tcl:14: can't read "stesp": no such variable` | an error in its script, at that line ([animation-en.md, 19](animation-en.md#19-when-something-is-wrong)) |
| running | an actor stands still | it is not moved on (`dgx_ge_actor_advance` with the game's clock), its script holds, or the event sent means nothing where it is (`dgx_ge_actor_event` returns false; its lines `on` decide) |
| running | an actor is not seen | its set's colors not given to the frame, its layer, a later layer over it, or it is given outside `actors_begin` … `render` ([overview-en.md, If something goes wrong](overview-en.md#if-something-goes-wrong)) |
| running | text of a dialog missing or with holes | the font was made without those letters: the pack's language changed and the fonts were not made again, or a font is not marked to have the pack's texts |
| the board | the game resets, or `no memory for the frame` | RAM: fewer actors or layers, a smaller frame, fewer records of the world; measure with `heap_caps_get_free_size` |
| the board | `A stack overflow in task main has been detected`, or a reset as a script runs | the stack of `app_main` is too small for the scripts: `CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192` (section 6) |
| the board | the display stays black, or the firmware does not start | an ESP32-P4 firmware built for another revision of the chip than the board's: `board_select.py --revision` ([overview-en.md, 2.17](overview-en.md#217-the-board)) |

The build for the computer has its own list of what goes wrong,
[host-en.md, 10](host-en.md#10-when-something-goes-wrong).

---

The engine's [README](../README.md) is where to start, the overview
[overview-en.md](overview-en.md) explains the parts used above (the pack in
2.2, the scene in 2.5, actors and scripts in 2.7, the world in 2.10, text in
2.12, saving in 2.15, the board in 2.17), the scripts are in
[animation-en.md](animation-en.md), the computer is
[host-en.md](host-en.md), and the example is
[hello](../examples/hello/README.md).
