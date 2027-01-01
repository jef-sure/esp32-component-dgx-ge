# DGX-GE: an engine for your own games on a microcontroller

[Русская версия](overview-ru.md)

DGX-GE is a small engine for 2D and 2.5D games on ESP32 microcontrollers,
built on top of the DGX graphics library. I had wanted a game engine of my
own for a long time. I had ideas about what it should be, but only in
pieces: a game is pictures, animations and rules rather than code, and time
in it is real time rather than "so much per frame". To make them fit
together I needed a real game that would not let me skip anything, and I
picked the smallest one that was enough: Prince of Persia of 1989. It builds
on the engine, and its traps, doors, guards and fights are described as
data: there is far less game-specific C in it than in the original project.

Today the engine is an ESP-IDF component: a scene of layers that works out
by itself what to redraw; actors that live by animation scripts written as
text; levels made of tiles with rules; collisions by masks; a world that
goes on living with nobody watching, with traps, timers and chases; dialogs,
labels, cut scenes and saved games. It is broader than its first game. To
check that, I wrote Pac-Man on it, which took a couple of hours, and along
the way the engine learned to walk from cell to cell and to keep labels on
the screen. It keeps growing toward other styles of 2D and 2.5D games, so
that a game is left with nothing to write but its own ideas. Neither Prince
of Persia nor Pac-Man comes with it: the examples here are taken from them
because they are what the engine was tested on.

Most of the engine is game logic: scripts, rules, the world, collisions,
dialogs, saving. That is plain C that knows nothing about the display or the
chip. Its ties to the hardware are thin. It draws through DGX, but the DGX
calls sit in four files out of twenty-seven: the frame, pictures, text and
the scene. From ESP-IDF it needs only the component build and a few log
messages. So the engine builds on a computer without trouble, and there are
no boards in it at all: which screen and which buttons is for the game to
decide. I run it on a CYD (ESP32-2432S028R, an ESP32 with a 320×240 screen)
and on two Guition boards with an ESP32-P4: the JC8012P4A1C (10 inches,
1280×800, the game's picture four times larger) and the JC1060P470
(7 inches, 1024×600, three times larger).

This text is for people who want to make a game but have never done it.
How games work is explained along the way. You need a little C (variables,
functions, structs) and to know how to run a Python script.

**How to read it.**

- [Part 1](#part-1-how-a-game-works-without-code): the ideas, without code.
  Read all of it.
- [Part 2](#part-2-the-engine-part-by-part): the parts of the engine one at
  a time; come back to it as you need them.
- [Part 3](#part-3-try-it): how to build and run.
- At the end, a [glossary](#glossary) of all the engine's words.

The API in detail is in the headers, `include/*.h`. How the scripts of actors are
written is in [animation-en.md](animation-en.md).

---

## Part 1. How a game works, without code

### A game is a world where things act on each other

What makes a game interesting is not its pictures but what happens in it.
The prince steps on a floor plate, and in the next room a gate rises; a few
seconds later it comes down by itself. The tip of a sword catches a guard:
the guard is wounded and backs away, and if he is out of lives, he falls.
The prince reaches for a jug and the jug ends up in his hand; he drinks and
gains a life. Every time someone acts, someone responds, and there are
rules behind it.

Everything that acts and responds like this the engine calls an **actor**.
That is not only the hero and the enemies, but also the sword, the jug, the
gate, the falling plate. Each actor has a state of its own: standing,
running, wounded, open, falling. There are things that can happen to it,
**events** such as "wounded", "taken", "open". And there are rules for how
it responds to them.

This is what the engine was made for: so that such connections are written
down as **data**, not as code.

- An actor's **script**: what it does and how it looks while doing it.
- The **transition matrix**: how it responds to events.
- **Masks**: what touches what: a sword's tip and a body, a hand and the jug.
- **Links**: what sets off what: the plate sets off the gate.
- **Timers**: what happens later: the gate will come down.

The game's code is left for what truly belongs to the game: "the right
arrow makes the prince run", "on this level time runs faster".

Underneath all this runs a **loop**, as in any game: see which buttons are
pressed; let the world live through the time that has passed, with actors
moving, meeting and responding to each other; draw what has changed. The
engine takes care of drawing and of time entirely.

### The theater: the engine's words

The engine's words come from the theater, and that is a good hint at how it
works:

| Word | In the theater | In the engine |
| --- | --- | --- |
| **Scene** | where the play is performed | what is visible now: a room, a level, a maze |
| **Set** | walls, furniture | what does not move: walls, floor, columns. Given once, when the scene is shown |
| **Actors** | those who act | the hero, enemies, a sword, a jug, a gate, a falling plate |
| **Script** | a role | what the actor does, how it looks and how it responds to what happens to it |
| **Director** | decides what comes next | your game: "button pressed: jump", "out of lives: game over" |

An actor does not decide *when* to jump; the game does. But *how* the jump
looks (which pictures, how high, how long it lasts) and what happens if the
actor is wounded in mid-jump is written in its script, not in code.

### Animation is text

How an actor moves is written not in code but in a small text file of its
kind. Here is Pac-Man, a game the engine was tested on, cut down to one way of
walking:

<!-- file PAC.tcl -->
```tcl
enum event left stop die

const DEAD 1

oo::class create PAC {
    method left {} {                 ;# chews while moving left
        frame PAC_LEFT_1 40          ;# a picture for 40 milliseconds
        frame PAC_LEFT_2 40
        frame PAC_LEFT_1 40
        frame PAC_FULL 40
    }                                ;# and round again

    method still_left {} {           ;# ran into a wall: the mouth freezes
        frame PAC_LEFT_1 1000
        hold                         ;# stay on the last picture
    }

    method dying {} {
        for {set i 0} {$i < 3} {incr i} {frame PAC_DIE 133 -n $i}
        frame none 500               ;# nothing for half a second
        signal $DEAD                 ;# tell the game: "that's it, dead"
        hold
    }
}

group alive left still_left
on left still_left left now          ;# event left: back into left at once
on stop left still_left now
on die alive dying now
```

The language is Tcl, and you need little of it: [animation-en.md](animation-en.md)
begins from nothing.

There are three ideas here.

- A **script** (`method`) is a sequence of pictures, each shown for a time, with
  commands between them (move, turn around, tell the game). At its end it begins
  again.
- **Events** are what the game tells an actor: "left", "stop", "die".
- **The lines `on`** say which script to switch to on an event: at once
  (`now`), at a convenient moment (`branch`) or when the current script
  ends (`end`).

The game's code only sends events, for example "left arrow pressed" →
`left`. Everything else is data, and it can be changed without recompiling
the C.

### Who touched whom

To find out whether a sword hit a guard, pictures have **masks**: invisible
zones such as "body", "blade", "shield". The script says which masks are
active at the moment: the tip, say, only during a lunge. The engine finds
where the masks of different actors overlap and tells the game. The game
decides what to do: wound, knock back, parry.

### 2.5D: who is in front of whom

"2.5D" means flat pictures that have depth: the hero walks *behind* a column
but *in front of* a wall. The engine does this with **layers**. Layers are
drawn one after another, like a stack of transparent sheets:

```
  layer 0: the far wall
  layer 1: the floor, the back half of a column
  layer 2: the hero and the enemies
  layer 3: the front half of the column       ← covers the hero
```

The column is drawn as two pieces in different layers, and the hero ends up
between them. How many layers there are and what goes into which is up to
the game. Prince of Persia has five layers, Pac-Man three: the maze, the
actors, the labels.

Within a layer, things can also be ordered by a **key**. In a game seen
from above, for example, the key is the y of the feet: whoever is lower on
the screen is closer to the viewer and is drawn later.

### Time is real time

There are two ways to move a hero:

- "2 points per frame";
- "60 points per second".

The first is simpler, but then the hero is slower on a slow board and
faster on a fast one. The engine uses the second: everything moves by
**real time**. A slow board shows fewer frames, but the hero arrives at the
same place at the same time.

Your game has to keep this in mind as well. If the code itself checks "no
floor here: fall", the check happens when the loop gets to it, not at the
moment the floor ran out. So important decisions are made:

- at the moment of an event, which the engine delivers with its exact time
  ("the foot touched the floor at 1503 ms");
- or on an even **tick**, for example no more than 12 times a second, as in
  Prince of Persia.

More on this in [animation-en.md, 3](animation-en.md#3-frames-and-time).

### A world larger than the screen

A level usually does not fit on the screen. There are several ways to deal
with that:

- **Rooms**, as in Prince of Persia: the screen is one room, and a room has
  neighbors to the left, right, above and below. The engine keeps a map of
  how they connect, called the **scene graph**.
- **Scrolling**: the screen is a window onto a large world, and it follows
  the hero.
- **A grid of cells** (tiles): the level is built of identical small
  squares, like a tiled floor. That is easy to store and easy to change:
  opening a door means changing one cell.

### A game is data

The engine's main principle: a game is a collection of **pictures,
animations and rules**, with as little C code as possible. Traps, doors,
buttons, potions, guards and dialogs are described as data, and the engine
knows how to run them.

The data is prepared on the computer by Python scripts. The script checks
everything that can be checked in advance: typos in names, references to
pictures that do not exist, rules that contradict each other. An error
shows up right away at build time, not on the board half an hour into a
game.

### The board is small, and the engine never forgets it

All of this runs on a microcontroller with hundreds of kilobytes of memory,
not gigabytes, and a screen attached by a slow bus. So the engine is very
sparing with memory and with the screen. The game hardly needs to think
about it, but it helps to know where some of the engine's habits come from.

**Pictures are color numbers.** Pictures are stored not as colors but as
numbers into a table of colors, a **palette**, like a paint-by-numbers
picture: 4 bits a point instead of 16. Number 0 is always transparent. The
game's frame in memory is numbers too: 320×200 points take 64 KB rather
than 128, and they are turned into the display's colors on the way to the
screen. As a bonus, palette effects are almost free: change the palette and
the screen darkens, flashes or changes color, without redrawing a single
picture.

**Nothing is copied needlessly.** Pictures, animations and all the game's
data are read straight from flash, where they lie. Anything that is not
doing anything is kept as a small record rather than as an actor: a thing
in a pocket is 12 bytes, a flying bullet 16, an object in a room nobody is
looking at is a record of when and where it entered its script. Only what
is living on the scene right now becomes an actor, which is about two
hundred bytes.

**Only what changed goes to the screen.** Sending a whole frame to the CYD's
screen takes about 32 ms, so done that way you cannot get more than 30
frames a second. But usually little changes: the hero took a step, a torch
flickered. The engine finds the changed places itself and sends only those;
in Prince of Persia a frame usually costs 1–2 ms. Each time the game simply
says where the actors are now, and the engine compares that with the last
time.

---

## Part 2. The engine, part by part

### 2.1. From a drawing to the screen

```
  ON THE COMPUTER                               ON THE BOARD
  PNG drawings
  scripts, dialogs, levels
            │
            ▼
  the game's Python script ──► .pack file ──► in flash, read in place
  (the Pack class)             + a C header         │
                                 of numbers         ▼
                                           pictures, colors, animations, data
                                                    │
         buttons ──► game ──► actors ──► scene ──► frame ──► display
```

### 2.2. The resource pack

**Why.** All the game's pictures, animations and data are gathered in one
file. It lies in the board's flash and is read straight from there; nothing
is copied into RAM.

**How.** The pack is built by the game's Python script with the `Pack` class
from `tools/dgx_ge_pack.py`:

```python
from dgx_ge_pack import Pack

pack = Pack("MYGAME")
hero = pack.add_set("HERO", colors)                     # a set of pictures with colors of its own
pack.add_png("HERO_STAND", hero, "stand.png", origin="bottom-left")
pack.add_blob("LEVEL_1", open("level1.bin", "rb").read())
pack.add_kinds([("HERO", "scripts/HERO.tcl")])          # the scripts of a kind of actors
pack.write("mygame.pack", "mygame_pack.h")
```

Along with the pack you get a C header in which everything has a number:
`MYGAME_IMG_HERO_STAND`, `MYGAME_HERO_SCRIPT_RUN`,
`MYGAME_HERO_EVENT_JUMP`, and the game's own named numbers, those its
scripts write (`Pack.add_constants(TICK_MS=83)` gives `MYGAME_TICK_MS 83`). The
code refers to resources only by these numbers, so the compiler catches a typo
in a name.

The prefix (`MYGAME`) is written in capitals, digits and `_`, starting with
a capital: it begins every name in the header, and the build looks for the
pack's params by it. Other names are turned into header names as they are
added: letters and digits stay, anything else becomes `_`, everything is
upper case (`stand-1` gives `MYGAME_IMG_STAND_1`). Two names that come out
the same, such as `stand-1` and `stand_1`, are an error, and so is a blob
named like one the packer adds by itself (`STRINGS`, `GAME`, `TIMERS`,
`STYLES`, `CHASE`, `SOUNDS`, `VARIABLES`), or a constant whose header name is another
thing's (`SET_COUNT`). `write` writes the pack and its header
together: if either cannot be written, both old files stay as they were.

On the board:

```c
dgx_ge_pack_t pack;
dgx_ge_pack_open(&pack, data, size);                    /* copies nothing */
dgx_image_t img;
dgx_ge_pack_image(&pack, MYGAME_IMG_HERO_STAND, &img);  /* the pixels stay in the pack */
size_t n;
const uint8_t *level = dgx_ge_pack_blob(&pack, MYGAME_BLOB_LEVEL_1, &n);
```

A **blob** is just bytes, whose meaning is known to whoever reads them. That
is how levels, animations, dialogs and game constants are kept in the pack.

Besides pictures and animations, the pack can hold:

- masks;
- anchor points (where the hero's hand is, to put a sword in it);
- the scene graph;
- timers;
- dialogs and their lines in the chosen language;
- styles for showing text;
- game constants;
- the game's variables and the values they begin with.

`Pack` has an `add_...` method for each kind of data.

### 2.3. Pictures and colors

A **picture** is DGX's `dgx_image_t`, 1, 4 or 8 bits a point. **0 is always
transparent.**

- **1 bit:** a single color, which the game supplies. Good for silhouettes
  and text.
- **4 bits:** values 1..15 are the colors of its set.
- **8 bits:** values 1..255.

A **set** is a group of pictures with shared colors: "hero", "dungeon",
"guard".

**A ready palette.** A set's colors are those its pictures are drawn in. A
game in the style of the NES, the Game Boy or PICO-8 keeps to another
machine's colors instead, and its set names that palette: `nes` (the 54
colors of the NES's picture chip, the 2C02, as the NESdev wiki gives them),
`gameboy` (the four greens of its screen), `pico8` (its 16), or a palette of
the project's own. The packer then brings every color of the set's pictures
to the nearest color of the palette as the eye sees it (CIE76: the distance
in CIELAB, not in RGB, so a dark green goes to a dark green and not to
black). Only the colors the pictures take go into the set, in the palette's
order, so the frame's 255 indices are not spent on the rest; 0 stays
transparent. When some colors of the pictures were not the palette's own,
the packer says so once for the set: how many it brought and the farthest of
them, with its picture and the distance (about 2.3 is the least the eye
tells apart, 20 is another color). That is how an artist sees that a game
for the NES was drawn in colors the NES has not. On the board nothing is
new: the set's colors are colors like any others.

```python
ship = pack.add_set("SHIP", palette="nes")              # instead of colors
pack.add_png("SHIP", ship, "ship.png")                  # its colors brought to the NES's
```

A document's set says the same by `"palette": "nes"`. The engine's palettes
are files `tools/palettes/<name>.txt`, a color `#rrggbb` a line, with the
source of the colors in a comment.

The **origin** is "where the picture's feet are". The picture is placed on
the scene by this point, mirrored around it when the character turns
round and turned around it when it faces up or down. If the hero's feet are somewhere else in a jump frame, that is drawn
by the artist, not handled by code.

**Colors on the screen.** The frame has one palette of 256 entries. When the
game starts using a set, it hands the set's colors to the frame and gets
back a table "picture value → index in the frame":

```c
uint8_t map[255];
const uint8_t (*rgb)[3];
int n = dgx_ge_pack_set_colors(&pack, MYGAME_SET_HERO, &rgb);
dgx_ge_frame_add_colors(frame, rgb, n, map);   /* map[v-1] is the frame's index for value v */
```

Equal colors of different sets share one index. On a new level
`dgx_ge_frame_forget_colors()` frees the palette. Index 0 of the frame is
the **paper**, the background color: the game sets it
(`dgx_ge_frame_set_color(frame, 0, r, g, b)`), or a scene from the editor
brings its own (section 2.5).

A game usually gives the colors of all its sets at once, at the start.
`dgx_ge_frame_pack_colors` (`dgx_ge_glue.h`) goes through the sets in order
and lays their tables one after another in a single array, a byte a color.
The pack's header says how large the array must be (`<P>_SET_COLOR_COUNT`:
the colors of all the sets together and room for one whole table after them,
15 bytes, or 255 when the pack has a picture of 8 bits, because drawing reads
a whole table however few colors the set has), and `map_of[set]` gets the
place where each set's table begins. That array of pointers is what the
parts of the engine take as `maps`: a scene from the editor, tiles, shows,
dialogs.

```c
static uint8_t        maps[MYGAME_SET_COLOR_COUNT];
static const uint8_t *map_of[MYGAME_SET_COUNT];
dgx_ge_frame_pack_colors(frame, &pack, maps, sizeof maps, map_of);
uint8_t ink = map_of[MYGAME_SET_UI][0];   /* the frame's index of the first color of UI */
```

It returns `false` when the array is too small (the set that does not fit
and those after it get `NULL`) or the frame runs out of its 255 indices
(those sets get the nearest colors the frame already has).

### 2.4. The frame

**Why.** The frame (`dgx_ge_frame_t`) is the game's picture in RAM plus a
list of the places that changed. The scene draws into the frame, and the
frame sends only what changed to the display.

```c
dgx_ge_frame_t *frame = dgx_ge_frame_create(display, x, y, 320, 200);
...
dgx_ge_frame_present(frame);    /* send what changed */
```

You usually do not need to call `present` yourself: `dgx_ge_scene_render()`
draws and sends on its own.

A game usually makes its frame for whatever display it is given:

```c
dgx_ge_frame_t *frame = dgx_ge_frame_fit(display, 320, 200, 0, band);
```

With a scale of 0 the frame takes the largest whole scale at which all of it
is seen (8 at most; 1 when even that is too large) and stands in the middle
of the display: on 320×240 it is ×1 with 20 pixels above and below, on
1280×800 ×4, on 1024×600 ×3 with 32 pixels at each side. The scale it took
is `frame->scale`. A game whose fonts are made for a known scale gives that
scale instead of 0. A display of 480×320 takes such a frame at 1.5, 480×300
with 10 pixels above and below; the game asks for it itself, 0 never gives it
(**A scale of 1.5**, below). The last number is the band the frame is sent in: 128
KB to a panel of MIPI-DSI, 0, a strip, to a panel on a bus (section 2.17);
if there is no room for the band, the frame is sent in strips, and
`frame->band` is 0. `NULL` means there is no memory
for the frame.

- **Cost.** Width × height bytes: 320×200 is 64 KB, plus about 1.5 KB on top
  (palettes, the list). The same frame in 16-bit colors would take 128 KB.
- **Nearby places are sent together.** Every transfer to the display costs
  the time to "open a window": about 58 µs on a CYD, as much as 100 extra
  points. So two nearby rectangles are sent as one when the gap between
  them costs less than a window.
- **Palette effects:** `dgx_ge_frame_set_palette` for darkening, a flash, a
  tint. The picture is not redrawn, but the whole frame goes to the
  display. A tint lies in layers (`dgx_ge_frame_tint_layer`, four of them),
  mixed one over another: a brightness of the settings, a drunk hero and
  a fade between scenes show together. A script tints the frame itself:
  `tint 1, 0xFF40C0, 70` reaches the game's `say`, and
  `dgx_ge_frame_said(frame, what, value)` there does it, as
  `dgx_ge_anim_said_sound` does sounds. The last layer is the
  transitions'.
- **Scale** (`dgx_ge_frame_scale(frame, n)`). The frame is shown n times
  larger: on the 10-inch display 320×200 ×4 is exactly 1280×800. It costs
  almost no memory, since the enlarging is done on the way out, row by row.
  The game and the scripts notice nothing. n is a whole number from 1 to 8,
  or 1.5.
- **A scale of 1.5** (`dgx_ge_frame_scale(frame, 1.5)`, DGX from 0.12.25;
  with an older one the call returns `false`). Every 2×2 points become 3×3
  pixels, and a pixel between two points is a mix of their colors, so lines
  of one point stay equally thick. With smoothing the slanted edges come out
  even and soft. `frame->scale` is 1 then, the whole part; the scale itself
  is `frame->scale16`, in sixteenths of a pixel a point: 24 at 1.5, 16 at 1.
  What it asks for: a width and a height of an even number of points; 3 KB
  for the strip and 1 KB for colors, and while a talk is shown one more band
  of 16 bits, 23 KB on a display 480 pixels wide. A window that moves by an
  odd number of points sends the whole frame, as the display cannot move its
  picture by half a pixel: move it by even steps. A talk grows with
  the scale whole: its places, its handwriting, its pictures and its fonts of
  pixels, their colors mixed as the frame's; a font made for the display at
  1.5 (`dgx_fonts_scale(1.5)`) is drawn as it is. A picture of an overlay
  grows by a whole number only, its item's `scale`. Write 1.5, not 3 / 2,
  which is 1 in C.
- **Smoothing** (`dgx_ge_frame_smooth`). When the frame is enlarged 1.5, 2,
  3 or 4 times, the steps of slanted edges are filled in, as in emulators of old
  consoles: `DGX_GE_SMOOTH_ON` is Scale2x (Scale3x at ×3 and ×1.5, Scale2x twice
  at ×4), `DGX_GE_SMOOTH_SFX` their SFX variants, which keep thin slanted lines
  whole but cost more. At a whole scale the colors stay the same. DGX does the work, the
  same way with overlays and without. A smoothed point looks at its
  neighbours, so a changed place goes to the display with a margin of one
  point around it (two with SFX or at ×4); unsmoothed, nothing extra is
  sent.
- **Overlays in display pixels.** On a large display, text and dialogs are
  drawn at the real resolution over the enlarged frame, not as big squares.
  This takes hardly any extra memory. Pictures in them (controls, a
  portrait, a border) are enlarged to the frame's scale in blocks, like the
  game itself: a scene item has a `scale` field for this.
- **A layer over the frame** (DGX 0.6.6, `dgx_overlay.h`). A translucent
  picture over the game, such as on-screen buttons, lives in a virtual
  screen of its own attached to the display, and DGX mixes it with the
  frame on the way out. Before each transfer the frame asks DGX what changed
  in the layer and sends that place again, even if nothing moved in the
  game. The game does not need to do anything for this. The layer is
  visible only over the game's picture: beyond its edge the frame sends
  nothing.
- **Scrolling** (`dgx_ge_frame_scroll`). When the scene's window has moved,
  the frame's pixels are moved in memory, and the display, if it can, moves
  the picture by itself. Only the strips that came into view are drawn.
  An overlay that stands still is sent again where it is and where the
  display's move carried it. A change of the scene may come before the
  window moves or after it in the same frame: either way it is drawn where
  it is.

### 2.5. The scene

**Why.** The scene (`dgx_ge_scene_t`) knows what is drawn where and works
out by itself what to redraw. The game describes what stands where and
draws nothing itself.

```c
dgx_ge_scene_t *scene = dgx_ge_scene_create(frame, 4, 300, 16);  /* layers, set pieces, actors */
dgx_ge_scene_layer(scene, LAYER_SKY, 0, DGX_GE_ORDER_ADDED);     /* the sky stays put */
```

Set pieces and actors together can number up to 65535. A large display
needs many: a layer of 16-point tiles on 1280×800 is 81×51 = 4131 pieces
for every piece a cell is drawn with. Each set piece costs 32 bytes on a
32-bit chip (the item and its place in the order of drawing).

#### An item is anything you can see

Anything you can see is an **item** (`dgx_ge_item_t`):

- a picture and the table of its colors;
- the x and y of its origin;
- a layer and a key;
- a clipping rectangle of its own, if needed;
- flags: mirrored, a one-color silhouette, a fill (a rectangle of color
  with no picture), a card (a picture on a rectangle of its own color);
- a turn (`turn`): so many quarter turns clockwise after the mirror, 0..3;
  turned a quarter, a picture is as wide as it was high.

For example, this is how an actor is put on the scene:

```c
dgx_ge_scene_actor(scene, &(dgx_ge_item_t){.image = im, .map = map_of[set],
                                           .x = x, .y = y, .layer = LAYER_ACTORS});
```

An actor of the game (section 2.7) becomes such an item in one call:

```c
static dgx_image_t hero_picture;   /* its picture, kept until the frame is drawn */
dgx_ge_scene_show_actor(scene, &hero, LAYER_ACTORS, &pack, map_of, &hero_picture);
```

It reads the picture the actor shows from the pack, puts it where the actor
stands with the picture's own offset (`image_dx` forward and `image_dy`
down, of the actor's axes, so mirrored and turned as it faces), mirrors it
by `flip` and turns it by `turn`, takes the table of the picture's set, and
adds it as an actor of this frame, behind what its script says (`behind`,
section 2.6). It returns `false` when the actor shows no picture or the
scene has no room. Each actor shown in a frame needs a `dgx_image_t` of its
own. `dgx_ge_item_actor` fills an item the same way without adding it, so
the game can change something first (another set's colors, say), and
`dgx_ge_item_picture` puts any picture of the pack into an item.

#### The set and the actors

- The **set** is given when the scene is shown (`dgx_ge_scene_add`). A
  piece of the set can be changed later by its number
  (`dgx_ge_scene_change`): another frame of a flame, a raised gate.
- **Actors** are given anew every frame, between
  `dgx_ge_scene_actors_begin()` and `dgx_ge_scene_render()`. The scene
  compares them with the previous frame itself. An actor that has not moved
  is not redrawn.

The set and the actors of one layer are sorted together, by the **key**: a
number of order within the layer, like `z-index` in CSS: a smaller key is
drawn first, a larger one over it. The layer gives the rough order (the
backdrop, the heroes, the foreground), the key the exact one within it. So
a piece of the set can stand in front of one actor and behind another:
their keys lie on either side of its key.

#### Redrawing, and rebuilding without redrawing

Nothing is saved from under sprites. A changed place is simply drawn again,
layer by layer from the bottom up. The frame is in memory anyway, and this
is cheaper.

Usually whatever is added to the scene or taken out of it is marked
changed, and that place is then drawn and sent to the display. Sometimes it
is simpler to build the whole set again though one tile changed on the
screen. Then the building goes between `dgx_ge_scene_set_begin()` and
`dgx_ge_scene_set_end()`: there whatever is added marks nothing, the scene
does not take the whole screen as changed, and the game says itself which
place really changed (`dgx_ge_scene_invalidate`). Only that goes to the
display.

#### The window and parallax

The **scene's window** is the point of the world that is at the top-left
corner of the screen right now (`dgx_ge_scene_window`). There is no separate
camera: scrolling is the window moving.

Each layer has its own **window factor**:

- 256: the layer moves with the window;
- 128: half as fast, a distant background. This is **parallax**, and it
  gives a sense of depth;
- 0: the layer stays put: the sky, the lives bar.

#### Scene points and touches on the screen

All the engine's coordinates are in **scene points**, not display pixels.
Usually a scene point is a pixel of the game's graphics. That way the game's
logic does not depend on which display it is shown on or at what scale.

When you need to convert one into the other (where did the finger touch),
there are ready-made functions:

```c
int x, y;
if (dgx_ge_scene_point_at(scene, layer, touch_x, touch_y, &x, &y)) ...  /* what is under the finger */
dgx_ge_scene_pixel_at(scene, layer, x, y, &sx, &sy);                     /* where the point is on the display */
```

#### A scene from the editor

A scene does not have to be assembled in code: it can be drawn in the
sprite editor ([dgx-ge-editor](https://github.com/jef-sure/dgx-ge-editor)), with layers, pictures on them, characters, zones, entrances
and tile grids. The packer puts each such scene in as a blob
`SCENE_<NAME>`, and the names of its objects as constants in the header
(`<PREFIX>_SCENE_<SCENE>_ZONE_<NAME>` and so on). The game lays it out
through `dgx_ge_layout.h`: the layers and pictures go into its scene, the
characters are started, the zones and entrances are taken by number, the
grids are put in place. To the engine such a scene is no different from one
built in code.

The scene's background in the editor is its paper. `dgx_ge_layout_scene`
makes it color 0 of the frame and the paper of the scene, and gives it again
only when it is another color: a new color makes the whole frame drawn anew,
so laying the same scene again costs nothing for it. A scene without a
background leaves the game's paper as it is.

A scene may also name its music (2.16) and the time of the fade it comes in
by: as the game enters the scene, `dgx_ge_layout_music` asks it of the
game's output. The music already playing goes on; a scene that names none
leaves what plays, and silence has to be named (`stop`). It is a call of its
own, not part of laying the scene, since a game lays the same scene again
while it plays in it, and a music that has ended would start again.

```c
dgx_ge_layout_t l;
dgx_ge_layout_open(&l, blob, size);
dgx_ge_layout_music(&l, &sound);                                     /* entering it: its music, by its fade */
dgx_ge_layout_scene(&l, scene, pack, maps, images);                  /* paper, layers and pictures */
dgx_ge_layout_actor_start(&l, GAME_SCENE_ROOM1_ACTOR_GUARD, &guard, kinds, now);
dgx_ge_layout_zone(&l, GAME_SCENE_ROOM1_ZONE_DOOR, &door, &kind);   /* a rectangle and a kind */
```

### 2.6. Tiles: a level made of cells

**Why.** Many levels are built of identical small squares: floor, wall,
brick, a dot in a maze. Storing a level as a grid of tile numbers is
compact, and changing it is easy.

**How.** A grid of cells (`dgx_ge_tiles.h`):

- a cell holds a tile number (0 is empty); the game keeps the cells and
  changes them;
- a tile is drawn in **pieces**, and each piece goes into its own layer.
  That way one cell ends up partly behind the hero and partly in front of
  him, and can reach into neighboring cells;
- a tile has **solid sides**: top, bottom, left, right. From them the engine
  knows where one can stand and what one runs into.

```c
static dgx_ge_tileset_t tiles;            /* it stays where it is as long as the grid is used */
const uint8_t *blob = dgx_ge_pack_blob(&pack, MYGAME_BLOB_TILES, &n);
dgx_ge_tileset_open(&tiles, &pack, blob, n);   /* false: no set of tiles, or no memory */

dgx_ge_grid_t grid = {.tileset = &tiles, .maps = maps, .cells = cells, .cols = 20, .rows = 12,
                      .layer_of = {LAYER_BACK, LAYER_FRONT}, .edge = 3};
dgx_ge_grid_add(&grid, scene);            /* the pieces of every cell go into the scene's set */
```

When a cell changes, the grid lays out again only what the change reaches
(`dgx_ge_grid_relay`). For that the game gives it a little memory (`laid`:
2 bytes a cell). If relaying fails, the game rebuilds the whole set
without redrawing the whole screen: the failed relay has already marked the
place of the changed cell itself.

```c
uint16_t laid[20 * 12 + 1];
grid.laid = laid;
dgx_ge_grid_add(&grid, scene);
/* ... cell col, row has changed ... */
if (!dgx_ge_grid_relay(&grid, scene, col, row, false)) {
    dgx_ge_scene_set_begin(scene);
    dgx_ge_grid_add(&grid, scene);
    dgx_ge_scene_set_end(scene);
}
```

**Piece rules** are what makes tiles powerful. Almost everything old games
did in code is data here:

| Rule | What it does | Example |
| --- | --- | --- |
| `around` | the piece is drawn only if the neighbors are of a given kind | grass where above is empty |
| `by_mod` | picture and offset by the cell's state (its **modifier**) | a door closed or open |
| `cycle` | pictures in a loop over time | water, a torch |
| `variant`, `pick` | variety worked out in advance | different cracks on bricks |
| `when` | a condition as a formula ([animation-en.md, 16](animation-en.md#16-tiles-by-a-formula)) | the piece is there only if… |
| `with` | the piece is laid together with a neighboring cell | the right edge of a floor |
| fill, `draw`, `color` | a rectangle of color, a card, a silhouette | — |

A **modifier** is a number in a cell that the game or a script changes: how
far a gate is raised, which frame the spikes are on.

A `cycle` goes by the time of the scene alone. Once a frame the game moves
that time on, and the grid lays again only the cells whose cycle shows
another picture now, marking only what changed. When it cannot (the set has
no room, a frame of the cycle has no picture, so the cell has one piece
fewer, or the grid keeps no `laid`), it returns false, the places are already
marked, and the game lays the set anew, as after a failed relay:

```c
if (!dgx_ge_grid_play(&grid, scene, now)) {
    dgx_ge_scene_set_begin(scene);
    dgx_ge_grid_add(&grid, scene);
    dgx_ge_scene_set_end(scene);
}
```

A game that lays the set anew itself and wants the places of those cells
gets them from `dgx_ge_grid_animate`.

What data cannot express is drawn by a **callback** of the game: a
function the engine calls for each cell (the grid's `draw`). A Prince of
Persia room needs no callback; it is data from end to end.

Details are in `include/dgx_ge_tiles.h`.

#### Who hides whom when there are few layers

Normally the layer and the key decide what is drawn in front of what. But
sometimes the hero's head goes up into a ceiling slab during a jump, or a
hand into a wall. For such cases tiles have "closing" sides (`closes`).
From them the scene hides the parts of an actor that are under the ceiling
or behind the wall (`dgx_ge_scene_space`, the actor flag
`DGX_GE_ITEM_OPEN_SPACE`). And a door with stairs behind it has an opening
(`opening`): an actor that has gone into it (flag `DGX_GE_ITEM_INSIDE`) is
visible only through the opening, hidden by the door jamb and the raised
door leaf.

A floor drawn at an angle has a slanted edge, and that edge is sometimes in
front of an actor and sometimes behind. A hero who runs along the floor is
before it; the same hero who climbs over the edge, or falls past it, is
behind. A layer or a key cannot tell it, as it changes from frame to frame.
So a tile says **what of it hides** (`hides`), and the game says **when the
actor is behind** it:

```python
# a floor in a cell of 32 x 63; dx, dy: the bottom left corner of the box from the bottom left of the cell
{"name": "floor", "pieces": [...], "hides": [
    {"dx": 0, "dy": -3, "w": 32, "h": 13, "slant": [2, 1], "around": {"left": "empty"}},  # the top of it: a slanted left edge
    {"dx": 0, "dy": 0, "w": 32, "h": 3, "around": {"left": "empty"}},                     # its front side, a plain box
]}
```

```c
dgx_ge_scene_space(&scene, LAYER, dgx_ge_space_clip, &space);
dgx_ge_scene_hides(&scene, LAYER, dgx_ge_space_hides);         /* once, after the space of the layer */
...
dgx_ge_scene_actor(&scene, &item);                             /* every frame */
dgx_ge_scene_actor_behind(&scene, climbing || falling ? 1 : 0);
```

`slant` is `[run, rise]`: the side goes `run` points across in `rise` rows.
With a positive `run` it is the left side that is slanted, with a negative
one the right side; with a positive `rise` it goes up from the bottom row,
with a negative one down from the top. `around` and `when` are those of a
piece. The number given to `dgx_ge_scene_actor_behind` is a set of bits, and
`"for": [0, 2]` makes a box hide only from an actor behind bit 0 or bit 2:
so one floor can hide less of a hero whose hands still lie on it.

An actor with a script says it there, `behind edge`, and the game has
nothing to do ([animation-en.md, 9](animation-en.md#9-touching-and-hitting)).
The number is in `hero.behind`, for a game that shows its actors itself. With
`DGX_GE_BEHIND_UPPER` in it, only what lies over the upper half of the actor
hides it: one who hangs by a floor is not cut by the floor under its feet.

What hides need not be a box. A **piece** of a tile with `hides` hides by its
points: where its picture has a color the actor is not seen, where it is
transparent the actor is. So a person is seen between the bars of a gate, and
as the piece says where it is by its modifier, the bars that hide go up with
the gate:

```python
{"name": "gate", "pieces": [
    {"image": bars, "dx": 0, "dy": "-$mod", "slot": 0, "hides": ["here"]},   # hides who stands in this cell
]}
```

`"here"` is for whoever has their feet in the cell of the tile. Neither a
script nor the game says anything for it; `dgx_ge_scene_hides`, called once,
is enough. One who stands in the next cell is before the bars, even where
they touch. The feet are the middle of the bottom of the picture, or of the
body (`clip` of an actor with `DGX_GE_ITEM_OPEN_SPACE`), moved by `feet_dx`.
Numbers may stand in place of `"here"` or beside it: `"hides": [1]` hides an
actor behind bit 1, and `"hides": True` one behind anything at all. The `for`
of a box takes the same.

A box also serves under the edge of a slab. The sides that close cut an actor
only when the ceiling is over the whole width of it. One who reaches up at the
very edge of a slab is under it in part, and the engine cannot know whether
they jumped under the slab or hang from it. Give the tile a box over its
underside, with a number of its own in `for`, and name that number in the
script, in the frames of the jump.

Nothing of the tile is drawn again for this: the hidden points of the actor
are simply left out, its children's too. A game with a rule of its own gives
`dgx_ge_scene_hides` its own function, which may call `dgx_ge_space_hides`
and change what it is asked or what it answers. All the actors of a frame
have 16 such boxes and pieces together.

### 2.7. Actors and scripts

#### The actor

An **actor** (`dgx_ge_actor_t`) is something that moves by a script. It
has:

- a position x, y, a speed and an acceleration (in 1/256 of a point, so
  that slow movement is smooth);
- the picture it is showing now;
- the way it faces: mirrored or not (`flip`), then turned clockwise by
  quarter turns (`turn`), one of the eight ways DGX draws a picture; what a
  script says in its axes (x forward, y down: movement, points, masks)
  turns with it, the scene does not
  ([animation-en.md, 4](animation-en.md#4-moving));
- active masks;
- **params**: numbers the actor keeps with it: lives, "what I am doing
  now".

```c
dgx_ge_scripts_open(&scripts, &pack, MYGAME_BLOB_SCRIPTS, 32 * 1024, NULL);   /* once, for all the kinds of the pack */
dgx_ge_kinds_init(&kinds, &pack, 16);
kinds.scripts = &scripts;
...
dgx_ge_actor_start(&hero, dgx_ge_kind(&kinds, MYGAME_BLOB_HERO), MYGAME_HERO_SCRIPT_STAND, x, y, now_ms);
...
dgx_ge_actor_advance(&hero, now_ms, say, ctx);                    /* what it has become by "now" */
dgx_ge_actor_event(&hero, MYGAME_HERO_EVENT_JUMP, now_ms, say, ctx);
```

An actor is not a scene item. Every frame the game makes an item out of it:
it takes the picture by number, the position and the flags, and gives them
to the scene.

**`advance` always catches up with "now".** However much time has passed
since the last call, all the steps of the script are carried out in order.
The signals of the steps that were skipped all reach the game, each with
its own time. Time comes from the game's clock, which stands still while
the game is paused.

**`say`** is the game's function through which the script talks to it: "a
step touched the floor", "sound 3", "the hand let go".

How the scripts are opened, and what the build needs for them, is in
[workflow-en.md, 5](workflow-en.md#the-scripts) and
[6](workflow-en.md#the-scripts-in-the-firmware).

#### Script commands

A script is a method of a class in Tcl, in the file `<KIND>.tcl`. How to write
one is in [animation-en.md](animation-en.md), every command with its limits in
`src/tcl/dgx_ge_actor.tcmd`. The commands you need most:

| Command | What it does |
| --- | --- |
| `frame KID_15 83` | a picture for so many ms, optionally drawn aside, `-at {2 -1}`; `frame none 83` shows nothing |
| `dx 4`, `dy -2` | move (forward is the way the actor faces) |
| `flip` | turn around |
| `rotate 90`, `rotate -to 270` | turn by quarter turns clockwise, or into one: the hero of a game seen from above faces up |
| `velocity 40 0`, `accel 0 400` | speed and acceleration: flying, falling |
| `signal 3`, `sound 1` | tell the game; play a sound |
| `masks BODY TIP` | which masks are active now |
| `behind edge` | what of the tiles covers him now: the edge he climbs over (2.6) |
| `hit TIP -damage 3 -event hurt BODY` | what my mask `TIP` does when it meets another's `BODY` |
| `set hp 3`, `incr hp -1` | change a param; a variable of the game: `incr ::game(score) 10` |
| `if`, `while`, `for`, `foreach` | Tcl's own: choose, repeat |
| `branch` | here a transition that waits for a `branch` is taken |
| `goto run` | go to another script |
| `hold` | stay on the last picture |
| `carry`, `release`, `pocket draw`, `pocket stow`, `shoot` | hold in a hand, let go, take out of a pocket, put away, shoot |
| `contact on landed -beside bumped` | watch for touching the floor and walls, and send an event, for a wall another one |
| `[touch gap BODY front]` | how far the wall is |
| `sense find WOLF 80 saw` | look for the nearest one of a kind |
| `timer start bomb` | start a timer |
| `send`, `cell press`, `appear`, `vanish` | send an event to another actor, press a button on the map, call in an actor, disappear |

A script that comes to its end begins again.

The rules of a map and the dialogs are written in Tcl too
([animation-en.md, 17 and 18](animation-en.md#17-the-rules-of-a-map)). Up to 0.8
there were languages of the engine's own for all this, and a program translates them
([animation-en.md, 21](animation-en.md#21-going-over-from-anim-and-dlg)).

#### Expressions

An expression in a script or in a dialog is Tcl's, `[expr {…}]` and the conditions of `if` and
`while`, with the dice `[rnd 255]` and lists with a name:

```tcl
const strike_chance {75 100 75 50}                             ;# at the top of the file
if {[lindex $strike_chance $skill] > [rnd 255]} {goto strike}  ;# in a script
```

This is how a Prince of Persia guard decides whether to strike: by data,
not by code.

In a tile a formula is written as in the braces of `expr`, of the numbers of its cell
alone; the packer works it out beforehand
([animation-en.md, 16](animation-en.md#16-tiles-by-a-formula)).

#### The transition matrix

Taken together, the lines `on` form a **matrix** of script × event:

```
group ground stand run
on jump ground leap now        ;# at once
on stop run stand branch       ;# at the nearest branch
on land fall stand end         ;# when the script reaches its end
```

- An empty entry of the matrix: the event does nothing here.
- The order of the rules means nothing; there are no priorities.
- Two different responses to the same event in the same script are an
  error, and the pack build will catch it.
- **The game checks the conditions.** Whether the hero can jump right now
  is decided by the code, which sends the event only when he can. The
  matrix says what follows from the event.

#### Params

A param is a name in the line `variable` of the kind's class, with its first value
in the `constructor`. The script changes it with `set` and `incr`, and the game
reads it by number:

```c
if (hero.params[MYGAME_HERO_PARAM_HP] <= 0) dgx_ge_actor_event(&hero, MYGAME_HERO_EVENT_DIE, now_ms, say, ctx);
```

How many params each actor keeps is worked out by the pack build: as many
as the greediest animation needs (Part 3, "Try it", `dgx_ge_params_of_pack`).
A param is a whole number of 32 bits (`int32_t`), 8 bytes of an actor
with the value it entered its script with.

#### The game's variables

A number that belongs to the game and not to an actor (a setting, the score,
the time left) is a **variable of the game**. Kept as a param of some actor,
it would cost every actor of the game a place, since every actor keeps as
many params as the greediest kind. A variable costs 4 bytes, once.

The pack declares a variable with the value it begins with,
`Pack.add_variable("score", 0)`, or the editor's file in its `variables`
part. The header gives its number, `MYGAME_GAME_VAR_SCORE`, and how many
there are, `MYGAME_GAME_VAR_COUNT`. The game makes one store of them from
the pack and gives it to the engine once:

```c
static dgx_ge_vars_t vars;
size_t n;
const uint8_t *blob = dgx_ge_pack_blob(&pack, MYGAME_BLOB_VARIABLES, &n);
dgx_ge_vars_open(&vars, blob, n);            /* each as it begins; 4 bytes of the heap a variable */
dgx_ge_game_vars = &vars;                    /* the store scripts and dialogs read and write */
...
if (vars.values[MYGAME_GAME_VAR_SCORE] >= 1000) ...
```

The scripts are given the same store as they are opened
(`dgx_ge_scripts_open(…, &vars)`). A script reads a variable as `$::game(score)`
and writes it with `set ::game(score) 0` and `incr ::game(score) 10`; so
does a dialog, whose lines show it as `{game_var.score}` and whose settings let the
player change it (2.12). A variable is a whole number of 32 bits, and a script that goes
past them stops with an error, as with a param. When
a script changes one, the game's `say` hears `DGX_GE_ANIM_VAR` with its
number: the music's volume was changed, so the game sets its mixer. A
variable is written by every step of the game, heard or not, and by no
rehearsal: a thing of the world brought back, made again from its record
and caught up to now by `dgx_ge_actor_rehearse`, plays its script again
from where it entered it and writes nothing, so a score is not added twice.

Three kinds of names a script gets from the game stay apart:
`[game <name>]` is a question the game answers by its function
([below](#what-the-game-does-for-its-scripts)),
a constant (`Pack.add_constants`, `$<NAME>` in a script) is a number fixed when the pack is built, and a variable is a number the engine
keeps and scripts change. The packer refuses a variable named like a
constant, a number of `add_game` or a question, and a variable that is
not declared. Leave variables out of a `path`, whose place is worked
out by its time alone. There are none in tiles: a tile is laid again only when its cell changes,
so it would show a value long gone.

#### What the game does for its scripts

A script asks, looks around and says that another actor should appear. The
engine does not know the game's world, so the C of the game answers. The pieces
below are whole and belong together; `dgx_ge_anim.h` describes each call.

**The answers to questions.** `[game danger]` in the script of a coin calls one
function of the game:

<!-- c -->
```c
enum { ACTORS = 32, THINGS = 8 }; /* the things of a room: 2.10 */
static dgx_ge_pack_t        pack;
static dgx_ge_kinds_t       kinds;
static dgx_ge_grid_t        grid;           /* the tiles (2.6) */
static dgx_ge_collisions_t *bodies;         /* the bodies of the actors, by their places in actors (2.8) */
static dgx_ge_actor_t       actors[ACTORS]; /* a place is free while its anim is NULL */
static bool                 gone[ACTORS];   /* said vanish: its place is freed after the pass */
static int                  guards;         /* how many guards are about */
static uint32_t             seed = 1;       /* of the dice */

static float answer(int what, const dgx_ge_actor_t *who, void *ctx)
{
    if (who && who->anim->id == MYGAME_BLOB_COIN && what == MYGAME_COIN_GAME_DANGER) return guards;
    return 0;
}

static bool begin(void) /* once, before the first actor; false: no memory */
{
    bodies = dgx_ge_collisions_create(ACTORS + THINGS, 8); /* so many bodies; where two overlap is told in squares of 8 points */
    if (!bodies) return false;
    dgx_ge_expr_ask     = answer;
    dgx_ge_expr_ask_ctx = NULL; /* comes to answer as ctx */
    dgx_ge_dice         = &seed;
    dgx_ge_touch_use(); /* the scripts may ask what their masks touch: touch, contact watch */
    return true;
}
```

The rest is the game's own, made before the first actor: the pack opened (2.2), the
kinds with their scripts ([workflow-en.md, 5](workflow-en.md#the-scripts)), the
tiles opened and the grid with its cells (2.6). When `begin` answers `false`, the
game does not go on.

`what` is the number of the question, `<P>_<KIND>_GAME_<NAME>` in the header.
Each kind numbers its own questions from 0, so look at the kind of the one who
asks first: `who->anim->id` is its blob. `who` is good only during the call. If
the function sends the actor an event, that event waits
([animation-en.md, 7](animation-en.md#7-events)).

What else a script can ask is given to the engine once in the same way:

| In a script | In the C | Not given |
| --- | --- | --- |
| `[game …]` | `dgx_ge_expr_ask`, `dgx_ge_expr_ask_ctx` | 0 |
| `[rnd …]` | `dgx_ge_dice`, a pointer to a number of the game, the seed | 0, always |
| `[key …]` in a script | `dgx_ge_expr_input`, the input of the player (2.14) | 0 |
| `[timer ms …]` | `dgx_ge_timers_seen`, the timers of the game | -1 |
| `[music playing]` | `dgx_ge_expr_sound`, the output of sounds (2.16) | -1 |
| `$::game(…)` | the variables given as the scripts are opened (above) | the scripts do not open |
| `contact`, `sense` | `actor.terrain`, for each actor (below) | nothing is touched, nobody is found |
| `[touch …]` | the same terrain, and `dgx_ge_touch_use()` once (below) | an error of the script |

**What is solid, and who is near.** `contact` and `sense` ask the terrain of the
actor, a structure of functions. For a level of tiles and actors in a registry of
bodies the engine has the answers, and the game puts them together:

<!-- c -->
```c
/* the nearest one a sense looks for: a cell of the grid, or an actor, but not the one looking (its owner in bodies) */
static bool sense(const dgx_ge_actor_t *actor, const dgx_ge_sense_t *query, dgx_ge_sensed_t *found, void *ctx)
{
    if (query->cells) return dgx_ge_sense_cells(ctx, actor, query, found);
    return dgx_ge_sense_bodies(bodies, (uint16_t)(actor - actors + 1), actor, query, found);
}

static const dgx_ge_terrain_t ground = {
    .touches  = dgx_ge_grid_touches,  /* contact on: the place of the actor in something solid */
    .standing = dgx_ge_grid_standing, /* contact watch, touch: its masks among the tiles */
    .sense    = sense,                /* sense */
    .sight    = dgx_ge_grid_sight_of, /* sense … -seen: what the tiles hide */
    .ctx      = &grid,
};
```

The terrain is given to an actor after its start, `actor.terrain = &ground`.
`contact watch` feels the bodies of tiles (`bodies` of a tile of
`Pack.add_tileset`); a tile that has only its solid sides (`solid`) stops
`contact on` alone. `dgx_ge_touch_use()` turns on `touch …` of the scripts
(`dgx_ge_touch.h`): 2 to 4 KB of code and 640 bytes of RAM that a game without it does not have.
Without it `contact watch` feels nothing by `.standing` either.
`dgx_ge_grid_standing` takes an actor by its picture, from the pack of the tiles, where it
stands. A game whose actors count in other units than points, or keep their pictures in
another pack, writes that function itself. A game without tiles writes `touches` and
`sides`: is this point in something solid, which sides of this mask touch it. `.contact` is for a game that wants to
answer a contact in C, a ball that bounces: it is called first, and if it has moved
the actor, no event is sent. `sense` finds actors that are in the registry with
their kinds known, that is, opened by `dgx_ge_kind`; `play`, below, puts them
there after each pass. The number of a cell found
is `row * cols + col`; a game that numbers the cells of its map otherwise sets
`found->cell`.

**Actors that appear and vanish** come to `say`:

<!-- c -->
```c
static dgx_ge_who_t who[MYGAME_WHO_COUNT]; /* who has each name of send … -to now */

static void say(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    if (dgx_ge_anim_said_send(who, MYGAME_WHO_COUNT, what, value, at_ms)) return; /* a send … -to */
    if (what == DGX_GE_ANIM_APPEAR) {
        const dgx_ge_anim_t *kind = dgx_ge_kind(&kinds, dgx_ge_anim_said(2));
        for (int i = 0; kind && i < ACTORS; ++i) {
            dgx_ge_actor_t *child = &actors[i];
            if (child->anim) continue;
            dgx_ge_actor_start(child, kind, 0, dgx_ge_anim_said(0), dgx_ge_anim_said(1), at_ms); /* in script 0, at x, y */
            child->flip    = dgx_ge_anim_said(3) != 0;                                           /* -left */
            child->terrain = &ground;
            dgx_ge_anim_said_params(child);                                                      /* -with */
            dgx_ge_actor_event(child, value, at_ms, say, ctx);                                   /* its event */
            return;
        }
    }
    if (what == DGX_GE_ANIM_VANISH)
        for (int i = 0; i < ACTORS; ++i)
            if (actor == &actors[i]) gone[i] = true;
    /* … sounds, signals, timers */
}

static void play(uint32_t now) /* a pass */
{
    for (int i = 0; i < ACTORS; ++i)
        if (actors[i].anim) dgx_ge_actor_advance(&actors[i], now, say, NULL);
    for (int i = 0; i < ACTORS; ++i) {
        if (gone[i]) actors[i].anim = NULL, gone[i] = false;
        if (actors[i].anim) dgx_ge_collisions_set_actor(bodies, i, &pack, &actors[i], (uint16_t)(i + 1), 1);
        else dgx_ge_collisions_remove(bodies, i);
    }
}
```

The order matters. The numbers of `dgx_ge_anim_said()` and the params of `-with`
are there only during this call, and only until another actor makes a step: read
them before the event is sent. An actor that vanishes is still in the middle of
its step when it says so, so its place is freed after the pass. The last number
given to `dgx_ge_collisions_set_actor` is the side of the actor: all are of one
side here, which is enough for `sense`; a game with blows gives the hero and the
enemies different ones (2.8). A game with a
crowd (`dgx_ge_crowd.h`) has all this done by it.

**Events by name.** `send strike -to knight` comes to `say` too, and
`dgx_ge_anim_said_send`, its first line above, passes it on to the one in the table
`who`. The game keeps the table, by the numbers of the names in the header:

<!-- c -->
```c
static int led_out = -1; /* the exit the rules of the map took, -1 none */

/* what the rules of the map say when a script has sent them an event: their go is a signal, the number of the exit */
static void rules_say(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    if (what == DGX_GE_ANIM_SIGNAL) led_out = value;
    else say(actor, what, value, at_ms, ctx);
}

static void named(dgx_ge_actor_t *knight, dgx_ge_actor_t *level) /* NULL: nobody */
{
    who[MYGAME_WHO_KNIGHT] = (dgx_ge_who_t){knight, say, NULL};
    who[MYGAME_WHO_LEVEL]  = (dgx_ge_who_t){level, rules_say, NULL};
}
```

The names of the header, `MYGAME_WHO_…`, are of the pack: an `enum` of the game's own
needs others. An actor that goes has to go from the table too, and one that appears has
to be there before anything is sent to it: an event for nobody is lost. The rules of a
map (2.10) may answer an event with `go`: `led_out` keeps the exit, and the game leaves
by it after the pass. A game that does something of its own by an event, a blow that
costs a life, looks at `value` and `dgx_ge_anim_said(0)`, the number of the name, before
it passes the event on.

A dialog asked for (`talk bridge`) comes as `DGX_GE_ANIM_TALK`, `dgx_ge_anim_said(0)` its
blob, `MYGAME_BLOB_BRIDGE`: remember it, and open it after the pass (2.12). Where scripts
ask the game whether a dialog is open, one remembered and not opened yet counts as open.
The style given to `dgx_ge_talk_start` is only the one the dialog begins in: its line
`style` says another, so the game need not choose by the dialog.

### 2.8. Collisions

**Masks** are 1-bit zones of a picture, numbered 0..15: body, blade,
shield. They are set by the pack build script (`Pack.add_mask`) or by the
sprite editor; for a picture without masks, its opaque points serve as the
mask. Masks are mirrored and turned together with the picture: a body's
`flip` says how it lies, `true` the mirror as it always did, or a whole
orientation (`dgx_ge_orient(flip, quarters)`; of an actor,
`dgx_ge_actor_orient`).

```c
dgx_ge_body_t hero  = {&pack, hero_image, hx, hy, dgx_ge_actor_orient(&hero_actor), hero_actor.masks};
dgx_ge_body_t enemy = {&pack, enemy_image, ex, ey, enemy_flip, enemy_actor.masks};
dgx_ge_bodies_overlap(&hero, &enemy, 8, hit, ctx);   /* hit(mask_a, mask_b, areas, count, ctx) */
```

The answer is not separate points but **areas** of overlap, each with its
bounding box, center and number of points. What follows from that is up to
the game.

When there are many bodies, a **registry** keeps them
(`dgx_ge_collisions_t`). `dgx_ge_collisions_look()` checks only the bodies
that moved, and only against those they can reach. Which pairs of bodies
are checked at all:

- bodies of the same **owner** (a hand and the sword in it) are not checked
  against each other: in the picture they overlap all the time, and that is
  no collision;
- bodies of the same **side** (the hero and the stone he threw) are checked
  when the pair of masks is in the `own` table, bodies of different sides
  when it is in the `foreign` table. Both tables live in the pack:

```
foreign TIP BODY      # a tip wounds
foreign TIP BLADE     # a blade parries
own STONE BODY        # your own stone can fall on your head
```

The game makes the registry once and gives it the tables:

```c
dgx_ge_collisions_t *bodies = dgx_ge_collisions_create(ACTORS, 8);   /* NULL: no memory */
dgx_ge_meets_t       meets;
if (dgx_ge_pack_meets(&pack, &meets)) dgx_ge_collisions_meets(bodies, &meets);
```

The first number is how many bodies there may be; a body is known by its number,
from 0 to one less. The second is the size of a square in points: an area of
overlap is told in such squares, so a smaller number tells the place more finely.
Without the tables bodies of one side never meet, and bodies of
different sides meet by any masks.

Collisions only report; they never move anyone.

When the bodies are actors, the engine also sends what their scripts say a
meeting does (`hit`, 2.7). `dgx_ge_collisions_set_actor()` puts
an actor's body into the registry as it is drawn (its picture, place, turn,
active masks) and keeps the actor; one that shows no picture is taken out.
`dgx_ge_collisions_damage()` names the param a hit's damage comes off. Then
one call a frame, `dgx_ge_collisions_hits()`, looks at the bodies and, for
every pair of masks that met, sends the hit of each side: the damage off
the other's param, the event to the one met, the recoil to itself. The order
is fixed: by the bodies' handles, the lower first, then by masks, so the
game plays the same however its actors happen to stand. A function of the
game sees each hit before it is sent and may change it, pass it by, or stop
the rest: in a maze game the first ghost that catches the hero ends the
round, and nothing after it counts. A body removed by what an event did is
not touched again.

```c
for (int i = 0; i < ACTORS; ++i) dgx_ge_collisions_set_actor(bodies, i, &pack, &actors[i], i + 1, side_of(i));
dgx_ge_collisions_hits(bodies, now, still_playing, say, &game);
```

It costs nothing beyond the pointer to the actor a body (4 bytes on the
board). A fight with rules of its own, a parry before the wound, still asks
`dgx_ge_collisions_look()` and `dgx_ge_actor_hit()` itself.

### 2.9. Things, pockets, shots

- A **thing** is an actor with an animation of its own: a sword, a jug, a
  dagger. Its properties (poison, how much it heals) are in its script.
  While a thing is in a hand, the engine draws it at the **anchor point** of
  the holder's current picture; otherwise it lives on its own. Picking up,
  holding and throwing are script commands.
- **Pockets** (`dgx_ge_pockets.h`) are what a character carries besides its
  hands: a sword in its sheath, daggers in a belt. A thing in a pocket does
  nothing, so it is not an actor but a 12-byte record. The script takes
  things out and puts them away (`pocket draw HAND SWORD`, `pocket stow HAND`). When
  the player chooses a thing on the screen, the game takes it out by its place:
  `dgx_ge_pockets_draw_place`.
- **Shots** (`dgx_ge_shots.h`) are bullets and arrows. There are many of
  them and they live briefly, so they are not actors either, but records of
  16 bytes each. Where a shot is now is computed by a formula. The engine
  itself finds what a shot hits first along its path: a wall or a body.

### 2.10. A living world

All of this is needed once a game has something besides the hero and the
enemies on the screen.

- The **scene graph** (`dgx_ge_graph.h`) is the map of how scenes connect.
  It holds the scenes and their neighbors on each side, named exits ("the
  door to the cellar"), entry points and the kind of transition: a sharp
  `cut`, a `fade` through black, a `wipe`, or `seamless`, as long as the
  exit says (`ms`: a fade each half, a wipe all of it). The engine plays the
  transition on the frame: `dgx_ge_going_start(&going, &go, now)`, then
  once a tick `dgx_ge_going_play(&going, frame, now)`, which says when to
  arrive (in the dark, for a fade); where to put the hero there is the
  game's. The map can have
  rules of its own, a kind whose scripts end in `go <exit>`; several maps may share
  one ([animation-en.md, 17](animation-en.md#17-the-rules-of-a-map)). The graph names
  the events the rules are told as a scene is entered, or left by one of its sides;
  the rest the game tells. A game asks the rules so:

<!-- c -->
```c
static dgx_ge_graph_t graph; /* dgx_ge_graph_open with the blob of the graph */
static dgx_ge_actor_t rules; /* the rules of the map the hero is in; anim NULL: it has none */
static int            place; /* the scene the hero is in */

static void comes_to_map(int map, uint32_t now) /* called as the hero comes into another map */
{
    int kind;
    rules.anim = NULL;
    if (!dgx_ge_graph_map(&graph, map, NULL, &kind) || kind < 0) return;
    const dgx_ge_anim_t *level = dgx_ge_kind(&kinds, kind);
    if (level) dgx_ge_actor_start(&rules, level, 0, 0, 0, now);
}

/* An event told to the rules (-1: none, their time moved on, once a pass); true: they lead away, way says where */
static bool rules_told(int event, uint32_t now, dgx_ge_go_t *way)
{
    if (!rules.anim) return false;
    const int exit = dgx_ge_graph_rule(&rules, event, now, say, NULL);
    return exit >= 0 && dgx_ge_graph_exit(&graph, place, exit, way);
}
```

  An event of a scene entered is `dgx_ge_graph_scene_event`, of one left by a side
  `dgx_ge_graph_leave_event`. `way` goes to `dgx_ge_going_start`.
- **World objects** (`dgx_ge_world.h`) are what lies in scenes nobody is
  looking at: a dropped sword, a broken plate. What is kept is not an actor
  but a record of when and where it entered its script, and which way it
  faced (its mirror and its turn). When the hero comes
  back to the room, the game restores the actor and brings it up to "now",
  as if it had been living all along. The records are kept in a ring: when
  there is no room left, a new one takes the place of the oldest. What a
  record holds inside (a heap of things, a chest, the pockets of a guard
  left behind) lies in one of the world's **boxes**; a character leaving the
  scene goes into the world with its pockets in one call
  (`dgx_ge_world_add_holding`). Boxes follow the rule of the ring: with
  none free, the oldest record not marked to be kept gives its box up and is
  forgotten whole, so nobody comes back without the things it held.
- The **things of a room** (`dgx_ge_things.h`) are the engine's care if the game
  gives them to it. The records of the scene shown become actors, live by their
  scripts, and go back into the world when another scene is shown. A thing met by a
  hand goes into it or into the pockets, as its line `take` says, or stays when there
  is no room. A thing thrown flies, into the next room too, and lies where it has come
  to rest. What is left to the game is to say what is solid and to pass on a throw and
  an event for what a hand holds:

<!-- c -->
```c
static dgx_ge_world_t *world;  /* the records of all scenes */
static dgx_ge_things_t things; /* the things of the scene shown, as actors */

static const dgx_ge_terrain_t *ground_of(int scene, void *ctx)
{
    return scene == place ? &ground : NULL; /* the grid has the tiles of the scene shown */
}

static bool things_begin(void) /* once, after begin */
{
    world = dgx_ge_world_create(64);
    if (!world || !dgx_ge_things_create(&things, world, &kinds, THINGS)) return false;
    things.bodies  = bodies;
    things.first   = ACTORS; /* their bodies lie after those of the actors */
    things.side    = 2;      /* another than that of those who take them */
    things.terrain = ground_of;
    return true;
}

/* what those who take, use and throw say: play gives it to their dgx_ge_actor_advance in place of say */
static void hands_say(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    if (dgx_ge_things_said_held(&things, actor, what, value, at_ms, say, ctx)) return; /* a send … -held */
    if (what == DGX_GE_ANIM_RELEASE) dgx_ge_things_release(&things, actor, place, MYGAME_EVENT_THROWN, at_ms, say, ctx);
    else say(actor, what, value, at_ms, ctx);
}

static void comes_to_scene(int scene, uint32_t now)
{
    place = scene; /* here the game puts the tiles of the scene into grid and its actors into actors */
    dgx_ge_things_show(&things, scene, now);
}

static void things_drawn(dgx_ge_scene_t *scene, uint32_t now) /* a pass, after play */
{
    dgx_ge_things_play(&things, now, hands_say, NULL);
    dgx_ge_scene_actors_begin(scene);
    /* here the game adds its actors */
    dgx_ge_things_items(&things, NULL, 1, 0, scene);
}
```

  `dgx_ge_things_play` also sends the hits of all bodies in the registry, so the
  game sends none itself. A game with rooms side by side answers in `ground_of` for
  the others too, and says in `things.leaves` which room a thing has flown into;
  without it nothing leaves its scene. A thing is in the scene its point is in and
  is drawn there alone, so a big one is gone from the edge as soon as its point has
  crossed it. Of several things under a hand it takes one, the first by their places
  in `things` and not the nearest. `things.judge` may refuse a hit, so the game may
  choose another; `things.taken` hears of what was taken. A place costs about 310
  bytes on an ESP32.
- The **rooms of a map** (`dgx_ge_rooms.h`) are scenes of one size in cells, joined by
  the sides of the graph. A grid knows the cells of one scene; here are those of every
  room, and what lies past the edge of one is found in the next. A tile at the edge is
  drawn by its real neighbors, a gate closes in a room nobody looks at, and a thing
  whose floor has fallen falls after it:

<!-- c -->
```c
enum { ROOMS = 24, ROOM_COLS = 10, ROOM_ROWS = 3 };
static dgx_ge_rooms_t rooms;

static bool rooms_begin(const dgx_ge_tileset_t *tiles, const uint8_t *const *maps) /* once, after things_begin */
{
    if (!dgx_ge_rooms_create(&rooms, &graph, ROOMS, ROOM_COLS, ROOM_ROWS, false)) return false;
    rooms.grid  = (dgx_ge_grid_t){.tileset = tiles, .maps = maps, .layer_of = {0, 1}}; /* 2.6 */
    rooms.first = 1; /* the first room of a map is numbered 1 */
    if (!dgx_ge_rooms_lives(&rooms, &kinds, 16)) return false;
    dgx_ge_rooms_use(&rooms);              /* the scripts ask of these: cell at, scene shown */
    dgx_ge_rooms_touch(&rooms, NULL, NULL); /* and what their masks touch: touch, contact watch */
    things.terrain = dgx_ge_rooms_terrain; /* and the things lie on their floors, in place of ground_of */
    things.leaves  = dgx_ge_rooms_leaves;
    things.ctx     = &rooms;
    return true;
}

static void comes_to_room(int scene, dgx_ge_scene_t *into, uint32_t now) /* in place of comes_to_scene */
{
    place = scene;
    dgx_ge_scene_reset(into, 0);
    dgx_ge_rooms_show(&rooms, scene, into);
    dgx_ge_things_show(&things, scene, now);
}

static void rooms_drawn(dgx_ge_scene_t *scene, uint32_t now) /* a pass, in place of things_drawn */
{
    dgx_ge_rooms_play(&rooms, now);
    dgx_ge_rooms_fall(&rooms, &things, MYGAME_EVENT_UNFLOORED, now, hands_say, NULL);
    things_drawn(scene, now);
    dgx_ge_rooms_draw(&rooms, scene, now);
}
```

  `dgx_ge_rooms_map` takes the tiles and the modifiers of a map as they begin, and all
  changes after it are made in the memory of the rooms: by a life, by `cell put` of a
  script, by `dgx_ge_rooms_put`. `dgx_ge_rooms_save` keeps them. A cell is a number, one
  numbering for the whole map: the rooms by their numbers, each row by row.
  `dgx_ge_rooms_at` gives it by a scene, a column and a row, also ones past the edge; `dgx_ge_rooms_ground` says what is solid in a scene, for the
  bodies of the game's own actors. With `dgx_ge_rooms_touch` that ground answers `touch` and
  `contact watch` too, for the things and the actors of the map as well; in place of the
  first `NULL` a game may give a function that tells where the body of an actor is, and with `rooms.row_of`
  the row he counts as standing in for `contact watch … -row`. `rooms.solid` and `rooms.drawn` tell which tile stands
  where the map has no room, for bodies and for the picture apart. A `cell tell` of a
  script is done by `dgx_ge_rooms_said`, called in `say`. With `true` for the last word
  of `dgx_ge_rooms_create` the bottom row of the room above is seen along the top edge.

  Corners need care. The rooms are found by the sides of the graph, first across, then
  up or down. A corner that only the other way leads to is drawn, but bodies and scripts
  do not get there. Memory: 2 bytes a cell and a bit, 2 bytes a room, and about 8 bytes
  for each cell of the room shown.
- The **actors of a map** (`dgx_ge_roamers.h`) live in all its rooms at once. The things
  of a room nobody looks at are records, and the actors of the game are those of one
  scene; a floor that falls through three rooms, or a mouse on its way home, is neither.
  Each of these knows its room, stands on the ground of it, and goes on wherever the
  hero is:

<!-- c -->
```c
static dgx_ge_roamers_t roamers;

static void roamers_say(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    if (dgx_ge_rooms_said(&rooms, what, value, at_ms)) return; /* a cell tell */
    say(actor, what, value, at_ms, ctx);
}

/* what the lives of the cells say: one of them lets an actor appear */
static void cells_say(dgx_ge_rooms_t *of, int cell, dgx_ge_actor_t *life, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    (void)of, (void)cell, (void)life;
    dgx_ge_roamers_said(&roamers, what, value, at_ms, roamers_say, ctx);
}

static bool roamers_begin(void) /* once, after rooms_begin */
{
    if (!dgx_ge_roamers_create(&roamers, &rooms, &kinds, 16)) return false; /* so many at once */
    roamers.over_edges = true; /* past the edge of a room, into the next one */
    rooms.said         = cells_say;
    return true;
}

static void roamers_drawn(dgx_ge_scene_t *scene, uint32_t now) /* a pass, in place of rooms_drawn */
{
    dgx_ge_roamers_play(&roamers, now, roamers_say, NULL);
    rooms_drawn(scene, now);
    dgx_ge_roamers_items(&roamers, NULL, 1, 0, scene);
}
```

  They come by `appear` or by `dgx_ge_roamers_add`, and go by `vanish`. What they do in
  the rooms is in [animation-en.md, 15](animation-en.md#actors-that-go-through-the-rooms).
  With `over_edges` one that goes past an edge where the map has no room is lost; without
  it nobody crosses an edge but by `scene enter`. Before another map call
  `dgx_ge_roamers_clear`. One is drawn from the rooms around too, when its picture
  reaches into the room shown.

  They are for a few, and simple. They are not in the registry of bodies, so they hit
  nobody and nobody finds them. They are not saved: a game loaded has none of those that
  were on their way. Each takes about 330 bytes on an ESP32 while it lives, and nothing
  before and after.
- The **course of a game** (`dgx_ge_course.h`) puts these parts together: the graph, the
  transitions, the shows, the rules, the timers, the pockets. A game of rooms goes from
  its titles to a map, from a map to the next one, and back to the start of a map when
  the hero dies. The engine leads it by the graph, and the game says only what it alone
  knows: which cells a map has, how the hero is placed, what is to be seen:

<!-- c -->
```c
static dgx_ge_course_t course;
static dgx_ge_timers_t timers;
static dgx_ge_ticks_t  ticks;
static bool            pressed; /* the game's: a button since the last tick */

static const uint8_t *tiles_of(int map); /* the game's: the cells of all rooms of a map */

static bool map_loads(dgx_ge_course_t *of, int map, uint32_t now, void *ctx) /* a map begins */
{
    dgx_ge_things_clear(&things);
    dgx_ge_world_clear(world);
    return dgx_ge_rooms_map(&rooms, map, tiles_of(map), NULL);
}

static void hero_placed(dgx_ge_course_t *of, int scene, const dgx_ge_entry_t *entry, uint32_t now, void *ctx) /* the hero at an entry */
{
    place = scene;
    if (!entry) return;
    dgx_ge_actor_start(&actors[0], dgx_ge_kind(&kinds, MYGAME_BLOB_HERO), 0, entry->x, entry->y, now);
    actors[0].flip = entry->left;
    if (entry->arrive != 0xFF) dgx_ge_actor_event(&actors[0], entry->arrive, now, hands_say, NULL);
}

static void room_shown(dgx_ge_course_t *of, int scene, uint32_t now, void *ctx) /* after the cells of the room */
{
    dgx_ge_things_show(&things, scene, now);
}

static void tick(const dgx_ge_ticks_t *of, uint32_t now, bool seen, void *scene)
{
    if (dgx_ge_course_show(&course, now, pressed, seen)) return; /* titles are on: played and drawn */
    dgx_ge_timers_play(&timers, now);
    play(now);                                                   /* the hero and those about him */
    dgx_ge_course_play(&course, now);                            /* the rules */
    if (dgx_ge_course_going(&course, now, seen)) return;         /* the transition; it may have led to a show */
    roamers_drawn(scene, now);                                   /* the actors of the map, its cells, its things */
    if (seen) dgx_ge_scene_draw(scene);
}

static bool course_begins(dgx_ge_frame_t *frame, dgx_ge_scene_t *scene, uint32_t now) /* once, after roamers_begin */
{
    if (!dgx_ge_course_create(&course, &graph, &kinds, NULL, 0)) return false;
    if (!dgx_ge_timers_init(&timers, 8, dgx_ge_course_timer, &course)) return false;
    dgx_ge_course_rooms(&course, &rooms, &roamers, &things, scene);
    course.frame     = frame;
    course.timers    = &timers;
    course.who       = who;
    course.who_count = MYGAME_WHO_COUNT;
    course.map_who   = MYGAME_WHO_LEVEL; /* the rules of the map: send ... -to level */
    course.load      = map_loads;
    course.place     = hero_placed;
    course.shown     = room_shown;
    dgx_ge_course_begin(&course, now);   /* to the start of the graph */
    ticks = (dgx_ge_ticks_t){.period_ms = 20, .tick = tick, .ctx = scene};
    return true;
}
```

  It takes the place of `comes_to_map` and `rules_told` above. `go start` of a script of
  rules, or `dgx_ge_course_go` of the C, begins the transition. The map changes later, in
  `dgx_ge_course_going`, when nobody is in the middle of a step. The hero who has walked
  over an edge himself is told of by `dgx_ge_course_leave` and `dgx_ge_course_enter`.

  **When a map begins anew.** By an exit of the whole map (`world.exit("cave", "start", …)`:
  a death, the end of a level) and always after a show. A door, that is an exit of one
  scene, into a room of the same map changes nothing there. The rules of the map go on
  when the same map begins again, so they may count the deaths. The pockets given by
  `dgx_ge_course_pockets` are again as they were when the map began.

  **When the whole game begins anew.** By an exit marked so in the graph:
  `world.exit(titles, "play", cave, "start", "fade", new_game=True)`. The rules of the game
  begin, its timers are only those with `start="game"`, the pockets are empty. The
  variables of the game stay as they are, for the settings of the player are among them;
  what has to be reset is set by the first script of the rules. The C does the same by
  `dgx_ge_course_begin`, from the start of the graph, and by
  `dgx_ge_course_begin_at(&course, scene, entry, now)`, from any scene: for a level chosen
  in a menu, say.

  **Rules of the game's own** are actors with no picture. They are given to
  `dgx_ge_course_create` as a table:

```c
static const dgx_ge_course_rules_t rules_of[] = {
    /* the name for send -to, the kind, its script, begins with, whose its timers are */
    {MYGAME_WHO_HOUR, MYGAME_BLOB_HOUR, 0, DGX_GE_OWNER_GAME, DGX_GE_OWNER_GAME}, /* lives through all maps */
    {MYGAME_WHO_LUCK, MYGAME_BLOB_LUCK, 0, DGX_GE_OWNER_MAP, DGX_GE_OWNER_MAP},   /* anew with every map */
};
```

  What the rules say is done: sounds, `send … -to`, `go`, timers, `cell tell`,
  `cell press`, `cell clear`, `appear` of an actor of the map. The game hears it first in
  `course.said`, and does itself what only it can: opens a dialog, say. A timer that
  has gone off sends its event to those whose timers are of its owner: the game, or the
  map. Three events the game may name, and they are sent at their time: `map_event` to the
  rules of a map that has begun, `show_event` to the rules of the game after a show,
  `press_event` to the life of a cell by `cell press`.

  **Places for the kinds.** The rules are kinds as well, those of every map too, and a kind
  once taken keeps its place in `kinds` until `dgx_ge_kinds_free`. So the number given to
  `dgx_ge_kinds_init` has to be enough for the kinds and the rules of all the maps, not of
  the largest one. A place is 72 bytes on an ESP32. When there are too few, the log says so
  once, and the rules of the maps that come later do not begin.

  **Shows** are given by `dgx_ge_course_shows`: by which exit one goes on when a show is
  over, by which one when a button cuts it short, and which timer stands meanwhile.

  On an ESP32 the course takes about 470 bytes of RAM, each of the rules 270, and a
  place of the pockets 12 bytes more. The code is about 5 KB. A game that gives it no
  rooms, or no shows, has none of the code for them.
- The **ticks** (`dgx_ge_ticks.h`) are for a game whose steps are all of one length.
  `dgx_ge_ticks_frame(&ticks, now)` is called as often as the loop goes round. A pass that
  comes late plays the ticks missed one by one, each at its own moment, and draws only
  the last: a hero does not run through a wall because a room was long to draw. It
  answers `true` when there was a tick; then the loop sends the picture,
  `dgx_ge_frame_present(frame)`. When `stands` says that a dialog stops the game, the
  time of the world (`ticks.world_ms`) stands and that of the dialog (`ticks.talk_ms`)
  goes on.
- **Living cells** (`dgx_ge_cells.h`) are cells with a life of their own: a
  gate rises and falls, a plate shakes and drops, spikes spring out, a torch
  burns. What exactly they do is a script run over the cell
  ([animation-en.md, 15](animation-en.md#15-lives-of-cells)).
- **Links** (`dgx_ge_links.h`) say who sets off what: a plate underfoot
  opens a gate in another room. This is data too. Cells in links are named
  by numbers, one numbering for the whole map; for scenes from the editor
  the packer assigns them, numbering the cells of the grids of the map's
  scenes one after another, and a scene remembers the first link of each of
  its sources: a cell, a character, a zone (`dgx_ge_layout.h`).
- **Timers** (`dgx_ge_timers.h`) are events by time: once, every N ms, or
  until a deadline. A timer belongs to the game, a map, a scene or an actor.
  It can keep running whatever happens (a grenade explodes even if everyone
  has left), or be reset when the player leaves its scene (an alarm goes
  quiet once you are out of the room) or its map.
- A **chase** (`dgx_ge_chase.h`) is an enemy that follows the hero into
  neighboring scenes. Whether it sees the hero or hears him, which sides it
  passes through, how far from home it goes, when it calms down: all of
  that is data.
- **Game constants** (`dgx_ge_game.h`) are numbers the author writes: how
  many timers, how many world objects, "an hour to save the princess". The
  numbers that change as the game goes (the score, the settings) are its
  **variables**, in the same header (2.7).

### 2.11. Walking from cell to cell

`dgx_ge_walk.h` moves from the middle of one cell to the middle of the
next, as in Pac-Man, Bomberman or Snake:

- a turn pressed in advance happens at the first cell where it is
  possible;
- it does not walk into a wall but stops;
- it can leave across the edge of the grid and come out on the other side
  (a tunnel);
- it can cut corners, like the real Pac-Man.

The game says where walking is allowed. In each cell the game learns
"arrived" at the exact moment of arrival and can choose where to go next (a
ghost picks its way toward its target: `dgx_ge_walk_toward`).

A walker can be **bound to an actor** (`dgx_ge_walk_bind_t`), and then the
game writes no glue between them. The binding sits beside the actor, not in
it: 16 bytes on top of the walker, and actors that walk no grid pay
nothing. It starts from wherever the actor stands, even between two cells
(`dgx_ge_walk_bind_start`). From then on `dgx_ge_walk_bind_play` and
`dgx_ge_walk_bind_want` do three things:

- they put the actor at the walker's point at the walker's moment, with
  its velocity along the way, so it moves smoothly between frames on its
  own (on the slant while cutting a corner); at each cell it is placed
  there before the game hears "arrived";
- when the way it goes changes, they tell its script, at the moment it
  changes: the event `turn + side` (its pictures face that way) and,
  if asked, the side written into a param; when it stops, the event
  `stop`, once;
- they take its speed from a param of the actor at the middle of each
  cell, so the script decides how fast it runs (frightened, eaten).

While bound, the binding is what moves the actor: a velocity or a path
its script sets is overwritten at the next call. To let the script move it
(into a house in the maze, a jump), the game unbinds it (`actor = NULL`,
from "arrived" too) and starts the binding again later from where the
script left it.

### 2.12. Text: labels, dialogs, fonts

- A **label** (`dgx_ge_label.h`) is a line of text that stays on the screen
  all the time: the score, lives, "READY!". The game changes the text or the
  number, and the engine redraws only that place. A label keeps a copy of
  its text in `DGX_GE_LABEL_TEXT` bytes (32 by default): it holds 31 bytes,
  that is 31 Latin or 15 Cyrillic letters, and a longer text is cut between
  letters. Define the macro larger if a label needs more.
- A **text field** (`dgx_ge_text.h`) is a rectangle into which text is laid
  out by words and lines. If the text does not fit, the font is made smaller
  first. Important text scrolls; unimportant text is cut off with "...". It
  can be written in a DGX **handwritten font**: a pen writes the letters
  stroke by stroke.
- **Dialogs** (`dgx_ge_dialog.h`): who says what, the answers to choose from
  (each may appear only under a condition), what that changes in the world,
  things handed over, pages of settings. A dialog is a class in Tcl, in a file of its
  name; how to write one is in
  [animation-en.md, 18](animation-en.md#18-dialogs). Lines are translated with
  ordinary `.po` files, and the language is chosen when the pack is built. Texts are
  read in NFC (a letter and its accent as one character, the way fonts hold them), so
  a file saved decomposed on a Mac draws the same; a BOM at the start of a `.po` is
  skipped. A line can show numbers, the params of whoever says it:
  `"Sound {sound}, volume {volume}."`, or the game's variables:
  `"Score {game_var.score}"` (a line shows the one or the other, not both). A
  translation uses the same names and may put them in its own order
  (`"Громкость {volume}, звук {sound}."`); the packer refuses a name the line
  does not have. A dialog is opened and begun so:

<!-- c -->
```c
static dgx_ge_dialog_t bridge;
static dgx_ge_talk_t   talk;

static bool meets(dgx_ge_actor_t *knight, dgx_ge_actor_t *hero, uint32_t now)
{
    size_t         size;
    const uint8_t *blob = dgx_ge_pack_blob(&pack, MYGAME_BLOB_BRIDGE, &size);
    if (!blob || !dgx_ge_dialog_open(&bridge, blob, size)) return false;
    bridge.scripts = kinds.scripts; /* the scripts of its pack */
    dgx_ge_actor_t *const roles[] = {[MYGAME_BRIDGE_ROLE_KNIGHT] = knight, [MYGAME_BRIDGE_ROLE_HERO] = hero};
    dgx_ge_talk_start(&talk, &bridge, &(dgx_ge_cast_t){.roles = roles, .kinds = &kinds}, MYGAME_STYLE_TALK, now, now, say, NULL);
    return true;
}
```

  From there the talk view leads it (below). `.roles` are the actors of the roles
  after `game`, in the order of the dialog's `enum role`; NULL is nobody. `.kinds` is
  there for the kinds that show settings, and a dialog that edits a text wants
  `.fields` as well. What the script of a dialog tells the game (`signal`, `sound`, a
  variable of the game written) comes to the same `say` as from any actor, with
  `&talk.self` as the one who tells it. The talk is in the middle of its script
  then, so `say` does not begin it anew: it remembers which dialog is next, and the
  game begins that one once the call that moved the talk on is back. A dialog can **pause the
  game** while it is open (a line `pause`; a page of settings): the game asks
  `dgx_ge_talk_pauses` and does not advance the world. So a talk has two
  clocks, and every call that moves it on (`dgx_ge_talk_start`,
  `dgx_ge_talk_view_play`, `_event`, `_pointer`, `_type`) takes two moments:
  the talk's own, real time, by which its timed lines, letters and controls
  go on while the world stands; and the world's, where events for actors,
  things handed over and the conditions of answers land. The game does not
  work out how far the talk is ahead of the world. A game that never stops
  its world passes the same moment twice.
- The **talk view** (`dgx_ge_talk_view.h`) is how a dialog looks: its place
  on the screen, border, font, colors, a portrait of the speaker, letters
  appearing one by one. Such a set is called a **style**. The view draws it by
  [dgx-ui](https://github.com/jef-sure/esp32-component-dgx-ui): a tree of its
  widgets over the frame (`dgx_ge_frame_ui`), in pixels of the display, a
  point of the style the frame's scale of pixels, the game's picture under it
  going on as it does; every talk, one that pauses the game or not. A style is not
  code but data: the pack's build script describes it, and a dialog names it
  with the line `style talk`. For example:

  ```python
  pack.add_style("talk", place=(8, 6, -16, 47), font="text",
                 fill=(24, 16, 8), border=(200, 160, 80), text=(255, 240, 200),
                 appear="letters", letter_ms=35, portrait="left")
  ```

  All the fields of a style are listed at `Pack.add_style` in
  `tools/dgx_ge_pack.py`. Each answer is a row of its own: its text, wrapped
  into as many lines as it takes, the highlight under all of them, its
  control or field at the right. When the answers do not fit in the box, a
  scroll bar with a knob appears on the right; they are scrolled by the keys
  (the chosen one brought into view), by dragging them or the knob, or with
  a tap on the bar: by an end, a step; above or below the knob, a page. The
  chosen answer goes along, so it is always seen. A tap on an answer's text
  picks and takes it. Lines and answers have no length limit of their own.

  Fonts are not made larger: a font the build made for the board
  (`Pack.add_font`, `dgx_ge_fonts`) is drawn as it is. A font taken as it is
  for a frame of points, a pixel font of the game's years, is drawn a pixel of
  it a point of the frame, crisp; the game says which fonts were made for the
  display (`dgx_ge_talk_view_fonts`). A handwritten font is written at the
  heights of the style's scale, in points, the largest the text goes into.
- An **input field** is a dialog answer that edits a text of the game:
  `field "Name" name`. The packer declares the field (`Pack.add_field("name",
  16, keyboard=<layout>.json)`); the text itself belongs to the game, which
  hands it to the talk (`dgx_ge_field_t` in `dgx_ge_cast_t`). Activate on
  that line starts editing. Characters come from a keyboard one at a time
  (`dgx_ge_talk_view_type`): DGX-DI's on-screen keyboard or a real one.
  U+0008 erases, U+000A is done, U+001B cancels. While the field is edited,
  a caret blinks after the text. `dgx_ge_talk_view_editing` says where
  the field is on the screen, so the game can put the keyboard out of its
  way, and `dgx_ge_talk_view_field_font` the font the field is written in,
  for the keyboard to write in it too. On a board with touch one call a
  pass does all of it: `dgx_ge_talk_keyboard(frame, &view, &talk, layout,
  size, now, world)` opens DGX-DI's keyboard as a field is edited (the pad
  hidden, the keyboard's band covered in the frame), gives what it types to
  the talk, and closes it when the field is done; it is true while the
  keyboard is open, so the game shows its pad again after. Whatever can be typed has to be in the font: mark that font with
  `Pack.add_font(..., typed=True)` and it gets the layout's letters as well.
- **Fonts by DGX font requests** (`Pack.add_font`, `dgx_ge_fonts`). The game
  says which fonts it needs ("text, 12 points, monospaced", "DGX's
  handwritten font as it is"); the packer writes this beside the pack as DGX
  font requests, together with the letters the pack prints, and the game's
  build hands them to DGX (`dgx_ge_fonts(assets/<game>.fonts)` in
  `main/CMakeLists.txt`). DGX picks a face from the computer's fonts by a
  rules file and renders it at the right size for the board, including four
  times larger for a big display; the host makes the same fonts from the
  same file (`dgx_fonts.py build`). The game's font table goes by name: the
  pack header gives `<PREFIX>_FONTS(X)`, and a DGX font is the constant
  `dgx_font_<name>`, given as `&dgx_font_<name>` (DGX 0.12). A font file of
  C that the game keeps itself, made by font2c before DGX 0.12.1, does not
  build with DGX 0.12.1: `python3 <dgx>/font2c/dgx_fonts.py upgrade
  <file>.c` rewrites it in place, its font a constant. A request is of three
  kinds:

  ```python
  # made from a font of the computer: 12 points of the frame, monospaced
  pack.add_font("text", points=12, mono=True)
  # the same, from a family or from a font file of your own
  pack.add_font("title", points=20, family="DejaVu Serif*")
  pack.add_font("logo", points=20, source="fonts/MyFace.ttf")
  # a ready DGX font as it is: the handwriting pen
  pack.add_font("hand", dgx="font0ss")
  # the game's own pixel font as it is (.c), only digits and a colon
  pack.add_font("time", file="main/fonts/PxCgaThin8.c", letters="0123456789:", texts=False)
  ```

  Which faces of the computer may be taken, and from what size, the game's
  rules file says (`fonts.rules`): its `allow` lines in the order of
  liking.

### 2.13. Shows

A **show** (`dgx_ge_show.h`) is a scene that plays by itself: the titles,
the story before the game, the ending. It is a backdrop of pictures, actors
with their own scripts, and the **director's cues**: "at 2500 ms, an event
for such-and-such actor". The last cue is the end. A button can cut the
show short. In a game whose course is the engine's care (2.10), shows are scenes of the
graph, and the exits lead through them.

### 2.14. Input and menus

Input is handled in three layers:

- the **board** reads the hardware: buttons, a gamepad, a touchscreen, or
  the keyboard and mouse on a computer;
- the **engine** keeps track of what is pressed and notices presses and
  releases itself;
- the **game** decides what a button means: a jump, the next line of a
  dialog, a menu item.

The engine itself does not read hardware. Button and touch drivers are part
of the board, which is to say of your game (section 2.17).

#### Buttons

`dgx_ge_input_t` keeps three sets of buttons:

- `held`: pressed now;
- `pressed`: pressed since the last time;
- `released`: released since the last time.

Each button is a bit. The layout is that of an ordinary gamepad (SDL and
browsers name them the same way): the d-pad gives the arrows, then `A`
(also `ACTION`), `B`, `X`, `Y`, `START`, `SELECT` (also `BACK`), `HOME`, the
shoulder buttons `LB` and `RB`, the triggers `LT` and `RT`, and the stick
presses `L3` and `R3`. A game that needs only the arrows and a couple of
buttons is not bothered by the rest. The word is 32 bits wide, and the game
can use the free bits for buttons of its own.

Binding buttons means building the mask of pressed buttons each time and
handing it to the engine. For example, buttons on the board's pins that
connect to ground:

```c
uint32_t game_buttons(void)
{
    uint32_t held = 0;
    if (!gpio_get_level(PIN_LEFT))  held |= DGX_GE_KEY_LEFT;
    if (!gpio_get_level(PIN_RIGHT)) held |= DGX_GE_KEY_RIGHT;
    if (!gpio_get_level(PIN_JUMP))  held |= DGX_GE_KEY_UP;
    if (!gpio_get_level(PIN_FIRE))  held |= DGX_GE_KEY_ACTION;
    return held;
}

/* in the game loop */
dgx_ge_input_update(&input, game_buttons());
if (input.pressed & DGX_GE_KEY_UP) ...       /* just pressed */
if (input.held & DGX_GE_KEY_RIGHT) ...       /* held down */
```

On a board of jef-sure/boards the buttons are the board's, each found by
the name of a gamepad's button, and `dgx_ge_key_named` gives the bit of a
name (section 2.17).

The engine does not care where the mask came from: the board's pins, a
gamepad, a keyboard on the computer, or a **scenario**, a list of "from
this moment on, these are pressed" (`dgx_ge_input_scripted`). A scenario is
useful for demos, tests and a game that plays itself while nothing is
connected to the board.

#### Sticks and triggers

With a real joystick, not only the direction matters but also how far it
is tilted: tilt it a little and the hero walks, push it all the way and he
runs. These are **axes**, separate from the buttons:

- `DGX_GE_AXIS_LX`, `LY`, `RX`, `RY`: two sticks, from −32767 to 32767, 0 at
  the center, y pointing down as in the scene;
- `DGX_GE_AXIS_LT`, `RT`: the triggers, from 0 to 32767.

The board hands the axes over already **calibrated**: the center at zero,
the full travel at the full scale. How that was obtained (an ADC, a
microcontroller in the joystick, Bluetooth) does not matter to the engine.
The axes must be handed over before the buttons:

```c
int16_t axes[DGX_GE_AXES] = {lx, ly, rx, ry, lt, rt};   /* as the board read them */
dgx_ge_input_axes(&input, axes);
dgx_ge_input_update(&input, game_buttons());
```

The engine takes off the **dead zone**: a small tilt around the center that
counts as zero, because otherwise a stick at rest drifts a little. For a
stick the zone is round, over both axes together; otherwise the stick would
stick along the diagonals. Past its edge the reading starts again from zero,
without a jump. By default it is about 8 %; the game can set its own
(`input.dead`): aiming wants a smaller one, menus a larger one.

Axes and buttons can be joined by a bridge (`input.bridge`, flags):

- `DGX_GE_BRIDGE_STICK_KEYS`: the left stick pushed past halfway presses
  the arrows. Then menus, dialogs and games made for buttons work with the
  stick. An arrow is released a little before the point where it was
  pressed, so that it does not chatter at the edge;
- `DGX_GE_BRIDGE_TRIGGER_KEYS`: the triggers pressed past halfway press `LT`
  and `RT`;
- `DGX_GE_BRIDGE_KEYS_STICK`: the arrows push the left stick all the way
  while the stick itself is at rest. Then a game made for the stick can be
  played from a keyboard, and a demo can be recorded as a button scenario.

A script reads an axis itself, from −1 to 1 (a trigger from 0 to 1):

<!-- steps -->
```tcl
velocity [expr {[key axis lx] * 120}] 0              ;# the further the tilt, the faster
steer seek 120 60 [key axis lx] [key axis ly]        ;# smooth speeding up and turning after the stick
```

The game says once which input the scripts see:
`dgx_ge_expr_input = &input;`. A `dgx_ge_input_t` is one player: for a
second gamepad you set up a second one.

The buttons are read in scripts the same way: `[key held up]`, `[key fresh up]`
(held and not used by a move yet), `[key pressed up]` (just pressed), with `fwd`
and `back` for the arrows ahead of the actor and behind it. What the buttons
make of a hero, once a tick, can be in the script too: a method of its own, which
the line `keys` gives to the scripts it is for, run by
`dgx_ge_actor_control(&actor, &input, now, say, ctx)`. A button that began a move
counts again only once let go (`key use` in a script, `dgx_ge_input_use` from C).
How it is written: [animation-en.md, 8](animation-en.md#8-buttons).

#### Touch and mouse

The **pointer** is a single point: where it is on the display (in pixels)
and whether it is pressed. The board reads the touchscreen or the mouse and
hands that to the engine:

```c
dgx_ge_input_pointer(&input, x, y, down);   /* the engine finds presses and releases itself */
```

A touchscreen driver usually also has to **calibrate** the touch and
**rotate** it the same way the display is rotated. Then x and y match the
pixels the player sees. To find out which scene point is under the finger,
there is `dgx_ge_scene_point_at` (section 2.5).

The pointer is for menus, dialogs, an inventory. On-screen buttons over the
picture, as on a tablet, are neither the pointer nor the game's business: a
touch on such a button is taken by the platform before the game sees it,
and reaches the engine as a pressed button, an axis or a character. The
game gets the same input as from a gamepad (Part 4, "What's not ready yet").

#### Buttons in dialogs and menus

Dialogs and menus understand not buttons but **interface events**
(`dgx_ge_ui_t`):

| Event | What it does |
| --- | --- |
| `DGX_GE_UI_NEXT`, `DGX_GE_UI_PREV` | the next or previous choice or item |
| `DGX_GE_UI_MORE`, `DGX_GE_UI_LESS` | more or less on a slider or a switch |
| `DGX_GE_UI_ACTIVATE` | choose, go on |
| `DGX_GE_UI_BACK` | go back |

Which button means what is up to the game. For example:

```c
/* now_ms: the talk's own time; world_ms: the world's (the same moment when nothing stops the world) */
if (input.pressed & DGX_GE_KEY_DOWN)   dgx_ge_talk_view_event(&view, &talk, DGX_GE_UI_NEXT, now_ms, world_ms);
if (input.pressed & DGX_GE_KEY_UP)     dgx_ge_talk_view_event(&view, &talk, DGX_GE_UI_PREV, now_ms, world_ms);
if (input.pressed & DGX_GE_KEY_ACTION) dgx_ge_talk_view_event(&view, &talk, DGX_GE_UI_ACTIVATE, now_ms, world_ms);
dgx_ge_talk_view_pointer(&view, &talk, &input.pointer, now_ms, world_ms);   /* a touch on a line or an answer */
```

Menus and settings of the game's own are made of the widgets of
[dgx-ui](https://github.com/jef-sure/esp32-component-dgx-ui), which the
talks are drawn by: a tree of the game's given to the frame
(`dgx_ge_frame_ui`) while no talk is shown (the frame holds one tree), and
given the keys (`dgx_ui_key`) and the finger (`dgx_ui_pointer`) the same
way. The engine has no widgets of its own.

#### Buttons and the hero

How the buttons control the hero is written by the game: "arrow pressed,
the hero is standing: send the event `run`". What happens next is decided
by the transition matrix of his animation (section 2.7). The conditions
("can he jump right now") are checked by the game too, and the event is
sent only when he can.

One press must not act twice. If "up" closed the inventory, the hero must
not jump in the same instant, and the button that turned past the last line
of a dialog must not swing the sword. To prevent that, a button a menu has
already taken is **spent**:

```c
if (talking) {
    if (input.pressed & DGX_GE_KEY_ACTION) dgx_ge_talk_view_event(&view, &talk, DGX_GE_UI_ACTIVATE, now_ms, world_ms);
    dgx_ge_input_spend(&input, input.pressed);   /* everything pressed went into the talk */
}
```

A spent button shows up in none of `held`, `pressed` and `released` until
it is let go. Pressed again, it works as usual.

### 2.15. Saving the game

`dgx_ge_save.h` turns the state of the world into bytes that are the same
on any machine. Each part of the engine writes and reads its own chunk (the
world, cells, timers, pockets), and the game writes its own:

```c
dgx_ge_save_t s;
dgx_ge_save_begin(&s, buffer, capacity, dgx_ge_pack_id(pack), now_ms);
dgx_ge_save_chunk(&s, "GAME"); dgx_ge_save_u8(&s, level); dgx_ge_save_chunk_end(&s);
dgx_ge_world_save(world, &s);
size_t n = dgx_ge_save_end(&s);  /* 0: it did not fit */
```

A save remembers the fingerprint of the data it was made with
(`dgx_ge_pack_id`, a CRC-32 of what the pack holds, written by the packer): after
flashing a pack with other data, an old save will not open. The same data packed
again keep the fingerprint, and the saves. Loading is all
or nothing: a part first checks its chunk (counts, numbers, kinds), then
takes it, and if it refuses, stays as it was. `dgx_ge_*_load_check` only
checks, so the game can check every chunk before changing anything:

```c
dgx_ge_load_t l;
uint32_t saved_ms;
if (dgx_ge_load_open(&l, bytes, n, dgx_ge_pack_id(pack), &saved_ms) &&
    dgx_ge_world_load_check(world, &l) && dgx_ge_timers_load_check(&timers, &l)) {
    /* the scene we are going to, and what was saved on top of it */
    dgx_ge_world_load(world, &l, now_ms - saved_ms);
    dgx_ge_timers_load(&timers, &l, now_ms - saved_ms);
}
```

On loading, all times are shifted, and the game goes on as if no time had
passed. Params are numbers to the engine and are not shifted: a game that
keeps a moment of `now` in a param goes on with its clock from the saved
one. A save of an older version, whose params were of 16 bits, is read as
it was made; so is one from before the turn was kept (version 3): its
things faced as they were saved, unturned. The game's variables have a chunk of their own, `VARS`
(`dgx_ge_vars_save`, `dgx_ge_vars_load`, `dgx_ge_vars_load_check`): a save
without it (made before the game had variables) or with another number of
them is refused for them, and they stay as they were. Which variables a game
keeps where is its own choice: its settings, say, it may keep apart from
its saves, so that loading a game does not bring back the sound of that day.
Where the bytes go (a file, the board's memory) is up to the game.

The parts of the engine a game keeps can go in one call: `dgx_ge_state_t`
names them (the world, the cells, the timers, the variables, up to four
pockets, each with its own tag; NULL is not kept), and
`dgx_ge_state_save`, `dgx_ge_state_load_check`, `dgx_ge_state_load` do for
all of them what the calls of each do. The load checks every part first and
takes all or none. The game's own chunk stays the game's:

```c
const dgx_ge_state_t state = {.world = world, .cells = &cells, .timers = &timers, .vars = &vars,
                              .pockets = {{hero_pockets, "HERO"}}};
dgx_ge_state_save(&state, &s);                                   /* after the game's own chunk */
...
if (dgx_ge_load_open(&l, bytes, n, dgx_ge_pack_id(pack), &saved_ms) && dgx_ge_load_chunk(&l, "GAME") &&
    dgx_ge_state_load_check(&state, &l)) {
    /* the scene we are going to, then what was saved on top of it */
    dgx_ge_state_load(&state, &l, now_ms - saved_ms);
}
```
It is best to save at the boundary between scenes: on entering a level, at
a checkpoint.

With the course of a game (2.10) that moment is `course.keep`: a new map has begun and
all of it is as it begins. `dgx_ge_course_save` writes the map and the way into it,
beside the state of the engine; `dgx_ge_course_load` checks both, begins that map and
lays the state over it:

```c
dgx_ge_course_save(&course, &s);                                 /* in keep, after the game's own chunk */
dgx_ge_state_save(&state, &s);
...
if (dgx_ge_load_open(&l, bytes, n, dgx_ge_pack_id(pack), &saved_ms))
    dgx_ge_course_load(&course, &state, &l, saved_ms, now_ms);   /* false: refused, the titles go on */
```

### 2.16. Sound

A sound is a number in the pack. The `sound` command in a script reaches
the game, and the game passes it to an output (`fm_synth_output_t`: `play`,
`stop` and the same for music). Usually the output is a mixer: the pack's
sounds play on voices, the music beside them, and a task of the board sends
their sum to the speaker. A game with sound hardware of its own (a buzzer, a
DAC) has its own `play` and `stop`.

The output, the mixer and the music by notes are not the engine's own. They
are the component
[fm-synthesizer](https://github.com/jef-sure/esp32-component-fm-synthesizer),
which comes with the engine as DGX does and serves programs that are no
games as well. Its main part is an FM synthesizer modelled on the OPL2, the
chip of the AdLib card; there are two simpler ones, `chip` and `nes`. This
section is about what the engine adds: sounds and music as data of the pack
and as words of the scripts. The rest is in the component's own documents:

- [Music by notes](https://github.com/jef-sure/esp32-component-fm-synthesizer/blob/main/docs/music-en.md):
  the language, the three synthesizers, the instruments and their ready sets;
- [The API](https://github.com/jef-sure/esp32-component-fm-synthesizer/blob/main/docs/api-en.md):
  the output, the mixer, its volumes and its lock, a song played alone, in a
  browser too, and what it all costs in memory and time.

#### Sounds and music in the pack

A recorded sound is a WAV file or samples a script made:
`Pack.add_sound(name, wav=…)`. It is kept as IMA ADPCM or 8 bits, mono or
stereo. Its number is its place in the order they were added, and the header
names it `<PREFIX>_SOUND_<NAME>`.

Music is not a recording but notes, a text in MML, the language in which
music was written for home computers and consoles: `Pack.add_music(name,
text)`, `<PREFIX>_MUSIC_<NAME>` in the header. The packer turns the text
into a small song, so a melody minutes long takes a few kilobytes, and the
mixer plays its notes as they come. Two channels:

```
#synth fm
#set msx-music
A t110 o4 l8 @piano c e g > c < g e c4
B o2 l4 @acoustic-bass c g c g
```

A document of the editor lists its sounds under `sounds` and its musics
under `music`. The packer takes what each of them is made of from the files
beside the document:

| File | What it is |
| --- | --- |
| `sounds/<name>.wav` | the recording of a sound |
| `music/<name>.mml` | the notes of a music |
| `music/sets/<name>.mml` | a set of instruments of the project, which a song takes by `#set <name>` |

A name with no file is a name and a number only. The scripts and the C know
it, and it plays nothing until the pack's script gives it samples or notes
([workflow-en.md, 2.3](workflow-en.md#23-both-a-document-and-a-script)). A
mistake in the notes stops the packer with the file, the line and the column.

**Whose sound a song has.** A song may name its synthesizer in its head,
`#synth nes`. One that does not is played by the project's: `"synth": "chip"`
in the document, `Pack.set_music_synth("chip")` or, for one music,
`add_music(name, text, synth="chip")`. With nothing said anywhere it is `fm`.
Instruments come from the song itself, from the project's sets
(`music/sets/`, `Pack.add_music_set(name, text)`) and from the ready sets of
fm-synthesizer, `msx-music` and `chip`; a project's set goes before a ready
one of the same name.

The firmware carries only the synthesizers its build names, in
`main/CMakeLists.txt` after `idf_component_register`, for the boards and the
computer alike:

```cmake
fm_synth_use(chip fm)
```

Not said, it is FM alone. A song of a synthesizer left out plays nothing, as
if it had ended at once, and the log says so once.

Samples and songs lie together in the blob `SOUNDS`, or in a file of their
own (`write(…, sounds_path=…)`), so a board without sound can do without
them. The packer makes them with the tools of fm-synthesizer; where it looks
for the component is told in
[workflow-en.md, 2.1](workflow-en.md#21-a-script-of-your-own).

#### Sounds and music in scripts

```
sound 0                          ;# the pack's first sound
music play theme                 ;# this music, at once
music play theme -fade 500       ;# the one playing dies away in 500 ms, then theme comes in as long
music volume 30 -fade 500        ;# the music down to 30 percent, over 500 ms
music stop
```

They reach the game as everything a script says does, in its `say`, and
`dgx_ge_anim_said_sound(&sound, what, value)` hands them all to the output
([animation-en.md, 13](animation-en.md#13-what-the-game-hears)). In C the
same is said to the output directly: `fm_synth_output_play(&sound, n)`,
`fm_synth_output_music(&sound, n, fade_ms)`.

One music plays at a time, and it has a place of its own: a sound never
takes it. The same music asked for again goes on and does not start anew,
so entering a scene that names the music already playing changes nothing. A
scene names its music and the time of the fade in the editor (500 ms unless
it says), and `dgx_ge_layout_music` asks it of the output as the game enters
the scene (2.5). A music goes round from its mark `$`, or ends after its last
note.

In a script `[music playing]` is the number of the music playing now, −1
when none plays. So a script waits for a music to end by itself:

```
while {[music playing] >= 0} {frame TITLE 100}
```

For that the game says once whose music the scripts see: `dgx_ge_expr_sound =
&sound`.

`music volume` is the game's own design: a quiet scene, the music lower
under a talk or a boss's roar. It holds for the musics after, and `music
volume 100 -fade 500` brings the music back. The player's settings are
apart from it: the volume of the effects, that of the music and that of
everything are functions of the mixer
([Volumes](https://github.com/jef-sure/esp32-component-fm-synthesizer/blob/main/docs/api-en.md#volumes)).

#### The sound of a board

On a board of jef-sure/boards (section 2.17) the sound starts with one call,
where the board has one:

```c
#include "fm_synth_freertos.h"

static fm_synth_mixer_t  mixer;  /* they stay where they are as long as the firmware runs */
static fm_synth_sounds_t sounds;
static fm_synth_output_t sound;

size_t         size;
const uint8_t *blob = dgx_ge_pack_blob(&pack, MYGAME_BLOB_SOUNDS, &size);
board_sound_t  speaker;
if (board_sound_init(&speaker))
    sound = fm_synth_output_open(&mixer, &sounds, blob, size, dgx_ge_game_value(&game, MYGAME_GAME_VOICES, 4), speaker.rate,
                                 speaker.mixer_volume ? speaker.mixer_volume * 255 / 100 : 32, board_sound_start);
```

It opens the sounds of the pack, makes a mixer of that many voices at the
board's rate and starts the board's task, which takes its samples from the
mixer. How many voices sound at once is the game's choice, here a constant
of the game.

The volume is the board's level in percent of full scale (`mixer_volume`),
and the game's own, here 32 of 255, where the board tells none. The board's
level is the one the person chose last, which the game keeps by
`board_sound_volume_keep(percent)` when the player changes it, else the
level of the board's speaker.

On a board without sound, or with no blob, `sound` stays empty, and
`fm_synth_output_play` on it does nothing, so the game needs no checks of its
own. Nor does it need a lock: the task takes samples while the game starts
and stops sounds, and the mixer keeps the two apart
([The lock](https://github.com/jef-sure/esp32-component-fm-synthesizer/blob/main/docs/api-en.md#the-lock)).

### 2.17. The board

The engine itself knows nothing about boards. Screens and chips differ a
great deal, so the game sets up the hardware (display, touch, sound) and
gives the engine a DGX screen. The boards are
[jef-sure/boards](https://github.com/jef-sure/esp32-component-boards)'s: a
board is described there once, as data, and the component sets up what it
has: the display as a screen of DGX, the touch as DGX-DI's pointer,
calibrated, the sound, the buttons. A game asks for them by kind
(`boards.h`, `boards_dgx.h`, `boards_dgx_di.h`), never by the name of a
board, so one `main.c` builds for every board, and for the computer, the
board `host_<board>` ([host-en.md](host-en.md)). The game takes both components in
its `main`:

```sh
idf.py add-dependency "jef-sure/dgx-ge"
idf.py add-dependency "jef-sure/boards^0.2.11"
```

The boards of a project are chosen once, by `tools/board_select.py` of
jef-sure/boards. For each board it writes `sdkconfig.defaults.<board>` (the
board's chip, its revision, memory and flash, and the line that chooses the
board) and a preset in `CMakePresets.json`, which builds the board in
`build/<board>`:

```sh
python3 <boards>/tools/board_select.py cyd_s028r jc8012p4a1c .   # <boards>: a checkout, or managed_components/jef-sure__boards
idf.py build                                                     # the current board, the first named
idf.py --preset jc8012p4a1c build                                # another
```

ESP-IDF 5 doesn't read the presets: `idf.py -B build/<board> -D
SDKCONFIG=build/<board>/sdkconfig -D BOARD=<board> build`. Either way the
project's `CMakeLists.txt` takes the board's file, then the game's own
(`sdkconfig.defaults`: the partition table, the optimization, the FreeRTOS
tick), a later one over an earlier, before `project.cmake`:

```cmake
set(BOARD "" CACHE STRING "a board of this project: its file sdkconfig.defaults.<board>")
if(NOT SDKCONFIG_DEFAULTS AND BOARD)
	set(SDKCONFIG_DEFAULTS "sdkconfig.defaults.${BOARD};sdkconfig.defaults")
endif()
```

`examples/hello` has the whole of it, with the two lines the computer needs
(host-en.md, section 4).

Why the board needs these settings. DGX builds only what the project's
`sdkconfig` turns on. The engine turns on what it needs of DGX itself, the
virtual screens (`CONFIG_DGX_ENABLE_VSCREEN`, by its `Kconfig`), and
jef-sure/boards the board's display, its bus and driver, and the PSRAM a
large display holds its frame buffers in. On the ESP32-P4 the revision of
the chip matters too: a firmware for revision 3 does not start on a chip
below 3, nor the other way round, and the clocks of the CPU and the PSRAM
follow it. `board_select.py` takes the revision the board's data names (my
7″ has 1.3, my 10″ 3.2) and `--revision` another.

The display:

```c
board_display_t display;
if (!board_display_init(&display)) return;
dgx_screen_t              *lcd   = board_dgx_screen(&display);
const dgx_bus_protocols_t *bus   = board_dgx_bus(&display);
dgx_ge_frame_t            *frame = dgx_ge_frame_fit(lcd, 320, 200, 0, bus && bus->bus_type == DGX_BUS_DSI ? 128 * 1024 : 0);
```

`display.mm_w` and `display.mm_h` are its size in millimetres, for the
fonts and the touch. The band is the game's: a panel of MIPI-DSI keeps its
picture in memory and takes the frame 128 KB at a time, as the Guition
boards were measured; a panel on a bus (SPI, QSPI) a strip a row. A game
that turns the display round (`board_display_orientation`) turns the touch
with it.

A board with a touch screen gives its touch panel as DGX-DI's pointer,
calibrated. What the game does with it is the engine's and the same on
every board (`dgx_ge_input_di.h`, `src/dgx_ge_di.c`, which the game
compiles through `dgx_ge_di.cmake`):

```cmake
include(${CMAKE_CURRENT_LIST_DIR}/../managed_components/jef-sure__dgx-ge/dgx_ge_di.cmake)
idf_component_register(SRCS "main.c" ${DGX_GE_DI_SRCS} INCLUDE_DIRS "." PRIV_REQUIRES nvs_flash esp_timer)
```

```c
#if CONFIG_BOARD_TOUCH
    board_touch_t touch;
    pointing = board_touch_start(&display, &touch) && dgx_ge_di_start(board_dgx_di_pointer(&touch), display.mm_w, display.mm_h);
#endif
```

`dgx_ge_di_start` takes it, `dgx_ge_di_read` reads it once a pass and
hands out the fingers (the on-screen keyboard's first, then the gamepad's,
the first of the rest is the game's), and DGX-DI's on-screen gamepad and
keyboard are `dgx_ge_pad_*` and `dgx_ge_keyboard_*`. When the game turns
the display round it calls `dgx_ge_di_turned` as well, so the gamepad is
made anew for the turned display. The keyboard draws itself straight onto
the display, in a band at the bottom or the top, so while it is open the
game's frame must not draw there: `dgx_ge_frame_cover(frame, band)` covers
those pixels, and once it is closed the frame redraws them. A board without
touch (`CONFIG_BOARD_TOUCH` is 0) has no DGX-DI at all, jef-sure/boards
brings it only for a touch: the engine's functions are there with nothing
behind them, and the code that names DGX-DI's own goes under `#if
CONFIG_BOARD_TOUCH`, as above.

A board's buttons have names (`board_button_name`, `board_button_find`),
and those that control a program have the names of a gamepad's: `up`,
`down`, `left`, `right`, `a`, `b`, `start`, `select`. `dgx_ge_key_named`
gives each its bit, and `dgx_ge_board_keys` (`dgx_ge_board.h`, compiled
with the touch by `dgx_ge_di.cmake` when the game has jef-sure/boards) reads
them all, so the buttons of any board become the game's with no table of
its own; a button of no such name (BOOT) gives what the game says:

```c
dgx_ge_input_update(&input, dgx_ge_board_keys(DGX_GE_KEY_A) | dgx_ge_pad_buttons());  /* BOOT as A; 0: not the game's */
```

Most boards have only BOOT, and a game takes its arrows from the gamepad on
the display (`dgx_ge_pad_buttons`), shown where the board has no arrows of
its own (`dgx_ge_board_key_set()`, the keys it has buttons for, lacks
`DGX_GE_KEY_LEFT`). On the computer the buttons are
its keys ([host-en.md](host-en.md), section 5).

**The end of a pass of the loop.** `dgx_ge_pace(t0, period_us)` waits for
what is left of the period since `t0`, the `esp_timer_get_time()` taken at
the start of the pass, and in any case gives up the processor for at least
one tick, even when the pass took longer than the period. On a board the
other tasks need that tick (and so does the task watchdog); on the computer
the tick is when the window is shown and the input read. A late pass is not
made up: the game moves by time. It is in `dgx_ge_pace.h` and works the
same on every board and on the computer.

**What the game keeps over a restart.** A number or two (the best score, a
count) go into NVS. On the computer it is ESP-IDF's own NVS, on a flash
kept in `build/host_<board>/flash.bin` between runs ([host-en.md](host-en.md),
section 5). The game's component needs
`nvs_flash` among its requirements.

```c
esp_err_t e = nvs_flash_init();   /* a partition of another layout, or full: erased, and up again */
if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) e = nvs_flash_erase() == ESP_OK ? nvs_flash_init() : e;
nvs_handle_t h;
if (e == ESP_OK && nvs_open("mygame", NVS_READONLY, &h) == ESP_OK) {
    if (nvs_get_u32(h, "best", &best) != ESP_OK) best = 0;   /* nothing kept yet */
    nvs_close(h);
}
/* … later, only when the number has changed: flash wears out */
if (nvs_open("mygame", NVS_READWRITE, &h) == ESP_OK) {
    nvs_set_u32(h, "best", best);
    nvs_commit(h);
    nvs_close(h);
}
```

NVS that stays up holds some 2.4 KB of RAM the whole time. A game short of
memory brings it up only for a read or a write and lets it go afterwards
(`nvs_flash_deinit`). A whole saved game (section 2.15) goes in the same
way, as a blob (`nvs_set_blob`, `nvs_get_blob`).

The frame's scale, the fonts, the sounds and whatever the game stores are
not the board's business: the game sets them. A board jef-sure/boards does
not know is described in the project itself, as data, and `board_select.py`
takes it as one of its own (a board of the program,
`components/local-boards/boards/<board>/board.json`; its docs). A game with
hardware of its own sets up its DGX screen itself and gives it to the
engine: the engine does not depend on jef-sure/boards.

### 2.18. The whole game loop

The main loop looks roughly like this:

```c
for (;;) {
    const int64_t  t0  = esp_timer_get_time();
    const uint32_t now = (uint32_t)(t0 / 1000);
    dgx_ge_input_update(&input, game_buttons());

    /* first the steps whose time has come, then the decisions by the buttons and the world:
       the logic looks at the hero where he has already got to */
    dgx_ge_actor_advance(&hero, now, say, &game);
    game_control(&game, &input, now);

    /* what is visible: this frame's actors */
    dgx_ge_scene_actors_begin(scene);
    dgx_ge_scene_show_actor(scene, &hero, LAYER_ACTORS, &pack, map_of, &hero_picture);

    dgx_ge_scene_render(scene);       /* draw what changed and send it */
    dgx_ge_pace(t0, 20000);           /* the rest of 20 ms, and a tick at least */
}
```

The actors' time is real time, so how often the loop runs does not change
how fast they move. A pass every 20 ms is enough: the picture changes at
most 50 times a second, and the rest of the time goes to the board's other
tasks. `dgx_ge_pace` (section 2.17) waits for the rest of the period and
always gives up at least one tick. A game whose steps are all of one length calls
`dgx_ge_ticks_frame` here (2.10).

---

## Part 3. Try it

### What you need

- A computer with Linux (other systems should work too, but it has been
  tested on Linux).
- **ESP-IDF** 5.5 or newer, the build environment for the ESP32
  (jef-sure/boards needs 5.5). I build the engine, the boards and the game
  it was checked on with 6.0.
- **Python 3** and Pillow, to build the pack.
- For fonts made for a board: a C compiler for the computer, FreeType
  (`libfreetype-dev`, `pkg-config`) and fontconfig. A game without fonts of
  its own does not need these.
- For a game on the computer: SDL2 for development (`libsdl2-dev`).
- A board with an ESP32 and a screen DGX supports. You do not need one to
  start: a game can be made on the computer (below).

### First on the computer, without a board

A game can be built for the computer without changing its code: the same
`main.c`, the same pack, the same fonts, with the computer in place of a
board. jef-sure/boards has a board for that, `host_<board>`: ESP-IDF builds the
project for its `linux` target, a window of DGX shows a board's display,
the mouse is a finger, the sound goes through SDL. It needs Linux, SDL2 for
development and two lines in the project's `CMakeLists.txt`; the example
`examples/hello` builds for it as for its boards (`idf.py --preset
host_jc8012p4a1c build`). The same build runs a game with nobody at the computer, for a
check before a commit or a picture for the docs.

All of it, from what to install to what goes wrong, is in its own
document, [host-en.md](host-en.md).

### Your own project

The whole way, from the data of a game, whatever made them, to the game on
a board, step by step and with what each step gives, is in its own
document, [workflow-en.md](workflow-en.md). In short:

1. Add the engine to your ESP-IDF project from the registry:
   `idf.py add-dependency "jef-sure/dgx-ge"`. It lands in
   `managed_components/jef-sure__dgx-ge`, `main` requires it by itself, and
   DGX (`jef-sure/dgx`) and the sound (`jef-sure/fm-synthesizer`) come along
   as its dependencies.
2. Write a Python script that builds the pack (`Pack`, section 2.2). How to
   write each kind of data is described at the start of
   `tools/dgx_ge_pack.py`. Every kind at once, from pictures to dialogs,
   goes into the engine's test pack, `test/host/make_test_pack.py` in the
   repository. It is a test, not a game, but it serves well as a reference.
   Data an editor or a generator wrote as a document of the format
   "dgx-ge-sprites" go in with one call, `Pack.add_sprites`
   (`test/host/test_sprites.py` and `test_scenes.py` show such documents).
3. In `main/CMakeLists.txt`, after `idf_component_register`, call
   `dgx_ge_embed_pack`, which puts the pack into the firmware, and
   `dgx_ge_params_of_pack`. The second learns from the pack header how many params
   each actor has to keep, and which commands the scripts call:

   ```cmake
   dgx_ge_embed_pack(assets/mygame.pack)
   dgx_ge_params_of_pack(assets/mygame_pack.h)
   ```

   Scripts want a larger stack of `app_main` than ESP-IDF gives,
   `CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192` in `sdkconfig.defaults`
   ([workflow-en.md, 6](workflow-en.md#the-scripts-in-the-firmware)).

   Forget `dgx_ge_params_of_pack`, and the header stops the build with an error that
   names it, as soon as an actor of the pack needs more params than the
   engine keeps by default.

   Beside it, say how many `now` events the game may send to an actor from
   that actor's own step (in its `say`): they wait in a queue and are taken
   in turn ([animation-en.md, 7](animation-en.md#7-events)). The engine's
   default is 4; saying it shows where this setting lives:

   ```cmake
   dgx_ge_now_events(4)
   ```

   It sets `DGX_GE_ANIM_NOW_EVENTS` for the whole build, the engine's code
   and the game's alike, since the size of an actor depends on it: each
   place takes 2 bytes in every actor. Any whole number from 1 to 255, said
   once; not said, it is 4. The computer builds from the same
   `CMakeLists.txt` and takes the same value.

   A game with music says which synthesizers its firmware carries (2.16):
   those its songs play on, one or more of `chip`, `nes`, `fm`. Not said, FM
   alone; saying it shows where it lives:

   ```cmake
   fm_synth_use(fm)
   ```

   Said once, it holds for the whole build; the ones left out are not in the
   flash.

4. If the game has named its fonts (`Pack.add_font`),
   hand their requests to DGX in the same `main/CMakeLists.txt`: `dgx_ge_fonts(assets/mygame.fonts)`,
   `dgx_fonts_board`, `dgx_fonts_scale`, `dgx_fonts_rules` (section 2.12).
5. Choose the boards: `jef-sure/boards` in `main`, its
   `tools/board_select.py <board> .` once, and the display, the touch and
   the sound by kind in `main.c` (section 2.17). For a board it doesn't
   know, describe the board as data in the project, or create the DGX bus
   and screen yourself (the `examples/` of DGX show how for different
   displays) and give the screen to the engine (`dgx_ge_frame_fit`, or
   `dgx_ge_frame_create` at a place of your own).
6. Build and flash: `idf.py build flash monitor`; for the computer, `idf.py
   --preset host_<board> build` and `./build/host_<board>/<project>.elf`.
7. Start with one actor on an empty scene. Then add a set, then a second
   actor, then collisions. Every step can be checked on the computer.

### Tools

| Tool | What it does |
| --- | --- |
| `tools/dgx_ge_pack.py` | builds the pack and the C header |
| `tools/dgx_ge_tcl.py` | the scripts and the dialogs for the packer: calls the compiler of DGX, gives the scripts the names of the pack |
| `tools/dgx_ge_synth.py` | finds the component fm-synthesizer for the packer, whose tools make the samples and the songs |
| `tools/dgx_ge_talk.py` | the dialogs for the packer: who plays, what is said, the translations |
| `tools/dgx_ge_anim_tcl.py` | translates scripts, dialogs and formulas of tiles of games up to 0.8 into Tcl: `python3 tools/dgx_ge_anim_tcl.py HERO.anim -o HERO.tcl` |
| `tools/dgx_ge_anim.py`, `tools/dgx_ge_dialog.py`, `tools/dgx_ge_dialog_tcl.py` | parts of the translator, the grammar of the older languages among them |
| `tools/dgx_ge_graph.py` | the scene graph |
| `font2c/dgx_fonts.py` of DGX | fonts: which face the rules will pick (`pick`, `list`), a font as JSON for editors (`json`), a font file of C made before DGX 0.12.1 rewritten (`upgrade`); the fonts themselves are made by the build from the requests |
| `tools/dgx_ge_text.py` | text layout as the engine does it, for the editor; the font as `dgx_fonts.py json` of DGX reads it |
| sprite editor | a separate program, [dgx-ge-editor](https://github.com/jef-sure/dgx-ge-editor): pictures, masks, animations, the state machine, scenes, dialogs, with a live preview in motion. The pack reads its files through `Pack.add_sprites`: sets, masks, animations, tilesets, styles, dialogs, scenes, the scene graph and the game's data (constants, timers, sounds, shows, crops, chases) |

### If something goes wrong

- **An error while building the pack**: read it carefully; it names the
  file, the line and the name. Most often it is a typo or a reference to
  something that does not exist.
- **An actor freezes.** Look at the log of the game: an error in a script has its
  file and line there
  ([animation-en.md, 19](animation-en.md#19-when-something-is-wrong)).
- **An actor is not visible.** Check, in this order:
  - whether you gave the frame the colors of its set
    (`dgx_ge_frame_pack_colors`, `dgx_ge_frame_add_colors`);
  - which layer it is in;
  - whether a later layer covers it;
  - whether it was added between `actors_begin` and `render`.
- **Movement depends on the board.** Look for a decision the code makes "at
  the moment of the call" rather than on an event (Part 1, "Time is real
  time").

---

## Part 4. What's not ready yet

- **Sound:** the mixer, music by notes and output over I2S are there; the
  volume of the world's sounds by distance will come later.
- **A generated scrolling world** (an endless river with a little plane):
  the ring grid (`dgx_ge_grid_scroll`) and moving the origin of coordinates
  (`dgx_ge_scene_shift`, `dgx_ge_actor_shift`) are done; trying them out in
  a scrolling game is still ahead.
- **Shrinking the frame** (showing the scene smaller than the display): not
  done; the converter would shrink the pictures instead.
- **A 16-bit frame** for large displays: later.
- **Saving in the middle of a scene**, with an actor halfway through a step:
  for now only at the boundary between scenes.
- **A link to an object** (`to: {object: …}` in the editor): for now a
  link's target can only be a cell; the game tells a character its event.
- **Examples shipped with the engine:** one, `examples/hello`
  ([its README](../examples/hello/README.md)). Neither of the two games the engine was tested
  on comes with it.

---

## Glossary

| Word | Meaning |
| --- | --- |
| **actor** | something that moves by a script: the hero, an enemy, a thing |
| **axis** | how far a stick is tilted or a trigger pressed: a number, not yes or no |
| **blob** | bytes in the pack whose meaning is known to whoever reads them |
| **dead zone** | a small tilt of a stick around the center that counts as zero |
| **event** | a message to an actor: "jump", "stop", "wounded" |
| **frame** | the game's picture in memory and its sending to the display; also one picture of a script (`frame`) |
| **callback** | a game function the engine calls where data is not enough |
| **item** | one picture on the scene with everything needed to draw it |
| **key** | the order within a layer: a smaller key is further away |
| **layer** | a sheet in the stack; layers are drawn in order |
| **living cell** | a grid cell that does something by itself: a door, a trap, a torch |
| **mask** | an invisible zone of a picture for collisions: body, blade |
| **kind** | what actors of one sort have in common: their scripts, in one file |
| **matrix** (transition matrix) | the lines `on`: which script an actor switches to on an event |
| **modifier** (mod) | a number for the state of a cell: how far a door is open |
| **origin** | "where the picture's feet are": the point a picture is placed by and mirrored around |
| **pack** | the file with all the game's resources, read from flash in place |
| **palette** | a "number → color" table |
| **paper** | the frame's background color, index 0 |
| **parallax** | distant layers move slower than near ones, which gives depth |
| **param** | a number an actor keeps with it: lives, state |
| **scene** | what is visible now, and everything that stands on it |
| **scene graph** | the map: which scenes there are and how to get from one to another |
| **scene point** | the unit of the game's coordinates; on the display it may be larger than a pixel |
| **script** | an actor's role: pictures shown for a time, and commands |
| **set** (of a scene) | the scene's items that do not move, given when it is shown |
| **set** (of pictures) | pictures with shared colors; easy to confuse with a scene's set, so tell them apart by context |
| **show** | a scene that plays by itself, by the director's cues |
| **signal** | a message from a script to the game: "a step touched the floor" |
| **tick** | the even rhythm in which the game makes its decisions (up to 12 times a second in Prince of Persia) |
| **tile** | a number in a grid cell, and how it is drawn |
| **window** (of a scene) | the point of the world at the top-left corner of the screen; scrolling is its movement |
