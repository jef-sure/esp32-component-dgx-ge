# Changes

## 0.9.5 - not released yet

The pack has to be made again: the command `contact watch` has new words, and scripts that
use it, compiled before, are refused by name in the log. A build that makes the pack itself
does so. A pack in a partition of its own has to be flashed together with the program.

### Added

- Scripts ask what is round a mask of their picture, before they make a step: `touch gap`,
  how far the nearest wall or floor is; `touch out`, the way out of what the mask is in;
  `touch look` and `touch get`, every tile it touches, with its cell, its side and its
  edges; `touch mask`, where the mask itself is. A guard turns before the edge of a ledge
  with one line. Chapter 9 of `docs/animation-en.md` has them.
- `contact watch … -only {tiles} -row`: the event comes from these tiles alone, or from
  those of the row of cells the actor stands in. `-except {tiles}` takes all tiles but
  these. `touch gap` and `touch out` have `-only` and `-except` too.
- A game turns this on by one call: `dgx_ge_rooms_touch` for the rooms of a map,
  `dgx_ge_crowd_touch` for a crowd, `dgx_ge_touch_use` and `dgx_ge_grid_standing` for a grid
  of its own (`dgx_ge_touch.h`). A game whose actors have units of their own gives a function
  that tells where their bodies are, and one that tells the row they count as standing in,
  if it is not the one their point is in. A game that calls none of them has none of the code;
  one that does has about 2 KB on an ESP32, up to 2 KB more for the commands its scripts
  use, and about 640 bytes of RAM.
- In the rooms of a map `contact watch` works for the things, for the actors of the map and
  for the game's own, after `dgx_ge_rooms_touch`. Before, it told nothing there unless the
  game wrote `sides` of its terrain itself; that goes on working.

## 0.9.4 - 2026-12-31

The pack has to be made again: the command `appear` has a new word, and scripts that use
it, compiled before, are refused by name in the log. A build that makes the pack itself
does so. A pack in a partition of its own has to be flashed together with the program.

### Added

- Actors that live in all the rooms of a map at once, seen or not: `dgx_ge_roamers.h`, for
  a game that has given its rooms to the engine (`dgx_ge_rooms.h`). A floor that falls
  through three rooms and breaks what is under it, a mouse that runs home. Each knows its
  room, stands on the ground of it, goes over an edge into the next one and is drawn where
  it is seen. They hit nobody, and are not saved. Chapter 2.10 of `docs/overview-en.md` has
  an example. A game that does not use it has none of its code; one that does has about
  2 KB on an ESP32, and about 330 bytes of RAM for each actor while it lives.
- The course of a game is the engine's care, if the game wants it: `dgx_ge_course.h`. From
  the titles to a map, to the next one, to the start of the map when the hero dies: by the
  graph of scenes, with the transitions, the shows, the rules of the game and of its maps,
  the timers, and the pockets as they were when the map began. The game begins at the start
  of the graph, or at any scene of it. The course writes the place of the game into a save,
  and takes it. Chapter 2.10 of `docs/overview-en.md` has an example. A game that does not
  use it has none of its code; one that does has about 5 KB on an ESP32, and about 470
  bytes of RAM, with 270 more for each of its rules.
- The ticks of a game whose steps are all of one length: `dgx_ge_ticks.h`. Those missed are
  played one by one, each at its own moment, and the last is drawn; the time of the world
  stands while a dialog stops the game.
- An exit by which the whole game begins from its start: `exit(…, new_game=True)` of the
  graph, `"newGame": true` in a document of the editor. `dgx_ge_go_t` tells it, `new_game`,
  and whether the exit is of the whole map, `of_map`. Packs made before have no such exits.
- Scripts know their room and go to another: `scene here`, `scene enter $room`,
  `appear … -in $room`. The life of a cell asks which cell it is: `cell here`. Chapter 15 of
  `docs/animation-en.md` has them.
- What the life of a cell says besides signals, sounds and timers is heard by the game:
  `said` of `dgx_ge_rooms_t`, `says` of `dgx_ge_cells_io_t`. So a cell may let an actor
  appear, tell another cell, or send an event. Before, such a command did nothing.
- `add_kinds(…, later={"kind": ["PLATE"]})`: scripts may name a kind that is added after them,
  as they may a dialog or an exit. The lives of cells are added before the tiles, and what
  they let appear may come later.
- An actor has the scene it is in, `scene`; the things of a scene are given theirs, and a
  game sets it for its own actors if their scripts ask.

## 0.9.3 - 2026-12-31

A pack made for 0.9.2 goes on working.

### Added

- The rooms of a map are the engine's care, if the game gives them to it:
  `dgx_ge_rooms.h`, for scenes of one size in cells joined by the sides of the graph. It
  keeps the tile and the modifier of every cell of the map, and finds what lies past the
  edge of a room in the next one: for the picture, for bodies, for things thrown over.
  A change in any room is drawn if it is seen from the one shown, and the lives of cells
  go on in all of them. Chapter 2.10 of `docs/overview-en.md` has an example. A game that
  does not use it has none of its code; one that does has about 6 KB on an ESP32, and for
  24 rooms of 30 cells about 1.9 KB of RAM.
- Scripts ask of the cells of those rooms and change them: `cell at`, `cell tile`,
  `cell mod`, `cell floor`, `cell put`, `scene shown`, `scene beside`. Chapter 15 of
  `docs/animation-en.md` has them.
- A thing whose floor has fallen is sent an event and does what its script says: falls
  to the floor below, into the next room too, or is gone. `dgx_ge_rooms_fall()` does it
  for the rooms, `dgx_ge_things_ground_gone()` for a game that keeps its cells itself.
- `dgx_ge_tile_bodies_change()` tells whether what is solid in a tile changes by the
  modifier of its cell.

### Changed

- The packer counts the local variables an actor keeps (`<PREFIX>_ACTOR_CELLS`) more
  closely: a `goto` leads to a method of its own kind, and one of the same name in another
  kind no longer adds to them. A game may take less memory for each actor.

## 0.9.2 - 2026-12-30

The pack has to be made again: the commands `contact on` and `send` have a new word
each, and scripts that use one of them, compiled before, are refused by name in the log.
A build that makes the pack itself does so. A pack in a partition of its own has to be
flashed together with the program.

### Added

- The things of a room are the engine's care, if the game gives them to it:
  `dgx_ge_things.h`. The records of the scene shown (`dgx_ge_world.h`) become actors and
  go back when another is shown. A thing is taken into the hand or the pockets as its
  line `take` says, and is left where it lies when there is no room. One thrown flies,
  through the scenes beside too, and is a record again where it comes to rest. A saved
  world has the things as they are at that moment. The game says what is solid and
  passes on a throw and an event for what a hand holds. Chapter 2.10 of
  `docs/overview-en.md` has an example. A game that does not use it has none of its
  code; one that does has about 4 KB on an ESP32, and about 310 bytes of RAM for each
  thing shown at once.
- `contact on landed -beside bumped`: a wall sends an event of its own, so that a thing
  thrown bounces off it, or slides down along it, and lies on the floor. Chapter 9 of
  `docs/animation-en.md` has an example.
- A script sends an event to the thing it holds: `send swallowed -held HAND`, the other way
  of `send … -to holder`. A flask is empty at the moment its holder swallows. A step may
  say it and the rules of keys too. The game hears `DGX_GE_ANIM_HELD`, which
  `dgx_ge_things_said_held()` passes on, or `dgx_ge_anim_said_held()` in a game that keeps
  its things itself. Chapter 10 of `docs/animation-en.md` has an example.
- `dgx_ge_pockets_draw_place()` draws a thing out of the pockets by the number of its
  place, for a game whose player chooses it: two potions of one kind may differ in their
  params, and the hand gets the chosen one. `dgx_ge_pockets_draw()` takes the first of a
  kind, as before.

### Changed

- The actor of a thing put away with `pocket stow` has `amount` 0, as one taken whole
  into the pockets has. A game that keeps the actors of its things itself can tell by it
  one put away from one dropped.

## 0.9.1 - 2026-12-27

It needs DGX 0.13.3 or newer. A game that names DGX in its own `main/idf_component.yml`
as `^0.13.1` need not change it: the registry gives the newer one.

The pack has to be made again: DGX 0.13.3 has a new format of compiled scripts, and a
firmware built with it refuses a pack made before. A build that makes the pack itself does
so. A pack in a partition of its own has to be flashed together with the program.

### Added

- A tile hides an actor that is behind it, with a slanted edge too: a hero who climbs
  over the edge of a floor drawn at an angle, or falls past it, is no longer drawn over
  it. The tile tells the boxes that hide (`hides`, with `slant`, `for`, `when`,
  `around`), `dgx_ge_scene_hides()` gives them to a layer, and
  `dgx_ge_scene_actor_behind()` says in which frames the actor is behind them. A game
  with a rule of its own gives a function of its own. Chapter 2.6 of
  `docs/overview-en.md` has an example.
- A command for scripts, `behind`: the script of a climb says from which frame the hero
  is behind the edge (`behind edge`), and the game needs no table of frames for it. It
  holds until the next `behind` or the end of the script. With `-upper` the floor under
  the feet of a hero who hangs does not hide him. `dgx_ge_scene_show_actor()`, a crowd
  and a show tell the scene; a game that gives its actors to the scene itself passes on
  `actor.behind`. Chapter 9 of `docs/animation-en.md` has an example.
- A piece of a tile hides by its points (`hides` of the piece): a person behind the bars
  of a gate is seen between them, and the bars that hide move with the gate.
- With `"here"` in its `hides` a tile hides whoever stands in its cell, and neither the
  script nor the game says anything for it: so do the bars of a gate.
- `dgx_ge_item_draw_cut()` draws an item with such cuts left out.
- A script sends an event to another actor or to the rules of the map, by a name:
  `send strike -to knight`. The pack gives the names (`Pack.add_who`, `"who"` in a
  document). A misspelt one stops the build, and so does one out of a variable
  (`-to $who`). The game keeps a table of who has them now, and
  `dgx_ge_anim_said_send()` passes the event on. `send … -to holder` is the same as
  `tell holder`, which stays. Chapter 13 of `docs/animation-en.md` has an example.
- `talk <dialog>` asks the game for a dialog from any script, a line said in passing too.
  The game hears `DGX_GE_ANIM_TALK` and opens it.
- A game's own command takes the words of the engine's, an event, a dialog, a picture,
  by their names: `command person strike {who enum kid guard} {e event}`. The header
  `dgx_ge_command.h` is for such commands: it begins one as the engine begins its own,
  and gives the event by its number in the pack. Section 5 of `docs/workflow-en.md` has
  an example.

### Fixed

- An actor the game puts on a floor and sends an event at the same moment takes the event
  first. It landed first before, though the event was to lead it elsewhere: one who
  catches a ledge above a floor met that floor. A game that took the terrain away for the
  time of the event (`actor.terrain = NULL`) need not do it any more. So it is with any
  event sent at the very moment an actor has been moved to: a blow that comes just as a
  step takes him over an edge or into a wall is taken before the edge or the wall is.

A tileset that hides nothing is packed byte for byte as before. One that does has a new
version of its format, which 0.9.0 does not read. On an ESP32 a scene takes 36 bytes of
RAM more and a tileset 8; the first `dgx_ge_scene_hides()` of a scene takes 544 bytes and
4 for each actor it has room for.

The tiles that hide have been played on an ESP32-S31. `send … -to`, `talk` and the
commands of a game with an event have been tried on the computer and not yet on a board.

## 0.9.0 - 2026-12-26

Everything a game says in words is in one language now, Tcl: the rules of maps, the
dialogs and the formulas of tiles have joined the scripts of actors. The languages the
engine had of its own, `.anim`, `.dlg` and the expressions of tiles, are gone, and so
are the names the sound had up to 0.7. It needs DGX 0.13.1 or newer, hence the minor
version: a game that asks for `^0.8.1` stays there.

A translator goes over the files; the comments and the texts with their translations
stay. The scripts, rules, dialogs and tiles of Prince of Persia went through it, and one
formula of its tiles, which read all of `variant`, needed a field by hand. Its 55 scenes
and 16 levels then played as before, to the last pixel. This has been tried on the
computer and not yet on a board.

### To go over from 0.8

What to do, step by step, with a table of what was and what is, is in
`docs/animation-en.md`, section 21. In short:

1. `main/idf_component.yml`: `jef-sure/dgx-ge: "^0.9.0"`, `jef-sure/dgx: "^0.13.1"`.
2. Every file of the older languages through `tools/dgx_ge_anim_tcl.py`: `<KIND>.anim`,
   `<dialog>.dlg`, the document of the editor for its tiles. Read what it marks
   `# TODO:`, and remove the `.anim` and `.dlg` once their `.tcl` is there: the packer
   stops at one left beside a document. It names the command at the first file it does
   not read.
3. The rules of a map given to `Graph.map()` as a text: into the file of a kind,
   `add_kinds`, and the name of the kind in `rules=`.
4. In the script of the pack `add_anim`, `add_anims`, `add_both` become `add_kinds`,
   and `add_dialog` becomes `add_dialogs`, which takes paths. Exits the rules name go
   into `add_kinds(..., later={"exit": [...]})` unless the pack is made of a document.
5. In the C `dialog.scripts = &scripts;` after `dgx_ge_dialog_open()`, or the talk is
   over at once and the log says why; `kinds.scripts = &scripts;` as for any kind in
   Tcl; the actor of the rules of a map from `dgx_ge_kind()`.
6. `CONFIG_DGX_GE_ANIM` out of `sdkconfig.defaults` (ESP-IDF warns of a name it does
   not know); `CONFIG_DGX_GE_TCL` may stay and does nothing. A game that had no script
   in Tcl adds `CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192`.
7. The older names of the sound, if they are still there: the table is in 0.8.0,
   below.

A pack made by an older packer is refused, and the log says to pack it again; the
build of a game does that by itself. Old saves are refused with it, as after any
change of a pack.

### New

- **Dialogs in Tcl.** A dialog is a class in a file of its name, its places are methods,
  and its lines and answers stand among any `if`, loop and variable: `say`, `answer`,
  `choose`, `silence`, `setting`, `field`, `style`, `role tell`, `role give`,
  `[role count]`, `[role param]`. It has variables of its own, may take methods over from
  a base class, and says an error with its file and line. `Pack.add_dialogs()`, or
  `dialogs/*.tcl` beside a document. The strings, their contexts and the `.po` files are
  as they were.
- **The rules of a map are a kind**, named by the map: `rules="LEVEL"`, `<rules>.tcl`
  beside a document. Several maps may have the same, each with params of its own. Their
  scripts leave by `go <exit>`.
- **Formulas of tiles are those of `expr`**: `"12 - 4 * $mod"`, `"$rusty && $mod > 0"`.
  The packer works each out for all a cell can be, and the board looks the answer up.
  One reads 12 bits of a cell at most: a formula that read all of `$variant` names the
  bits it needs as a field.
- **The forms of a number** of a language (`Plural-Forms`) are a table too, worked out
  by the packer from the rule in the `.po`. It warns of a rule that goes on past 199
  without repeating itself.
- `docs/animation-en.md` and `docs/animation-ru.md`: three new sections, on tiles, the
  rules of a map and dialogs, and how to go over. Their examples are built and played by
  the tests.

### Changed

- A kind made of another by `superclass` has the scripts of that one first, whichever
  of their files comes first in the pack. Its numbers in the header may be others.
- A param or a variable of the game that goes past 32 bits is an error of its script,
  as it was in Tcl before; `.anim` stopped it at the limit.
- On a page of settings a setting or a field leads nowhere: the page stays, and an
  answer closes it. A setting changes a variable of the game, not a param of an actor.
  A line, `role tell`, `role give` or a write before the `choose` of such a page is an
  error, and so is an answer given before the `goto` to it.
- `dgx_ge_talk_start()` for a talk whose own `say` makes the call is refused, and the
  log tells it: the script of that talk still runs.
- `{name}` in an answer, a setting or a field is refused by the packer; it was shown as
  it stood.
- `dgx_ge_params_of_pack()` is called from `main/CMakeLists.txt`, after
  `idf_component_register()`, and nowhere else.
- `sizeof(dgx_ge_talk_t)` on an ESP32 is about 700 bytes, it was 116: a talk is an
  actor now, with scripts of its own. `sizeof(dgx_ge_dialog_t)` is 44, it was 28.
- The commands `say`, `answer`, `choose`, `silence`, `setting`, `field`, `style` and
  `role` are new. A procedure of a game with such a name has to be renamed.
- A build of one's own over the engine's sources compiles `src/dgx_ge_ask.c` in place of
  `src/dgx_ge_expr.c`, and `src/dgx_ge_talk_tcl.c` besides, whether the game has dialogs
  or not.

### Gone

- The languages `.anim` and `.dlg`, the expressions of tiles with `and`, `or`, `not` and
  names without `$`; `docs/anim-en.md` and `docs/anim-ru.md`, which stay at
  [0.8.1](https://github.com/jef-sure/esp32-component-dgx-ge/blob/0.8.1/docs/anim-en.md);
  `CONFIG_DGX_GE_ANIM` and the macro `DGX_GE_ANIM`. `DGX_GE_TCL` stays, and is always 1.
- `tools/dgx_ge_explain.py`, which retold `.anim` in words, and `tools/dgx_ge_music.py`.
- Of the packer: `add_anim`, `add_anims`, `add_both` and `add_dialog` stop with the
  command that translates.
- Of the C: `dgx_ge_anim_open()`, `dgx_ge_actor_eval()`, `DGX_GE_ANIM_TCL_VERSION`,
  `DGX_GE_DIALOG_TCL_VERSION`, the fields of actors and kinds that only `.anim` had.
- The names the sound had up to 0.7: `dgx_ge_mixer.h`, `dgx_ge_synth.h`,
  `dgx_ge_freertos.h`, the older names of `dgx_ge_sound.h`, `dgx_ge_synths()` of CMake,
  what `tools/dgx_ge_pack.py` had of samples and WAV files. fm-synthesizer has them all.

### Sizes

| | 0.8.1 | 0.9.0 |
| --- | --- | --- |
| `examples/hello` for the CYD, `hello.bin` | 647 184 | 650 592 |
| its pack | 7 644 | 7 644 |
| Prince of Persia for the CYD, the firmware | 1 693 728 | 1 700 208 |
| its pack | 920 828 | 937 336 |
| of the firmware, the engine | 99 848 | 88 725 |
| static memory | 27 868 | 28 372 |

In bytes, 0.8.1 on DGX 0.12.25, 0.9.0 on DGX 0.13.1. The pack of that game grew by the
code of the rules of its 16 levels, 16 kinds with the same methods; written once as a
base class, they would take less.

## 0.8.1 - 2026-12-24

A frame at a scale of 1.5, 320×200 on a display of 480×320, tested on the computer
and since then run on a board, the JC3248W535; and the engine's code of the steps of
actors in Tcl in IRAM, by request. It takes DGX 0.12.25 and dgx-ui 0.1.23 or newer;
fm-synthesizer as in 0.8.0. The C, the CMake and the data of a game made for 0.8.0
stay as they are.

DGX 0.12.25 has a new format of compiled scripts. The build of a game makes its pack
again by itself; a pack with scripts in Tcl that was made apart from the build, or is
flashed into a partition of its own, has to be made and flashed again, else its
scripts are refused with "unknown version". Scripts in `.anim` are not touched by it.

- **Added: a scale of 1.5.** A frame of 320×200 takes 480×300 of a display of
  480×320: `dgx_ge_frame_scale(frame, 1.5)`, or 1.5 given to `dgx_ge_frame_fit()`.
  Every 2×2 points are 3×3 pixels, the colors between two points mixed; smoothing,
  overlays, talks, wipes, a cover and the picture upside down work as at a whole
  scale. A program with a Makefile of its own over an older DGX than 0.12.25 gets
  `false` for it. The frame's sides are even, and a move of the window by an odd
  number of points sends the whole frame. The pictures and the fonts of pixels of a
  talk grow by 1.5 too. See the overview, section 2.4.
- **Added: `frame->scale16`**, the scale in sixteenths of a pixel a point, 24 at 1.5,
  where `frame->scale` is its whole part, 1; and `dgx_ge_frame_pixels()`, points of
  the frame in pixels of the display. A game that asks whether its fonts were made for
  the frame's scale compares `frame->scale16` with `DGX_FONTS_SCALE16`.
- **Added: `dgx_ge_item_draw_colors()`**, an item drawn in colors on a screen of 16
  bits.
- **Changed**: `dgx_ge_frame_scale()` and `dgx_ge_frame_fit()` take the scale as a
  `float`; calls with a whole number stay as they are, and so does what they show.
- **Changed**: DGX from 0.12.25 on, jef-sure/dgx-ui from 0.1.23 on.
- **Added: `CONFIG_DGX_GE_TCL_IN_IRAM`**, off unless said, keeps the engine's code
  of the steps of actors in Tcl in IRAM, past the instruction cache, which the
  drawing between two ticks fills with its own. The interpreter's part is
  `CONFIG_DGX_TCL_IN_IRAM` of DGX, and the two are meant to be on together: on an
  ESP32 a step of the robot of `examples/hello` takes 33 µs with both, 175 µs with
  the engine's alone, 202 µs with neither. The engine's takes 8 KB of IRAM there, up
  to 18 KB with every command (`docs/workflow-en.md`, section 6).

## 0.8.0 - 2026-12-23

The scripts of actors are written in Tcl. Games with scripts in `.anim` go on
working as they are; that language gets only fixes from now on and leaves in
0.9.0. Scripts in Tcl need DGX 0.12.24 or newer, and the build says so with an
older one; a game with `.anim` alone builds with the DGX it had. Scripts in Tcl
need 8 KB of stack for `app_main` too, `CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192`
(`docs/workflow-en.md`, section 6).

The sound and the music are a component of their own now,
[fm-synthesizer](https://github.com/jef-sure/esp32-component-fm-synthesizer),
which comes with the engine. A game made for 0.7 needs only the engine's version
raised in its `main/idf_component.yml`, to `^0.8.0`: `^0.7.7` stays at 0.7. Its C,
CMake and data stay as they are, it builds for its boards and for the computer by
`idf.py` and sounds as it did. The old names stay in 0.8.x and leave in 0.9.0,
together with `.anim`. Only a program with a Makefile of its own over the engine's
sources has more to do now (below).
The other components as in 0.7.7.

- **Changed: the mixer, the synthesizers and their tools moved to
  fm-synthesizer** 0.1.0. The names are new; the fields of the structures, the
  arguments and their meaning are as they were, and so are the samples, now made
  in blocks: a quarter fewer instructions for `fm`, 0.5 KB more of the stack of the
  task that sends them. Two faults of the music's fades are mended: a click at the
  end of a fade to silence, and a music that never began when it was asked for
  just as another was about to fade in.

  | Was | Is |
  | --- | --- |
  | `dgx_ge_mixer.h` | `fm_synth_mixer.h` |
  | `dgx_ge_synth.h` | `fm_synth.h` |
  | `dgx_ge_sound.h` | `fm_synth_output.h` |
  | `dgx_ge_freertos.h` | `fm_synth_freertos.h` for the sound, `dgx_ge_pace.h` for `dgx_ge_pace()`, which keeps its name and stays the engine's |
  | `dgx_ge_mixer_t`, `dgx_ge_mixer_*()`, `dgx_ge_voice_t` | `fm_synth_mixer_t`, `fm_synth_mixer_*()`, `fm_synth_voice_t` |
  | `dgx_ge_sounds_t`, `dgx_ge_sounds_*()` | `fm_synth_sounds_t`, `fm_synth_sounds_*()` |
  | `dgx_ge_sound_t`, `dgx_ge_sound_play()`, `_stop`, `_music`, `_music_level`, `_music_now` | `fm_synth_output_t`, `fm_synth_output_play()`, `_stop`, `_music`, `_music_level`, `_music_now` |
  | `dgx_ge_sound_open()`, `dgx_ge_sound_source_t`, `dgx_ge_sound_start_t` | `fm_synth_output_open()`, `fm_synth_source_t`, `fm_synth_start_t` |
  | `dgx_ge_synth_built()`, `dgx_ge_song_*()`, `dgx_ge_music_render()` | `fm_synth_built()`, `fm_synth_song_*()`, `fm_synth_music_render()` |
  | `dgx_ge_song_player_t` | `fm_synth_song_player_t` |
  | `struct dgx_ge_mixer`, `struct dgx_ge_music` | `struct fm_synth_mixer`, `struct fm_synth_music`; a file that includes the old headers first has the old tags still |
  | `DGX_GE_SYNTH_CHIP`, `_NES`, `_FM`, `DGX_GE_SYNTH_IS_*`, `DGX_GE_MUSIC_ALONE` | `FM_SYNTH_CHIP`, `_NES`, `_FM`, `FM_SYNTH_IS_*`, `FM_SYNTH_ALONE` |
  | `dgx_ge_synths(chip fm)` in `main/CMakeLists.txt` | `fm_synth_use(chip fm)` |
  | `tools/dgx_ge_music.py` | `tools/fm_synth_music.py` of fm-synthesizer |
  | `read_wav`, `ima_code`, `ima_adpcm_stream`, `IMA_STEPS`, `IMA_INDEX` of `tools/dgx_ge_pack.py` | the same names in `tools/fm_synth_sounds.py` of fm-synthesizer |
  | `tools/music_sets/` | `tools/music_sets/` of fm-synthesizer |
  | `tools/synth/`: `dgx_ge_music_wav`, `dgx_ge_synth.wasm` | `tools/synth/` of fm-synthesizer: `fm_synth_wav`, `fm_synth.wasm` |

  The old headers, `dgx_ge_synths()`, `tools/dgx_ge_music.py` and the names of
  `tools/dgx_ge_pack.py` still work through 0.8.x, by the new ones; the engine
  has no `tools/music_sets/` and no `tools/synth/` any more.
- **Changed: a program with a Makefile of its own** that compiles the engine's
  sources for the computer finds no `src/dgx_ge_mixer.c` and `src/dgx_ge_music.c`
  there any more. It takes the list of fm-synthesizer and names the synthesizers by
  `FM_SYNTH_<NAME>=1` where it said `DGX_GE_SYNTH_<NAME>=1`; the old headers stop
  a build that says only the latter for `CHIP` or `NES`:

  ```make
  FM_SYNTH := ../esp32-component-fm-synthesizer
  include $(FM_SYNTH)/host/fm_synth_host.mk
  CPPFLAGS += $(FM_SYNTH_HOST_CPPFLAGS) -DFM_SYNTH_FM=1

  game: main.c $(ENGINE_SRCS) $(FM_SYNTH_HOST_SRCS)
  	$(CC) $(CPPFLAGS) $(CFLAGS) $^ -o $@
  ```

  An `esp_log.h` has to be on the include path, as for the engine's own sources.
- **Changed: the packer makes samples and songs by the tools of
  fm-synthesizer.** A build by `idf.py` that makes the pack as it is configured
  tells it where they are. Run by hand, or by a command of the build, it looks
  beside the engine, and `FM_SYNTHESIZER_DIR` names another place
  (`docs/workflow-en.md`, sections 2.1 and 4). The samples and the songs in a
  pack are the same, byte for byte. One message of a mistake in the notes reads
  otherwise: "or a ready one:" before the sets of instruments there are, where
  it was "or the engine's:".
- **New: `dgx_ge_pace.h`**, the step of the loop without the sound. A new game
  includes it and `fm_synth_freertos.h`, as `examples/hello` does.
- **Changed: a checkout of the engine in a game is a folder
  `components/jef-sure__dgx-ge` with a link to each part of it**, and
  `tools/dgx_ge_new.py` makes that, for fm-synthesizer as well when its checkout
  lies beside the engine's. One link to the whole checkout, which it made before,
  puts the engine into the build twice. In a game that has it, remove the link
  first, `rm components/jef-sure__dgx-ge` with no slash at the end, then put the
  folder in as the README says; and add `components/jef-sure__fm-synthesizer` to
  its `.gitignore`, which names only the engine's, if a checkout of that goes in.
- **New: scripts of actors in Tcl.** A kind is a class in `<KIND>.tcl` beside its
  pictures, a script a method of it, with everything the scripts in `.anim` can do
  and Tcl's own loops, conditions, shared methods and base classes
  (`superclass`, in `scripts/`). The packer compiles them with DGX's compiler and
  checks the names of commands, pictures, kinds, events and variables; the board
  runs them from flash. An error on the board ends that script alone and names
  its file and line in the log. `docs/animation-en.md` and `docs/animation-ru.md`,
  written anew, teach it to someone who does not know Tcl; `examples/hello` lives
  by it (`BOT.tcl`).
- **New: `dgx_ge_scripts.h`**: `dgx_ge_scripts_open()` opens the scripts of a pack
  in one call, `dgx_ge_kinds_t.scripts` gives them to `dgx_ge_kind()`, which opens
  kinds of both languages, `dgx_ge_scripts_kind()` one kind for a game without
  that store; `dgx_ge_scripts_load()` for a game with commands of its own in C.
- **New: the packer takes kinds in Tcl**: `Pack.add_kinds()`, `Pack.add_both()`
  for kinds of both languages that name one another, `<SET>.tcl` and
  `scripts/*.tcl` beside a document (`add_sprites`), `write(...,
  lines_path=...)` for the tables of lines in a file of their own and not in the
  pack. It needs a C compiler on the computer (`cc`), once, for DGX's compiler.
- **New: `tools/dgx_ge_anim_tcl.py`** translates a script in `.anim` into Tcl and
  marks by `# TODO:` what a person has to look at. A game may go over kind by
  kind.
- **New: `CONFIG_DGX_GE_TCL`** (off unless asked for) puts the scripts in Tcl into
  the build, **`CONFIG_DGX_GE_ANIM`** (on, until 0.9.0) those in `.anim`; a header
  of a pack that needs one turned off stops the build. `hello.bin` for the CYD:
  462,496 bytes with `.anim` alone, 618,624 with Tcl alone, 635,808 with both. The
  firmware has only the commands the scripts of its pack call.
- **New: `dgx_ge_embed_pack(<file>)`** for `main/CMakeLists.txt`, in place of
  `EMBED_FILES`: the pack at an address divisible by 16, where scripts in Tcl can
  run, by the same symbols. `EMBED_FILES` still serves a pack with none.
  `dgx_ge_params_of_pack()` also hands on what the scripts in Tcl need.
- **New: a pack knows the names it was made with**: `dgx_ge_pack_fits(&pack,
  <P>_PACK_NAMES)` tells whether a pack flashed apart from the program (a partition
  of its own, `docs/workflow-en.md`, section 6) is of the same build.
  `dgx_ge_pack_id()`, by which saves know their pack, stays what it was for the
  same data packed again.
- **Changed (format):** the header of a pack is 56 bytes, with the fingerprint of
  its names; a kind in Tcl is DGAN 14; the variables of a pack with kinds in Tcl
  have their names (`VARIABLES`, version 2). Packs made before read and play as
  before, no repack.
- **Changed:** `docs/anim-en.md` and `docs/anim-ru.md` are the documents of `.anim`
  that were `docs/animation-*.md`.
- **Fixed: drawing read past the end of the maps of colors** that
  `dgx_ge_frame_pack_colors()` fills. DGX reads 15 bytes of a map for a picture of
  4 bits and 255 for one of 8, however few colors the set has, and the maps of the
  last sets had fewer after them. What was read there was never drawn.
  `<P>_SET_COLOR_COUNT` in the header of a pack now counts that room too, 15 bytes
  more, or 255 when the pack has a picture of 8 bits. A game that sizes its array
  by it needs no change of its source, only its pack and header made anew, which
  a build like that of `examples/hello` does by itself. With a header made before,
  the colors are given as they were and the log warns that the array is short.
- **Fixed: a show stopped, or begun anew, by what its own actor says** gave back
  the memory of that actor in the middle of its step. It does so as the play
  ends (`dgx_ge_show_stop`, `dgx_ge_show_start` from the `say` of
  `dgx_ge_show_play`).
- **Fixed: `appear` without `with`, said while another `appear … with` was being
  answered**, passed on the params of that other one, and the one outside lost
  its own after it.
- **Fixed: a thing drawn from the pockets took the place of one still in its own
  step**, when the holder, told something by the thing in the hand, put it away
  or let it go and drew another at once: the thing drawn was lost. That hand
  counts as full until the step is over.
- **Fixed: `dgx_ge_input_di.h` did not compile as C++.**
- **Tests:** those of the mixer and the synthesizers are in the repository of
  fm-synthesizer, and the engine's own need its checkout beside the engine's, or
  `FM_SYNTH=<path>`; the old names are compiled and played in `test_old_names.c`,
  the headers without them in `test_new_names.c`.
- **Tests:** `test_tcl_actor.c`, `test_tcl_parity.c` (the same scripts on both
  machines, step by step), `test_scripts.c`, `test_kinds.py`, `test_build.py`; the
  examples of the documents are built by the packer and played
  (`test_examples.c`), and the C the overview shows for them compiled and played
  (`test_doc_c.c`); `answered` in `test_show.c`.

## 0.7.7 - 2026-12-10

The rules of an animation kept as written (DGAN 13: a pack made before
reads and plays as before). The components as in 0.7.6.

- **Changed (format): the rules of an animation kept as written.** DGAN 13:
  a rule of `on` is 4 bytes as the text has it (event, source, target, when),
  sorted by event and looked for by halves; a rule for a group names the group,
  and each group the rules name is kept once after them, a bit a script of the
  kind. A rule for a group of a hundred scripts is 4 bytes and the group's 13,
  where 0.7.6 kept 400. What a script does on an event is the same as before:
  two rules that answer it otherwise are still an error of the assembler. A
  pack made before (DGAN 12 and 11) reads and plays as before, no repack;
  `dgx_ge_anim_t.version`, `.groups`, `.group_count`, `.group_bytes`,
  `DGX_GE_ANIM_RULE_GROUP`, `groups_of(blob)` in `dgx_ge_anim.py`. Prince of
  Persia's matrices, 53 animations, go from 129,320 bytes to 1,734, its pack
  from 955,296 to 827,712; its code and every cell the same.
- **Tests:** the matrix of version 13 against 12 and 11, made from it, on
  every script and event, and blobs with rules out of order, twice, of a
  source, an event, a target or a when that is none refused, in
  `test_anim.c`; the rules kept once, the groups only those rules name, a
  group over more bytes, rules that differ, in `test_anim_rules.py`.

## 0.7.6 - 2026-11-27

The matrix of an animation as its rules (DGAN 12: a pack made before reads
and plays as before), the keyboard of a talk's field in one call, a tap
among the buttons of scripts, the bar under the answer chosen as before
0.7.0. The components as in 0.7.5.

- **New: `dgx_ge_talk_keyboard(frame, &view, &talk, layout, size, now,
  world)`**, the keyboard on the display for a field of a talk in one call
  a pass (`dgx_ge_input_di.h`, compiled by the game with the touch): opened
  away from the field as it is edited, the pad hidden, the band covered in
  the frame; what it types given to the talk; closed when the field is
  done; an edit cancelled when it cannot open; nothing without touch. What
  a game wrote itself over `dgx_ge_keyboard_*`. `dgx_ge_pad_shown()`:
  whether the pad is shown, for the game to show it again after.
- **New: `tap` among the buttons of expressions**, the pointer: `pressed(tap)`
  touched since the last look, `key(tap)` down. `examples/hello`: its hop at a
  tap is a keys rule of `BOT.anim` too, its last C of control gone; it moves
  as before, tick for tick.
- **Fixed: `tools/dgx_ge_new.py` refused hello and every game of 0.7.4**:
  it took today's `dgx_ge_board.h` (the board's buttons as keys) for the
  engine's boards of before 0.5.0. Those are found by their calls now
  (`board_pace`, `board_buttons`, `board_pad_show`, ...). `test_new.py`.
- **The bar under the answer chosen goes from the frame's border to a
  point short of the scroll bar**, as before 0.7.0, the answer's text where
  the line's stands, its control and field two points short of the scroll
  bar as they were: a row of the answers begins inside the border with an
  indent under the bar, and ends with a point of room under it.
- **Changed (format): the matrix of an animation as its rules.** DGAN 12:
  only the cells that mean something, 4 bytes each (script, event, target,
  when), sorted, looked for by halves; the header's code size u16 and the
  rules' count u16 where the code size's u32 was. An event of the pack a kind
  never answers costs it nothing (it cost 2 bytes a script before). DGAN 11
  is read as it was: a pack made before plays as before, no repack;
  `dgx_ge_anim_t.rules`, `.sparse`. `code_of(blob)` in `dgx_ge_anim.py` for
  tools that read a blob's code.
- **Tests:** the keyboard of a talk's field in `test_talk_view.c`, over
  DGX-DI's keyboard when DGX-DI is found; a tap in `test_keys.c`; DGX's
  pictures by their fields' names in the tests, no warning on DGX 0.12.9 and
  later; the matrix of version 12 against 11 on every script and event in
  `test_anim.c`, its rules in `test_anim_rules.py`.

## 0.7.5 - 2026-11-27

The packer numbers a talk of `take` that names a dialog added later. The
engine's C as in 0.7.4; the components as in 0.7.4.

- **`talk` of `take` names a dialog the pack adds later too**: the packer
  writes its number in when the dialog is added (`Pack.add_dialog`), so a
  document of the sprite editor, whose dialogs come after its animations,
  names its dialogs by name; one never added refuses the pack as it is
  written. A talk is matched as the header names blobs: `talk found` is
  the dialog `found` (its blob `FOUND`), added before or after. An
  animation assembled alone still refuses a talk of no blob.

## 0.7.4 - 2026-11-27

The engine's state saved in one call, the board's buttons as the engine's
keys, and what is done with a thing taken as its kind's data. Nothing
breaks: a pack made before reads and plays as before, DGAN stays 11. The
components as in 0.7.3.

- **New: the engine's state saved and loaded in one.** `dgx_ge_state_t`
  names the parts a game keeps (the world, the cells, the timers, the
  variables, up to four pockets with their tags);
  `dgx_ge_state_save`, `dgx_ge_state_load_check`, `dgx_ge_state_load` (all
  or nothing: every part checked first). The game's own chunk stays the
  game's. The format of saves is as it was.
- **New: the board's buttons as the engine's keys.** `dgx_ge_board_keys(unnamed)`
  (the keys held: a button of a gamepad's name its bit, another what the
  game says) and `dgx_ge_board_key_set()` (the keys the board has buttons
  for), `dgx_ge_board.h`. Compiled by the game's main with the touch of the
  display (`dgx_ge_di.cmake`, as before) when the game has jef-sure/boards;
  the engine's library still knows no board. `examples/hello` takes them
  instead of its own `board_keys()`.
- **New: what is done with a thing taken is its kind's data.** `take on
  <event>: pockets [draw <point>] | hand <point> | search[, event <name>][,
  talk <dialog>]` of an animation; `dgx_ge_take(taker, thing, event, now,
  say, ctx, &taken)` does it as far as the engine can (into the pockets, as
  many of a stack as go in, one drawn into a hand; held in a hand; the
  taker told) and says the rest (how many went, whether nothing of it is
  left lying, a search to show, a talk to start); `dgx_ge_take_rule`. The
  rules lie in the code after the table of the keys rules (a table of none
  when the kind has no keys rules): DGAN stays 11, a blob without them as
  before. `dgx_ge_explain.py` tells them.
- **Tests:** the engine's state in one in `test_save.c`; `test_board.c`
  (over a board made by the test); `test_take.c`, `test_take_rules.py`.

## 0.7.3 - 2026-11-27

Transitions between scenes played by the engine, as long as the exit says;
tints of the frame in layers, and a script's own; a thing of a kind found in
the world. Nothing breaks: a pack made before reads and plays as before. The
components as in 0.7.2.

- **New: transitions played on the frame.** `dgx_ge_going_start(&going,
  &go, now)` with the exit `dgx_ge_graph_exit` gave, then once a tick
  `dgx_ge_going_play(&going, frame, now)`: true once, at the moment to
  arrive (at once for cut, seamless and wipe; in the dark at the middle of
  a fade); a fade dark by its middle and bright again on the last layer of
  tints, a wipe left to right; `going.going` false once over. Where to go
  and what to do there is the game's.
- **New: an exit's time in the graph's data.** `Graph.exit(..., ms=600)`,
  `"ms"` of an exit of the editor's document: a fade each half, a wipe all
  of it; none said, the engine's (`DGX_GE_GO_FADE_MS` 400,
  `DGX_GE_GO_WIPE_MS` 1333). `dgx_ge_go_t.ms`. DGSG 4 (an exit of 10
  bytes); a graph of version 3 is read as before, with the engine's times.
- **New: tints in layers.** `dgx_ge_frame_tint_layer(frame, layer, rgb,
  amount)`, four layers mixed one over another in their order, so a
  brightness, a drunk hero and a fade between scenes show together;
  `dgx_ge_frame_tint` is the first, the last (`DGX_GE_TINT_GOING`) the
  transitions'. One layer alone gives the colors one tint gave.
- **New: `tint <layer>, <rgb>, <amount>`, a step of scripts**, the color and
  how much expressions worked out at the step, the layer one of the first
  three. It reaches the game as `DGX_GE_ANIM_TINT`, and
  `dgx_ge_frame_said(frame, what, value)` in its `say` gives it to the
  frame, as `dgx_ge_anim_said_sound` does sounds. Step 51.
- **New: `dgx_ge_world_find(world, scene, kind, after, &object)`**, the
  objects of a kind in a scene, oldest first, with their records.
- **`examples/hello`:** its README no longer says to change `BOT.anim` as
  text.
- **Docs:** transitions and tints in the overview, the step tint in the
  animation guide (en, ru).
- **Tests:** `test_going.c` (layers, a fade, a wipe, at once, a script's
  tint), `test_going_rules.py`, the exits' times and a graph of version 3
  in `test_graph.c` and `test_scenes.py`, `dgx_ge_world_find` in
  `test_world.c`.

## 0.7.2 - 2026-11-27

Buttons in scripts: a hero's control by its buttons written as data, by the
scripts it belongs to. Nothing breaks: a pack made before reads and plays
as before, DGAN stays 11. The components as in 0.7.1.

- **New: buttons in expressions.** `key(<name>)` held now, `fresh(<name>)`
  held and not used by a move, `pressed(<name>)` went down since the last
  look, 1 or 0, of the input the game gives (`dgx_ge_expr_input`). The names
  of a gamepad's buttons, and `fwd`, `back`: the arrow the actor faces and
  the one behind it, by its mirror and its turn (here `back` is that arrow;
  the gamepad's BACK is `select`). Not in a path, tiles or a dialog's
  condition. Steps 56 (`KEY`), 57, 58.
- **New: `image`**, the picture the actor shows now, and **`in(<table>,
  <value>)`**, 1 when the value is one of the table's numbers, in
  expressions.
- **New: keys rules.** `keys <scripts or groups>` and lines under it: what
  a line does, by commas (`event <name>`, `use <buttons>`, `signal <n>`,
  `stop`), and `if` a condition. `dgx_ge_actor_control(actor, input, now,
  say, ctx)`, once a tick before `dgx_ge_actor_advance`, goes through the
  lines of the script the actor is in, in order; a line without `stop` goes
  on to the next, and reads the actor as an event before it left it.
  `include <piece>` puts in the lines of a `keys` block of one name that is
  no script, when the pack is made. The table of the rules lies in the two
  spare bytes of the blob's header (0: none). 0 bytes of an actor's RAM.
- **New: a button used by a move** counts again only once let go:
  `dgx_ge_input_t.used`, cleared by `dgx_ge_input_update` for the buttons
  let go, set by `use` of a rule or by `dgx_ge_input_use(input, keys)`.
  `dgx_ge_input_t` is 48 bytes (44 before).
- **`examples/hello`: the robot's buttons are keys rules of `BOT.anim`**
  (a turn, a walk, a stop at a side, a hop), its `control()` gone; the game
  tells it only of a tap. It moves as before, tick for tick. The sprite
  editor does not read keys rules yet: until it does, `BOT.anim` is changed
  as text.
- **`dgx_ge_explain.py` tells the keys rules**, a section of their own, and
  no longer counts their lines as the last script's.
- **Docs:** the animation guide, "Buttons: `keys`", and buttons in
  expressions; the overview beside the axes.
- **Tests:** `test_keys.c` (the rules, forward and back mirrored and
  turned, a piece, a table, a signal the game answers, lines that go on,
  a button read by a step, a table of rules out of its code refused) and
  `test_keys_rules.py` (the assembler's code of them, what it refuses, the
  explainer).

## 0.7.1 - 2026-11-26

The talk view of 0.7.0 laid as the view before it: a line's time, the
portrait, the rows of the answers. The components as in 0.7.0.

- **Fixed: a line's time counted from the frame that draws it whole**, as
  before 0.7.0: `dgx_ge_talk_view_play()` gives the tree to the frame
  itself and marks its changes before it asks whether the line is seen, so
  a line with a time goes on one frame sooner than in 0.7.0.
  `dgx_ge_talk_view_show()` is called as before.
- **Fixed: the portrait at the top of its side**, its top on the name's, as
  high as its picture; in 0.7.0 it stood in the middle of the frame's
  height.
- **Fixed: the rows of the answers.** The bar under the answer chosen lies
  under its control too; a control's picture is in the middle of its row,
  on the line of its text; the rows end 2 points short of the scroll bar,
  and the bar 1 point inside the border; the box of the answers is as many
  whole lines as its place holds, none cut at its bottom. As before 0.7.0.
- **New: `dgx_ge_talk_view_field_font()`**, the font the fields of the
  style are written in, for a keyboard on the display to write in it too.
- **Tests:** the line's time from the frame that drew it whole; the
  portrait as high as its picture; the rows of a page of controls; the font
  of the fields.

## 0.7.0 - 2026-11-26

The components of today: DGX 0.12.8, dgx-ui 0.1.1, DGX-DI 0.2.0,
jef-sure/boards 0.2.3. DGX 0.12, whose fonts are constants and whose names
that DGX 1.0 takes away warn; the talks drawn by dgx-ui. A minor version, as
the minor version of DGX went up: a game on DGX 0.11 stays on 0.6.0.

- **Changed (breaking): DGX `^0.12.8`** (was `^0.11.0`). DGX 0.12.1 builds
  no font file of C made before it: one the game keeps itself is rewritten
  in place by `python3 <dgx>/font2c/dgx_fonts.py upgrade <file>.c`.
- **Changed (breaking): the talks drawn by
  [dgx-ui](https://github.com/jef-sure/esp32-component-dgx-ui)**, a new
  dependency, `jef-sure/dgx-ui ^0.1.1`. The talk view is a tree of its
  widgets over the frame, in pixels of the display, a point of the style the
  frame's scale of pixels; every talk, one that pauses the game or not, the
  game's picture going on under it.
  - An answer is a row of its own: its text wrapped into as many lines as it
    takes, its control or field at its right. The answers scroll in a box:
    by the keys, the chosen one brought into view; by a finger dragging them
    or the knob of the bar, the chosen one going along so that it is seen.
  - Fonts are not made larger. A font made for the board is drawn as it is;
    one taken as it is, a pixel font for a frame of points, a pixel of it a
    point of the frame. `dgx_ge_talk_view_fonts(view, made)` says which were
    made for the display; it takes the place of `dgx_ge_talk_view_pixels()`,
    gone with the talk laid in points of the frame.
  - `dgx_ge_talk_view_show(view, talk, scene)` gives the talk's tree to the
    frame while it is on: no layer of the scene any more.
  - A soft pen writes handwriting into a canvas of the widget, mixed with
    the colors under it, not through 15 shades of the palette.
- **Changed (breaking): the engine's widgets gone** (`dgx_ge_widgets.h`). A
  game's own menus are made of dgx-ui's, a tree given to the frame.
- **New: a tree of dgx-ui over the frame**, `dgx_ge_frame_ui()` and
  `dgx_ge_frame_ui_changes()`: a band of the display it lies on is made in 16
  bits, the frame through its palette, then the tree composed over it, and
  sent once; what changed in the tree is told by dgx-ui and sent. Its colors
  are the frame's palette. RAM while a tree is given: a band of 16 bits as
  large as the scale's (`DGX_GE_FRAME_UI_ROWS` rows at a scale of 1).
- **Changed (breaking): a font is `const dgx_font_t *`** wherever the
  engine takes one: `dgx_ge_text_style_t.font`, `dgx_ge_label_init()`,
  `dgx_ge_keyboard_open()`, and the table of `dgx_ge_talk_view_init()`,
  which is `const dgx_font_t *const *`. A game gives DGX's fonts as
  `&TerminusTTFMedium12`, `&dgx_font_<name>`, and keeps its table as
  `const dgx_font_t *fonts[]`; a table of `dgx_font_t *` is an error under
  ESP-IDF. `TerminusTTFMedium12()` and `dgx_font_<name>()` still build,
  with a warning of DGX, until DGX 1.0.
- **The names DGX 1.0 keeps** in the engine and its tests: `y_advance` and
  `y_offset_lowest` of a font, text drawn and measured by `dgx_font_draw()`
  and `dgx_font_bounds()`, handwriting by `dgx_hw_draw()` and
  `dgx_hw_writing_begin_with()`, `DGX_VSCREEN_EXACT`,
  `dgx_screen_batch_begin()` and `_end()`, `dgx_vscreen.h`. The engine
  builds with no warning of a deprecated name. The host tests pass on DGX
  0.12.0 and 0.12.1 as before, text pixel for pixel.
- **`examples/hello` on jef-sure/boards `^0.2.3`** (was `^0.1.4`), which
  takes DGX 0.12 and DGX-DI 0.2; its label in `&TerminusTTFMedium12`.
- **Tests:** the frame's marks against a full redraw with a tree of dgx-ui
  over it, moved, taken away and given again; the talk view's tests on its
  tree and on the pixels of the display. The host tests pass on DGX 0.12.8
  and dgx-ui 0.1.1; `examples/hello` builds for the four boards and the
  computer on jef-sure/boards 0.2.3 with ESP-IDF 6.0.1, with no warning.
- **Docs:** the game's table of fonts `const`, filled with
  `&dgx_font_<name>`; a font file of C the game keeps itself, made before
  DGX 0.12.1, rewritten by `dgx_fonts.py upgrade`; the talks by dgx-ui, a
  game's menus of its widgets.

## 0.6.0 - 2026-11-14

The components of today: DGX 0.11.0, DGX-DI 0.1.6, jef-sure/boards 0.1.4.
A minor version, as the minor versions of DGX and of the boards went up: a
game on DGX 0.10 or on jef-sure/boards 0.0.x stays on 0.5.0.

- **Changed (breaking): DGX `^0.11.0`** (was `^0.10.10`). jef-sure/boards
  0.1.4 and DGX-DI 0.1.6 take `^0.11.0`, and the engine's `^0.10.10` let no
  game have both. The engine calls nothing 0.11 changed (the constructors of
  the displays with a backlight, reading a display back through its window):
  the host tests pass on DGX 0.11.0 and DGX-DI 0.1.6 as they were.
- **`examples/hello` on jef-sure/boards `^0.1.4`** (was `>=0.0.5`). Its
  computer is `host_jc8012p4a1c`, named for the board it shows, as
  `board_select.py --again .` of 0.1.4 renamed it: `idf.py --preset
  host_jc8012p4a1c build`, `build/host_jc8012p4a1c/hello.elf`, NVS in its
  `flash.bin`. Its `CMakeLists.txt` takes the computer by
  `if(BOARD MATCHES "^host_")` and has the checks of boards' own project: a
  configuration of another target, no board while the presets are there.
  The `sdkconfig` of each board lies beside its defaults,
  `sdkconfig.<board>`; `.gitignore` keeps it out, with `.boards/` and
  `.cache/`. Built for the four boards and the computer with ESP-IDF 6.0.1,
  no warning of the compiler; on the computer the script of host-en.md,
  section 7, gave hops 0 to 2 and 2 to 4, and a tap at the middle of the
  picture, `mouse down 399 640`, a hop. Not run on a board.
- **`tools/dgx_ge_new.py`:** a game gets the `CMakeLists.txt` of boards 0.1
  (`host_<board>`, the same checks), a `.gitignore` with
  `sdkconfig.<board>`, `.boards/` and `.cache/`, and a README that names
  its computer. The example's `sdkconfig.<board>` and `.boards/` are not
  taken. An example whose computer is still `host` (boards 0.0.x) stops it
  with what to run. A game made from hello built for the computer and the
  CYD, and played the script.
- **Docs:** the computer is `host_<board>` in host-*, workflow-*,
  overview-* and the README, and a game adds jef-sure/boards `^0.1.4`.
  host-* section 4 says how a project of boards 0.0.x moves over, section
  10 what `board_select.py` says until it has.
- **`docs/host-*`:** the mouse of `DGX_HOST_SCRIPT` is at a pixel of the
  glass upright, before the window turns it as the board is held, and how a
  point of the picture the window shows is found there (the 10″ and the CYD
  are held at 270, the 4.3″ and the 7″ at 0).

## 0.5.0 - 2026-11-06

The boards are jef-sure/boards': the engine has none of its own, and a game
asks for the parts of any board by kind, the computer among them (its board
`host`, a window of DGX). What a game did alike over every board, the touch
as its pointer, the pad and the keyboard on the display, the sound and the
pace of its loop, is the engine's. DGX 0.10.10. No repack: the packs of
0.4.0 are read as they are.

- **Changed (breaking): the boards are jef-sure/boards'.** `boards/` (the
  CYD, the 10", the 7", the 4.3", the computer), `dgx_ge_board.h`,
  `boards/host/host.mk` with its stubs of ESP-IDF and NVS in files are gone.
  A game takes
  [jef-sure/boards](https://github.com/jef-sure/esp32-component-boards)
  0.0.5 or later: `board_display_init` and `board_dgx_screen` for the
  display, `board_touch_start` and `board_dgx_di_pointer` for the touch,
  `board_sound_init` and `board_sound_start` for the sound, the buttons by
  their names, and its `tools/board_select.py`, which writes
  `sdkconfig.defaults.<board>` and `CMakePresets.json` of the project. The
  computer is its board `host`: the linux target of ESP-IDF, the display a
  window of DGX, the mouse a finger, the keys buttons, NVS in
  `build/host/flash.bin`. The band of a frame (was `board_band`) is the
  game's: 128 KB to a panel of MIPI-DSI (`bus_type` `DGX_BUS_DSI` of
  `board_dgx_bus`), a strip to a panel on a bus. The volume (was
  `board_sound_volume`) is the board's level, `mixer_volume` of
  `board_sound_t` in percent of full scale, where it tells one.
- **Changed (breaking): DGX `^0.10.10`** (was `^0.8.0`): its window on the
  computer, the screen of jef-sure/boards' `host`, and its mouse as a
  finger, which DGX-DI 0.1.5 reads. The engine's `Kconfig` turns on DGX's
  virtual screens (`CONFIG_DGX_ENABLE_VSCREEN`, the canvas of its text and
  its laid-out pictures), which the engine's boards turned on before.
- **Changed (breaking): a board is its hardware; what a game does over one
  is the engine's.** The pad, the keyboard and the pointer over DGX-DI are
  one module of the engine, `src/dgx_ge_di.c` (`dgx_ge_input_di.h`), which a
  game compiles through `dgx_ge_di.cmake`:
  `dgx_ge_di_start(board_dgx_di_pointer(&touch), display.mm_w,
  display.mm_h)`, `dgx_ge_di_read`, `dgx_ge_di_turned` after
  `board_display_orientation`, `dgx_ge_pad_*`, `dgx_ge_keyboard_*` (were
  `board_pointer`, `board_pad_*`, `board_keyboard_*`). `dgx_ge_input_di.h`
  names DGX-DI's pointer by its tag, `struct dgx_di_pointer`, and has the
  rest of DGX-DI's (`dgx_ge_input_take_di`) only where DGX-DI is: a board
  without touch (`CONFIG_BOARD_TOUCH` 0) needs no DGX-DI, and gets the same
  functions with nothing behind them. DGX-DI comes by the manifests
  (jef-sure/boards brings it for a board with touch); `DGX_GE_DI_REQUIRES`
  is empty, kept for the CMakeLists that name it. The loop's pace and the
  sound are `dgx_ge_freertos.h`: `dgx_ge_pace` (was `board_pace`) and
  `dgx_ge_sound_open(..., speaker.rate, volume, board_sound_start)` (was
  `board_sound_open`), whose start is as jef-sure/boards'
  `board_sound_start(source, ctx, rate_out)` (the engine gives `NULL`). The
  mixer's lock is a mutex of FreeRTOS, on the computer too, where
  jef-sure/boards fills from a task as on a board. `test_board` is
  `test_freertos`; `test_host_nvs` is gone with the NVS it tested.
- **A button by its name:** `dgx_ge_key_named("left")` is `DGX_GE_KEY_LEFT`,
  and so on for the names of a gamepad's buttons, as jef-sure/boards names a
  board's that control a program (`up`, `down`, `left`, `right`, `a`, `b`,
  `start`, `select`, and the rest of the engine's); 0 for another name. The
  buttons of any board become a game's with no table of its own.
- **`examples/hello` is a game of the editor,** laid out as the editor's
  `workflow.md` says a game is: its data in `game_data/` (the document
  `hello.json` with the game's screen and the palette UI, the robot's
  pictures in `BOT/`, the ground in `GROUND/`, `BOT.anim`, the chirp in
  `sounds/hop.wav`, now at 11025 Hz), `tools/pack.py` the packer over it as
  in the editor's games; the editor opens it. The build makes the pack, and
  git no longer keeps it; the frame's size is the document's
  (`HELLO_SCREEN_WIDTH`, `_HEIGHT`). `art/`, `anim/` and
  `tools/hello_assets.py` are gone; a script of a game's own is in
  `docs/workflow-*`, section 2.1.
- **`examples/hello` on jef-sure/boards:** the CYD (`cyd_s028r`, the
  current board), the 10" (`jc8012p4a1c`), the 7" (`jc1060p470c`), the
  4.3" (`jc4827w543c`), each a preset building in `build/<board>`, and the
  computer showing the 10" (`host`, `build/host/hello.elf`). Its Makefile is
  gone. The touch is its pointer, and the pad on the display its arrows
  where the board has none of its own (the computer has its keys); the
  board's buttons are taken by their names, BOOT as a hop. The sound is at
  the board's level. The count is logged, `hops N`, for a check of a run.
- **`examples/hello` builds inside the engine's tree again:** the engine a
  component of the project by a link `jef-sure__dgx-ge` in the build's folder
  (`EXTRA_COMPONENT_DIRS`), not `override_path`, which the component manager
  3.1 no longer resolves there (see the next).
- **The documents follow jef-sure/boards.** `docs/host-*` is the board
  `host` of jef-sure/boards for a game of the engine: what to install, the
  two lines of a project's `CMakeLists.txt`, what the computer stands in for
  and how (the keys as buttons, NVS in `build/host/flash.bin`), DGX's
  variables for a run with nobody at it (`DGX_HOST_SCRIPT`, a script of keys
  and the mouse; `DGX_HOST_QUIT_MS`, `DGX_HOST_SHOT`, `DGX_HOST_HEAP_MAX`),
  what it has not yet (typing on the keyboard on the display), what goes
  wrong. The overview's board (2.17), its
  sound and its Part 3, and the building of `docs/workflow-*` take the
  boards, `board_select.py` and its presets. The packer's `#error` of too few
  params names `main/CMakeLists.txt` alone (it named the Makefile of the
  computer too).
- **A new game in a folder of its own:** `tools/dgx_ge_new.py <folder>
  [--from hello|snake|tetris|pacman|<a game's folder>] [--engine
  registry|local|<a checkout>]` makes a project from `examples/hello` or a
  game of the editor, tied to nothing around it: renamed for the game (its
  project, program, pack, prefix in C, NVS namespace), the example's boards
  as `board_select.py` wrote them, the pack made by the build, `.clangd` and
  VS Code's settings, a README. It builds with `idf.py` as it is, for the
  boards and the computer. A game still on the engine's boards of before
  (`dgx_ge_board.h`) stops it, said so: the editor's games, until they move.
  The engine is the registry's as git keeps it; a checkout is a link
  `components/jef-sure__dgx-ge` (made when the script runs from a
  checkout), which ESP-IDF takes over the registry's: not
  `override_path`, which the component manager 3.1 no longer resolves for a
  folder of another name (ESP-IDF names the component `esp32-component-dgx-ge`,
  the manager asks for `jef-sure__dgx-ge`).

## 0.4.0 - 2026-10-23

Music by notes on synthesizers of a game's choice (a chip, the NES, FM),
the game's variables instead of an actor of settings, an actor turned by
quarters beside its mirror, ready palettes of a set, events at once in a
queue, faster touches among many tiles, and what three games of the
editor wrote alike, now the engine's. Repack: DGAN, DGSC, DGSH, DGCR,
DGDL, SOUNDS and DGMU have new versions.

- **An actor turned by quarters beside its mirror:** `rotate <degrees>`,
  `rotate to <degrees>`, an expression worked out at the step (a number, a
  param, `game_var.<name>`), the nearest multiple of 90, round the circle.
  `rotation` reads it, `its.rotation` of the one sensed, a dialog's
  condition too; in C `dgx_ge_actor_rotation`, `dgx_ge_actor_set_rotation`,
  `dgx_ge_actor_orient`, `dgx_ge_actor_picture_at`. The picture is drawn
  in that one of DGX's eight (`dgx_ge_orient_output`; items have `turn`,
  boxes swap width and height), and whatever is said in the actor's axes
  turns with it: dx, dy, velocity, acceleration, a path, the picture's
  offset, points and what is held, masks, front and back of contacts,
  `release`, `shoot`, `steer`, `sense`. The scene does not turn; with no
  turn everything is as before. 0 bytes of RAM. A body's `flip` holds the
  whole orientation (`dgx_ge_orient(flip, quarters)`; `true` is the mirror
  as before); the mask functions, `dgx_ge_image_box[_scaled]`,
  `dgx_ge_world_lay` and `dgx_ge_pockets_lay` take an orientation where they
  took a flip, a flip given meaning the mirror. A document's pictures and
  actors of a scene and a show take `"rotation": 0|90|180|270`, a crowd's
  group a rotation or `"any"`.
- **Changed (format):** DGAN 11 (steps `ROTATE` 49, `ROTATE_X` 50), DGSC 5,
  DGSH 2, DGCR 2: repack. Saves are version 4 (a world record's turn);
  saves of 2 and 3 are read, unturned.

- **The README gives what a frame costs on the boards** (the CYD and the
  Guition 10"): a frame's time and pixels in play and drawn anew, RAM free,
  static RAM and flash. `examples/hello` logs its free RAM and the cost of
  its frames once a second, as a game can. The docs name no version to add
  (`idf.py add-dependency "jef-sure/dgx-ge"`: the newest, kept by
  `dependencies.lock`).

- **A frame's time by an expression:** `frame P (speed)ms`, `frame none
  (…)ms`, `frame (<picture expr>) (…)ms`, worked out as the frame begins
  (below 1: 1 ms, above 65535: 65535); a time of constants gives the same
  bytes as before. New step `FRAME_MS` (44); DGAN stays 10. A frame's `ms`
  is read off only as a unit (`fall_ms` is a name).
- **Changed (breaking): a talk has two clocks.** `dgx_ge_talk_start`,
  `_event`, `_play`, `_field_done`, `dgx_ge_talk_view_play`, `_event`,
  `_pointer` and `_type` take the talk's own moment and the world's; timed
  lines, choices, letters and controls go by the first, `tell`, `give` and
  conditions land at the second. `dgx_ge_talk_t.ahead_ms` and the view's
  `now_ms` are gone. Fixed: what a dialog does before its first line now
  lands at the world's moment.
- **Tile cycles laid again in one call:** `dgx_ge_grid_play(grid, scene,
  now)`, marking only what changed; false when the game must lay the set
  anew.
- **Changed (format): a scene's paper in the scene.** DGSC version 3, a head
  of 32 bytes with the paper r, g, b and a flag; the packer takes it from a
  document scene's `background`; `dgx_ge_layout_scene` makes it colour 0 of
  the frame. Blobs of version 2 are refused: repack.
- **Changed (breaking for pack scripts that read `sounds/` themselves):** a
  sound a document names takes its samples from `sounds/<name>.wav` beside
  it; giving that sound samples again is refused.
- **`dgx_ge_explain.py` shows where an answer of the game would be lost**
  (a state that signals and goes on into another script, answering no event
  itself), and no longer fails on a frame whose time is a name.
- **The common glue of a game:** `dgx_ge_frame_fit()` (the frame for the
  display, the largest whole scale, centred), `dgx_ge_frame_pack_colors()`
  (every set's colours at once; the header gives `<P>_SET_COLOR_COUNT`),
  `dgx_ge_item_picture()`, `dgx_ge_item_actor()`,
  `dgx_ge_scene_show_actor()`; in `dgx_ge_board.h` `board_sound_open()` (the
  game's sound in one call) and `board_pace(t0, period_us)` (the rest of the
  period waited, at least a tick given up, on every board and on the
  computer). The engine's component requires `esp_timer`.
- **Music by notes, as the sound chips':** `Pack.add_music(name, mml)`
  (`<P>_MUSIC_<NAME>`; MML: channels A–H, instruments `@n = square 25% |
  triangle | noise` with attack/decay/sustain/release/volume, notes, lengths
  and dots, ties, `[ ]n` repeats, `$` loop point; errors by line and
  column; a document's `music` with `music/<name>.mml`). The mixer
  synthesizes it in whole numbers at its rate, in a place of its own: no
  effect takes it, `dgx_ge_mixer_stop(-1)` leaves it.
  `dgx_ge_mixer_music(m, n, fade_ms)`, `_music_now`, `_music_level`; two
  buses, `dgx_ge_mixer_effects_volume` and `_music_volume`, under the
  overall volume.
- **Scripts:** `music <name> [<time>]`, `music stop [<time>]`, `music volume
  <n>% [<time>]` (steps 45, 46; `DGX_GE_ANIM_MUSIC`, `_MUSIC_LEVEL`); the
  expression `music` (the one playing, −1 none; `dgx_ge_expr_sound`), so a
  script waits for its end with no C; `dgx_ge_anim_said_sound` hands what a
  script says of sound to the output.
- **Changed (format): SOUNDS version 2 with music** (version 1, the same
  bytes, without).
- **Changed (breaking for hand-written outputs): `dgx_ge_sound_t`** gets
  `music`, `music_now`, `music_level` after `ctx`.
- **Faster touches among many tiles:** more than 32 solids about a body
  (a game looking far for walls) were looked up point by point, tens of
  times slower; now they go into a buffer of the heap taken once at need,
  kept, grown by 16 (the stack of a game's task does not grow). A frame of
  Prince of Persia's demo that cost 90 ms on the CYD costs 21 (34 → 16 on
  the P4); the touches are the same.
- **A set of a ready palette:** `Pack.add_set(name, palette="nes" |
  "gameboy" | "pico8" | <a project's palette> | [colors])`, a document
  set's `"palette"`. Every color of its pictures is brought to the
  palette's nearest by CIE76 (the distance in CIELAB); only the colors
  taken go into the set, in the palette's order; `write` warns once a set
  how many colors were not the palette's and the farthest (picture, color,
  distance). Palettes as data in `tools/palettes/` (`nes`: the 2C02G of
  the NESdev wiki, 54 colors; `gameboy`: the DMG's four greens; `pico8`:
  its 16); a name of no palette is refused with those there are. No C, no
  RAM, the pack format the same.
- **The game's variables instead of an actor of settings:** declared in
  the pack (`Pack.add_variable(name, value)`, a document's `variables`;
  the header gives `<P>_GAME_VAR_<NAME>`), held once in the game's store
  (`dgx_ge_vars_t`, `dgx_ge_vars_open`, `dgx_ge_game_vars`; 4 bytes a
  variable). Scripts read `game_var.<name>` and write it by `set` and
  `add game_var.<name>` (steps 47, 48), the game told by `DGX_GE_ANIM_VAR`
  (17); a dialog's condition reads one, its control edits one (`control
  SLIDER game_var.volume`), a line shows them (`{game_var.<name>}`); saved
  as a chunk `VARS` (`dgx_ge_vars_save`, `_load`). A game's settings no
  longer take params of every actor (a game whose settings were an actor's
  8 params and whose people need 6: 16 bytes an actor less).
- **Rehearsals:** `dgx_ge_actor_rehearse(actor, now)` and
  `dgx_ge_actor_rehearse_event(actor, event, now)` move an actor on to
  learn where its script comes to (made again from its record, a model):
  they say nothing and write no variable. A step of the game writes one
  whether a `say` is given or not.
- **Changed (format): DGDL version 7** (an answer's and a line's flags:
  a control of a variable, a line of variables); repack.
- **Synthesizers of music to choose:** `chip` (the square, triangle and
  noise, sample for sample as before), `nes` (after the 2A03: pulses of
  12.5/25/50/75% at its timer's periods, the staircase triangle, noise long
  and short, 16 levels) and `fm` (after the OPL2: two operators, four
  waves, multipliers, levels, envelopes, feedback, the connection). A song
  says `#synth`, or takes the project's (`Pack.set_music_synth`,
  `add_music(synth=)`, a document's `synth`); neither said, **FM**.
  Instruments by name (`@2 bass = …`, `@bass`), `#tail <ms>`, sets of
  instruments as data (`#set <name>`: the project's by
  `Pack.add_music_set` or `music/sets/<name>.mml` beside a document, then
  the engine's `chip` and `msx-music`). `dgx_ge_synths(chip nes fm)` says
  which the firmware carries (FM alone unless said); a song of one left out
  plays nothing, logged once. RAM: music 60 → 68 bytes, a channel 36; with
  FM in the build 84 and 64.
- **Changed (format): DGMU version 2** for a song of the NES or FM, or with
  a tail (the synth and the tail after the tempo); the chip's without a tail
  stays version 1, the same bytes.
- **A song alone, as the mixer plays it:** `dgx_ge_synth.h`
  (`dgx_ge_song_check`, `dgx_ge_song_player_new`, `_render`, `_free`,
  `dgx_ge_music_render`); `tools/synth` builds it as a WAV writer (`make`)
  and in WebAssembly for an editor (`make wasm`); `tools/dgx_ge_music.py
  song.mml song.dgmu [--synth] [--sets]`.
- **Events at once from an actor's own step in a queue:** a second `now`
  event the game sends from the same step no longer replaces the first; they
  are taken in the order sent, each in the script the one before led to (at
  that script's next frame or `hold`, at the same moment). Depth
  `DGX_GE_ANIM_NOW_EVENTS` (4 by default; 2 bytes a place in the actor, 224
  → 232 bytes with 8 params on a 32-bit chip); one more is refused (false,
  logged once). Events at a branch point or the end are as before.
  `dgx_ge_now_events(n)` in `project_include.cmake` sets the depth for the
  whole build (1..255, said once); on the computer `DGX_GE_ANIM_NOW_EVENTS=n`
  in `GAME_DEFINES`.
- **Changed (format): a scene's music in the scene.** DGSC version 4, a head
  of 36 bytes; the packer takes the document scene's `music` (a name or
  `stop`) and `musicFade` (500 ms by default); `dgx_ge_layout_music` asks it
  of the output as the game enters the scene. Blobs of version 3 are
  refused: repack.

## 0.3.0 - 2026-10-23

Four pieces of glue a maze game had to write in C, now the engine's. A minor version: the game's answer to `game.<name>` takes one more parameter.

- **Changed (breaking): the game's answer to `game.<name>` is told who
  asks:** `dgx_ge_ask_fn(what, who, ctx)`, `who` the actor whose script
  asks (the one advanced or sent an event, one an event reaches from inside
  another's step, an actor the engine makes for a moment to play a script:
  a cell's life, a thing, a control of a dialog, valid only during the
  call); NULL when no actor asks. One function answers every actor of a
  kind about itself, with no context swapped around each call.
- **The pack's header gives the game's constants to C:** `#define
  <PREFIX>_<NAME> <number>` for each of `Pack.add_constants` and a
  document's `constants` (a negative number in parentheses). A constant
  whose header name is another thing's, or another constant's, is refused,
  naming the constant. `add_constants` takes whole 32-bit numbers only
  (`83`, or `83.0` from JSON): `2.5`, `"83"` and `True` are refused instead
  of being cut by `int()`.
- **A walker bound to an actor** (`dgx_ge_walk_bind_t`,
  `dgx_ge_walk_bind_start`, `_play`, `_want`): the actor is put at the
  walker's point at its moment with its velocity along the way, so it moves
  smoothly between calls; it is told the side it goes as that changes, at
  that moment (`turn + side`, optionally into a param), and `stop` once when
  it stands; its speed comes from a param at each cell's middle; it starts
  from where the actor stands, even between cells. While bound the binding
  moves the actor; `actor = NULL` unbinds it, from arrive too. 16 bytes
  beside the walker on a 32-bit chip; nothing in the actor.
- **`dgx_ge_collisions_hits()`**: one call a frame sends the `hit` lines of
  the actors whose masks met, both ways (damage off the param named by
  `dgx_ge_collisions_damage()`, the event to the one met, the recoil to
  itself), in the order of the bodies' handles, then masks; an optional
  function of the game changes a hit, passes it by or stops the rest; a body
  removed by an event is not touched again. `dgx_ge_collisions_set_actor()`
  puts an actor's body in as it is drawn and keeps the actor.
  `dgx_ge_collisions_actor()` takes, and `_actor_of()` returns, a non-const
  actor. The crowd sends its hits so too: meetings of one frame now go in
  the order of the bodies' handles.
- The docs link the sprite editor, now published:
  [dgx-ge-editor](https://github.com/jef-sure/dgx-ge-editor), and its description of the document format.

## 0.2.0 - 2026-10-22

Fixes after a review of 0.1.1, each with a host test that fails without it.

### The frame

- **Smoothed pictures leave no trails.** With Scale2x/3x or SFX at x2-x4 a
  changed place is sent with the points around it that its neighbours'
  smoothing looks at (one, two with SFX or at x4), and after a scroll the
  points at the edge the picture moved to are sent again. Unsmoothed,
  nothing more is sent; smoothed, some 6% more pixels at x2/x3 and 13% at
  x4.
- An overlay that stays still while the frame scrolls no longer leaves a
  copy where the display's move carried it.
- A scene change given after `dgx_ge_scene_window` in the same frame (e.g.
  `dgx_ge_grid_relay` on a scrolling map) is drawn in its place, not
  shifted twice.
- Upside down on a display that cannot turn its rows itself, the smoothed
  picture is exactly the upright one mirrored.

### Scripts and time

- **Motion no longer depends on how time is cut into `advance` calls.** The
  actor keeps what a call moves beyond 1/256 of a point (`rest_*`), so slow
  speeds and slow accelerations move at any call rate. An actor grows by 8
  bytes on a 32-bit chip.
- A `now` event sent to an actor from its own `say` starts the new script
  at that step's moment instead of corrupting the step; one stamped before
  the moment the actor has been moved to takes its motion back to it.
- `dgx_ge_layout_actor_start` sets `entered_flip` and `entered_params`;
  `dgx_ge_actor_shift` moves `entered_x`/`entered_y`.
- **Params are 32 bits** wherever they live in RAM: an actor's `params`
  and `entered_params`, a world record's, a pocket thing's, a cell life's
  own params, the numbers a dialog line shows. A moment of `now` kept in a
  param (`set drunk now + 10`) holds as long as the game's clock runs (its
  milliseconds come round after 49 days); it stopped at 32767 s, 9 h 6 min.
  `set`, `add` and a hit's damage stop at the limits of 32 bits; `set` and
  `add` take a constant up to ±2^24 (exact as a float, beyond 16 bits the
  assembler writes an expression). The pack's data stays 16-bit (starting
  values, tables, layouts, links): the pack is the same byte for byte.
  Saves are version 3 (params in 32 bits); a version 2 save still loads.
  On a 32-bit chip an actor grows by 4 bytes a param (PoP's 8 params: 192
  to 224 bytes), a world record from 24 to 28, a pocket thing from 8 to
  12, a cell life from 20 to 24, a talk from 108 to 116; PoP's `.bss` +520
  bytes on each board. API: `dgx_ge_strings_numbers` takes
  `const int32_t *`, `dgx_ge_cells_event` and `dgx_ge_cells_set` an
  `int32_t` value; `dgx_ge_param` and `dgx_ge_load_param` are new.
- `now` is exact at every whole second of the clock (it fell short of
  one after 37 h, so `now >= moment` came a frame late) and half as far
  off between them.

### Dialogs and text

- A choice the talk returns to with other answers (as many), or whose
  control swaps an answer, is laid out again (the talk counts the choices
  it shows, `choices`).
- A button before the talk view's first play no longer crashes: an empty
  text box draws nothing, and the view takes no event for a step it has
  not shown.
- Long answers wrap: the highlight covers all of an answer's lines, the
  list scrolls until it is in view, a tap on any of its lines picks it.
- A line with numbers and the list of answers have no length limits (they
  were cut at 95 and 511 bytes): kept on the heap, as long as needed, while
  shown. The talk view is 88 bytes smaller and a static 512-byte buffer is
  gone. A label's text is cut between letters, never inside one.
- The talk view marks and hit-tests its text right of a left portrait,
  where it is drawn.
- A translation may put a line's `{names}` in its own order; the packer
  refuses a name the line does not have.

### Tiles, masks, the world

- `dgx_ge_world_add` takes a free place before it evicts the oldest record
  not kept; `dgx_ge_world_boxes` makes all boxes or none.
- **The world's boxes run out like its places.** With no box free,
  `dgx_ge_world_new_box` takes the box of the oldest record not kept and
  forgets that record whole (it used to give 0, and a record went into the
  world without the things it held: a guard came back without his sword).
  `dgx_ge_world_add_holding` adds an object with a character's pockets in
  one call: a box, the record, everything moved; -1 and nothing changed when
  it cannot.
- Overlaps of more than 65535 points no longer divide by zero (`points`
  capped at 0xFFFF).
- Touches among more than 32 tile bodies are exact (new
  `dgx_ge_mask_touch_rect_where`).
- `dgx_ge_grid_push_out` goes on out of every body in the way, and returns
  false when it finds no way out.
- A scene holds up to 65535 set pieces and actors together (was 4095), in
  the same order of drawing.
- Shots look at the terrain at every point: a floor of one point is never
  passed.
- Walking: no jump when a turn is asked during a corner cut; a cut reaches
  at most one cell.
- Repeated items honour the picture's origin and mirroring.

### Sound and boards

- **The mixer keeps the game and the board's task apart itself.**
  `dgx_ge_mixer_t` has a `lock` that a platform filling from a task of its
  own sets before the task starts; every mixer call takes it, so
  `dgx_ge_mixer_output` is safe while a board sends sound. `free` keeps the
  lock. The mixer grows by 4 bytes.
- `board_sound_start` gives the mixer its task's lock;
  `board_sound_lock`/`board_sound_unlock` are gone (wrapping mixer calls in
  them would now deadlock). A failed write to the codec is logged once and
  waited out. The JC1060P470's GT911 is tried at 0x5D, then 0x14, and its
  I2C device is released after a failure. Each board names the DGX options,
  PSRAM and ESP32-P4 revision its sdkconfig needs.
- **Needs DGX 0.8** (the fonts DGX ships are all of free licenses: the host
  test of text layout takes DroidSans in place of Arial). The engine's host
  tests build DGX as DGX gives it for a computer, `host/dgx_host.mk`.
  `-ftree-switch-conversion` only under GCC. The README and the
  overviews agree on ESP-IDF 5.3 or newer (built with 6.0).

### A board a directory

Not a fix: it changes the paths a game names.

- **`boards/<board>/` holds everything about a board:** its file
  (`cyd/cyd.c`), `board.cmake` (was `boards/<board>.cmake`) and the ESP-IDF
  settings it needs, `sdkconfig.defaults`: the chip, the flash, DGX's bus
  and driver of its display, PSRAM, the Boya flash driver. A game's
  `include(.../boards/cyd.cmake)` becomes `include(.../boards/cyd/board.cmake)`.
- **An ESP32-P4 board has a file a chip revision besides:**
  `sdkconfig.defaults.rev3` (400 MHz, PSRAM at 250 MHz) and
  `sdkconfig.defaults.rev1` (below 3: `CONFIG_ESP32P4_SELECTS_REV_LESS_V3`,
  360 and 200 MHz). The JC8012P4A1C has both (`.rev1` built, not tried on
  such a board), the JC1060P470 `.rev1`.
- A game lists them before its own file, a later one over an earlier:
  `SDKCONFIG_DEFAULTS="<board>/sdkconfig.defaults;<board>/sdkconfig.defaults.rev3;sdkconfig.defaults"`.
  With the engine from the registry, copy the board's files into the
  project: ESP-IDF checks the files of the list before it downloads the
  components into `managed_components/`.

### The game on the computer

Not a fix: a board more, and the engine's first example.

- **`boards/host`: the computer as a board.** A game's own `main.c` runs in
  a window of SDL2 that shows a board's display (`HOST_DISPLAY`, `HOST_MM`;
  the 10"'s by default). The mouse is a finger of DGX-DI (its pad and
  keyboard pressed with it), the keys are buttons, an open keyboard takes
  typing, SDL audio pulls the mixer, NVS keeps to files, `vTaskDelay` shows
  the window. `DGX_GE_HOST_QUIT_MS`, `DGX_GE_HOST_SHOT` and
  `DGX_GE_HOST_INPUT` run a game with nobody at the computer.
- **`boards/host/host.mk`** builds a game for the computer from a Makefile
  that names its sources, embedded files, pack header and font requests:
  `make`, `make run`. Needs DGX 0.8.0 or newer (its `host/dgx_host.mk`),
  DGX-DI, SDL2 and GNU ld; tried on Linux only.
- **`GAME_PACK_MAKE` and `GAME_PACK_INPUTS`** of a game's Makefile: `host.mk`
  makes the pack again, when one of the inputs is newer than its header,
  before it reads the header's params, so the first `make` after the params
  grow builds with the new number.
- **No warnings of ESP-IDF 6 about a board's files**: `boards/` is the
  engine's own include directory (`BOARD_INCLUDE_DIRS` is empty now), and
  `board.cmake` gives `main` a file of the build that includes the board's.
- **`board_buttons_able`, `board_buttons()`** in `dgx_ge_board.h`: a board's
  own buttons (the computer's keys); the three boards have none.
- **`examples/hello`**: one actor on a scene, a label, a sound, a count in
  NVS; the same `main.c` for the computer (`make`) and for the CYD and both
  Guition boards (`idf.py`).
- **`docs/workflow-en.md`, `docs/workflow-ru.md`**: the way of a game from
  its data, whatever made them (a script of the packer's API, a document of
  the format `add_sprites` reads, or both), to the board: what comes out of
  the packer, the pack made again by the build, the C side, building, the
  loop of work, the errors by stage. The overview and the README link it;
  both go out in the package.
- **`docs/host-en.md`, `docs/host-ru.md`**: the build and run on the
  computer in a document of its own, from what to install to what goes
  wrong: where DGX and DGX-DI come from, every variable of a game's
  Makefile, what `host.mk` does step by step, how each part of a board is
  stood in for and why, runs with nobody at the computer, what the computer
  cannot tell, the errors and their fixes. The overview keeps a paragraph
  and the link; both go out in the package.

### The packer

- It refuses what used to pass silently: a prefix other than capitals,
  digits and `_`; header names that come out alike (`stand-1`/`stand_1`); a
  blob, animation or dialog named like the packer's own blobs (`STRINGS`,
  `GAME`, `TIMERS`, `STYLES`, `CHASE`, `SOUNDS`); an empty last script; a
  graph's side to no scene, an unknown side or transition, an exit or start
  by an entry the room lacks; frames of a set whose palettes disagree, or a
  value with no colour in its palette (a short first palette no longer
  shifts the colours).
- The pack header stops the build (`#error`) when `DGX_GE_ANIM_PARAMS` is
  below what the pack needs (a forgotten `dgx_ge_params_of_pack`).
- Errors of scripts and dialogs name their file (`add_anim`/`add_dialog`
  take `path=`).
- `.po` files with a BOM are read whole; `.po` and dialog texts are read in
  NFC.
- `write()` writes the pack, header and sounds whole or not at all; names
  given to the API are cleaned in the header; pixels are read without
  `Image.getdata` (going in Pillow 14).
- `tools/dgx_ge_font.py` is removed: DGX's `dgx_fonts.py json` reads fonts.
- A sound a document only names gets its samples from a later
  `add_sound` of the same name (it was refused as given twice).
- A translation of a line of no numbers may not show a `{name}` the line
  has not (it would have been printed as written).
- The template of translations (`write_pot`) begins with a header saying
  UTF-8, so `msginit` makes a `.po` of UTF-8 from it.
- The pack header ends with a line's end; its `#error` of too few params
  names the computer's `GAME_PACK_H` as well as `dgx_ge_params_of_pack`.
- `dgx_ge_explain.py --help`.

## 0.1.1 - 2026-10-21

The first version in the ESP Component Registry (0.1.0 was taken back: its
package carried the host tests).

- **The package is the include list and nothing else.** The component
  manager only adds the include list back after its excludes, so the
  manifest now excludes everything first; `test/` and `.gitignore` no
  longer go out.
- **`dgx_ge_params_of_pack` comes from `project_include.cmake`** and is
  called from `main/CMakeLists.txt` after `idf_component_register`, the
  path from there; that works for the engine taken from the registry,
  which is not there before `project()`. `dgx_ge.cmake` stays for a clone
  in `components/`.
- The README and the overviews tell how to take the engine from the
  registry (`idf.py add-dependency "jef-sure/dgx-ge^0.1.1"`), the boards'
  CMake snippets by their path in `managed_components/`, and the tests from
  the repository.
- **The scroll bar can be seen.** Its track has a colour of its own
  (halfway between the box's fill and its border), the bar under the chosen
  answer stops short of it, and it has an arrow at each end. The whole bar
  is one target for a finger, the box's height and 10 points past its right
  edge: a tap by an end scrolls a line, on the track above or below the
  knob a page, and the knob follows a drag (a button with the new widget
  flag `DGX_GE_WIDGET_DRAG`). It is 5 points wide; controls move left of it.
- **Input fields in dialogs.** An answer can edit a text of the game
  (`"Name" field name`, `Pack.add_field`, `dgx_ge_field_t` in the cast):
  activate starts editing, `dgx_ge_talk_view_type` takes characters from
  any keyboard, a `_` caret blinks, `dgx_ge_talk_view_editing` says where
  the field is. `Pack.add_font(..., typed=True)` marks the font that shows
  typed text: it also gets the letters of the field's keyboard layout (a
  `<pack>.typed` file beside the letters).
- **`dgx_ge_frame_cover`**: a rectangle of the display the frame does not
  send to, for something that draws there itself (a keyboard on the
  display), exact to the pixel at any scale.
- **The boards' keyboard**: `board_keyboard_open`, `_close`, `_typed` on the
  two ESP32-P4 boards, DGX-DI's keyboard taking its fingers before the
  gamepad and the game; the CYD has none.
- RAM: the talk view grows by 112 bytes on a 32-bit chip (one more widget
  for the bar, the arrows' pictures); the state of editing, 52 bytes and the
  fields' text boxes, is allocated only when a field is shown, and the
  keyboard's 0.8 KB only while it is open. The frame grows by 8 bytes.

## 0.1.0 - 2026-10-21

Needs DGX 0.7.2 or newer.

- **Games from the sprite editor's file.** `Pack.add_sprites` now reads the
  whole game, not only sets and animations: scenes (a blob `SCENE_<NAME>`
  each, opened by the new `dgx_ge_layout.h`: layers, pictures, zones,
  entries, actors started as laid, grids), the graph of scenes and its maps,
  links and the links an entry fires, and the game's own data (constants,
  timers, sounds, crops, shows, chases). The cells of a map are numbered
  through all its scenes, and a scene keeps the first link of each source
  (`dgx_ge_layout_cell_at`, `dgx_ge_layout_links_of`).
- **Names instead of numbers in scripts.** A mask may be named where one is
  expected (`masks BODY TIP`, `hit TIP on BODY`), and the game's constants
  (`Pack.add_constants`, or `constants` in the editor's file) stand wherever
  a number may, in animation scripts and in the conditions of dialogs.
- **Fonts as DGX's font requests.** `Pack.add_font` takes a size in points of
  the frame (mono, a family) or a font used as it is; `Pack.write_fonts`
  writes the requests in DGX's format beside the pack, and
  `Pack.write_letters` the letters the pack prints, numbers of placeholders
  included. `dgx_ge_fonts(<file>)` in `project_include.cmake` hands them to
  DGX; the pack's header gives `<PREFIX>_FONTS(X)` for a table by name. The
  engine's own font tool (`tools/dgx_ge_fonts.py`) is gone.
- **Smoothing** by DGX everywhere, under overlays too: `dgx_ge_frame_smooth`
  takes `DGX_GE_SMOOTH_NONE`, `_ON` (Scale2x, Scale3x, Scale2x twice at 4)
  or `_SFX`; the engine's own Scale2x is gone.
- **Boards** the games have run on, in `boards/`: the CYD and the Guition
  JC8012P4A1C and JC1060P470, with a common `dgx_ge_board.h`, a CMake
  snippet each, display, touch, on-screen pad and I2S sound. Not built by
  the library; a game takes one or copies it.
- **Dialogs** may pause the game while they are open (`pause`,
  `DGX_GE_DIALOG_PAUSE`, `dgx_ge_talk_pauses`); pictures of a layer in
  display pixels follow the frame's scale (`dgx_ge_item_t.scale`).
- **Input**: the standard game pad's buttons (B, X, Y, HOME, shoulders,
  triggers, sticks' presses), a swipe from an edge, touch in dialogs and
  widgets; `dgx_ge_input_di.h` joins a DGX-DI pointer to the engine's input.
- The frame takes what changed in DGX's overlay layer.

## 0.0.1 - 2026-10-18

- The first published version: the engine's logic whole (frame, pack,
  scene, actors and their scripts, tiles, masks, the world, dialogs, text,
  widgets, cut-scenes, saved games, the sound mixer), the tools that make a
  pack, the tests on the host and the documents. No board code: a game sets
  up its own hardware.
