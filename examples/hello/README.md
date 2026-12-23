# hello

The smallest whole game of DGX-GE: one actor on a scene. A robot walks while
an arrow is held and hops at a tap or a button, with a sound; a label counts
the hops, and the count is kept over a restart.

The same `main/main.c` builds for every board of
[jef-sure/boards](https://github.com/jef-sure/esp32-component-boards) and for
the computer, its board `host_jc8012p4a1c`. It talks to the hardware only through
`boards.h`, and asks for the parts by kind: the display, the touch, the
sound, the board's button. The boards of this example, as `board_select.py`
of jef-sure/boards chose them: the CYD (`cyd_s028r`, the current one), the
Guition JC8012P4A1C (10"), JC1060P470C (7") and JC4827W543C (4.3"), and the
computer showing the 10".

Its data are a game of the sprite editor,
[dgx-ge-editor](https://github.com/jef-sure/dgx-ge-editor), laid out as the
editor's [workflow.md](https://github.com/jef-sure/dgx-ge-editor/blob/main/workflow.md)
says a game is: open `game_data/` in the editor to change them. What the robot
does is written in Tcl, `game_data/BOT.tcl`: change it in any editor of text.

## What is where

| File | What it is |
| --- | --- |
| `main/main.c` | the game: the frame, the scene, the robot, the label, the sound, the count in NVS, the loop |
| `game_data/` | the data, the folder the editor keeps: |
| `game_data/hello.json` | the document: the kinds, the game's screen (320x200) and its colors (the palette UI: the sky, the label's ink), the sound's name |
| `game_data/BOT/*.png`, `game_data/GROUND/ground.png` | the robot's pictures and the ground, PNGs of a palette |
| `game_data/BOT.tcl` | what the robot does, in Tcl, with comments for who has not met it: its pictures, strides, the hop, its sound and its signal, what its buttons do and what leads from one to another |
| `game_data/sounds/hop.wav` | the chirp of a hop |
| `tools/pack.py` | the engine's packer over `game_data/`: `main/assets/hello.pack` and `hello_pack.h` (the build runs it) |
| `CMakeLists.txt`, `main/CMakeLists.txt`, `main/idf_component.yml` | the build, for a board and for the computer |
| `sdkconfig.defaults`, `sdkconfig.defaults.linux` | the example's own settings of ESP-IDF, after the board's: Tcl on, 8 KB of stack for `app_main`, which runs the scripts; the second for the computer alone, whose window needs more |
| `sdkconfig.defaults.<board>`, `CMakePresets.json` | the boards, as `board_select.py` wrote them: not to edit, run it again |
| `sdkconfig.<board>` | the `sdkconfig` of each board, made by its first build beside its defaults (git ignores it). It keeps what it had when the defaults change: delete it, and the next build makes it anew |

## On a board

ESP-IDF 5.5 or later; 6 reads the presets, each board builds in
`build/<board>`:

```sh
idf.py build flash monitor                        # the CYD, the current board
idf.py --preset jc8012p4a1c build flash monitor   # the 10"; jc1060p470c, the 7"; jc4827w543c, the 4.3"
```

ESP-IDF 5 does not read them:
`idf.py -B build/<board> -D SDKCONFIG=sdkconfig.<board> -D BOARD=<board> build`.

The touch, where the board has one, is the pointer: a tap hops, and the pad
on the display (DGX-DI's) gives the arrows where the board has none of its
own. The board's buttons are taken by their names: those of a gamepad's
(`left`, `a`, `start`…) as theirs, another (BOOT) as A, a hop.

The 10" needs its touch panel's firmware, which may not be given away: make
`main/jc8012p4a1c_touch.fw` from the board's package with DGX-DI's
`tools/gsl_firmware.py` (jef-sure/boards: `docs/en/touch-firmware.md`).
Without it the 10" runs with its touch off.

Another board: `python3 <boards>/tools/board_select.py <board> .`, where
`<boards>` is a checkout of jef-sure/boards or
`managed_components/jef-sure__boards` after a first build.

## On the computer

The board `host_jc8012p4a1c` of jef-sure/boards: the linux target of ESP-IDF, the display
a window of DGX as large as the 10"'s (1280x800, the game's 320x200 four
times larger), the mouse a finger on it, the keys its buttons, the
computer's sound. Needs SDL2 (`libsdl2-dev`).

```sh
idf.py --preset host_jc8012p4a1c build
./build/host_jc8012p4a1c/hello.elf
```

| Key | Button |
| --- | --- |
| the arrows, WASD | walk |
| Space, J (A); K, Backspace (B); B (the board's BOOT) | hop |
| the mouse | a finger: a click hops |

The count is kept in `build/host_jc8012p4a1c/flash.bin`; delete it to start
from zero. Another board in the window is another computer beside this one:
`board_select.py host --as cyd_s028r .` makes `host_cyd_s028r` (320x240) and
makes it current, `idf.py --preset host_cyd_s028r build` builds it.

With nobody at the computer: `DGX_HOST_SCRIPT` plays a file of keys and the
mouse, `DGX_HOST_QUIT_MS` ends the program, `DGX_HOST_SHOT` keeps the
window's last picture (the engine's `docs/host-en.md`, section 7):

```sh
printf '300 key down Right\n1300 key up Right\n1600 key down Space\n1650 key up Space\n' > hop.script
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy DGX_HOST_SCRIPT=hop.script DGX_HOST_QUIT_MS=2500 \
    DGX_HOST_SHOT=hello.ppm ./build/host_jc8012p4a1c/hello.elf
```

## The pack again

The build makes it whenever something in `game_data/` is newer than it, as it
configures, for a board and for the computer alike. It needs the system's
python3 with Pillow, and a C compiler of the computer (`cc`): the scripts in
Tcl are compiled by DGX's compiler, which is built once and kept in
`~/.cache/dgx-ge`. A command misspelled in `BOT.tcl` stops the build with the
line; a `$NAME` misspelled is told in the log of the game as the robot comes
to it:

```
hello.pack: BOT.tcl:34: invalid command name "fraem"
E (1701) dgx-ge: BOT.tcl:58: can't read "dwon": no such variable
```

By hand, after a first build, which has downloaded what the packer needs
(`../..` is the engine's folder, `DGX_DIR` that of DGX, whose compiler compiles
the scripts, `FM_SYNTHESIZER_DIR` that of fm-synthesizer, whose tools make the
samples of the sound):

```sh
DGX_DIR=managed_components/jef-sure__dgx FM_SYNTHESIZER_DIR=managed_components/jef-sure__fm-synthesizer \
    python3 tools/pack.py ../..
```

Checkouts serve as well, and those beside the engine's
(`esp32-component-dgx`, `esp32-component-fm-synthesizer`) are found without
the variables. With a checkout of fm-synthesizer there the build takes it too,
and downloads none.

The firmware has only the commands of Tcl its scripts call; a command more in
`BOT.tcl` is there after the next build.

## A game of your own from it

`python3 ../../tools/dgx_ge_new.py <folder>` makes a project of its own
from this example, anywhere, renamed for the game: see the engine's README.
