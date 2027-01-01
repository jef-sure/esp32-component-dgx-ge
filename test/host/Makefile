# Host tests of the core of DGX-GE, the part that is plain C.
# Run: make -C components/dgx-ge/test/host
#
# DGX is taken from the managed component of the project the engine sits in, else from a checkout next to the
# engine's (../esp32-component-dgx); DGX=<path> takes another copy.

ROOT    := ../..
DGX     ?= $(firstword $(wildcard $(ROOT)/../../managed_components/jef-sure__dgx) $(ROOT)/../esp32-component-dgx)
CC      ?= gcc
CFLAGS  ?= -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer
CFLAGS  += -std=gnu11 -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare
PYTHON  ?= python3
BUILD   := build

TESTS := test_pack test_scene test_frame test_anim test_mask test_tiles test_world test_save test_shots test_pockets test_cells test_graph test_timers test_show test_chase test_walk test_walk_bind test_dialog test_talk_tcl test_text test_label test_sounds test_music test_talk_view test_crowd test_input test_layout test_hits test_now test_now_2 test_glue test_freertos test_game_vars test_orient test_keys test_going test_board test_take test_things test_rooms test_touch test_roamers test_ticks test_course test_tcl_actor test_tcl_parity test_scripts

# what of DGX the engine stands on, as DGX gives it for a computer (DGX 0.8: host/dgx_host.mk, its sources by group, the
# stubs of ESP-IDF); its fonts each test names
include $(DGX)/host/dgx_host.mk
DGX_SRCS := $(DGX_HOST_SRCS_SCREEN) $(DGX_HOST_SRCS_DRAW) $(DGX_HOST_SRCS_VSCREEN) $(DGX_HOST_SRCS_TEXT) $(DGX_HOST_SRCS_MORPH) $(DGX_HOST_SRCS_FB)
DGX_FLAGS := $(DGX_HOST_CPPFLAGS) -Wno-format
CPPFLAGS += -I$(ROOT)/include -I$(BUILD) $(DGX_FLAGS)
# the params an actor keeps, as the test pack needs them (TEST_ANIM_PARAMS; its header stops a build of fewer), as a
# game's build takes them from its pack (dgx_ge_params_of_pack)
ANIM_PARAMS := 8
CPPFLAGS += -DDGX_GE_ANIM_PARAMS=$(ANIM_PARAMS)
# the count of the owner line of the actor's commands, which the Makefile writes into it below
CPPFLAGS += -DDGX_GE_TCL_OWNER_PARAMS=$(ANIM_PARAMS)
# the events at once an actor's own say may give in one step, as a game's build says them (dgx_ge_now_events): the
# engine's default said aloud; test_now_2 is built with 2
CPPFLAGS += -DDGX_GE_ANIM_NOW_EVENTS=4
# fm-synthesizer, the mixer of the sounds and the music, as DGX is found: the managed component of the project the engine
# sits in, else a checkout next to the engine's (../esp32-component-fm-synthesizer); FM_SYNTH=<path> takes another copy
FM_SYNTH ?= $(firstword $(wildcard $(ROOT)/../../managed_components/jef-sure__fm-synthesizer) $(ROOT)/../esp32-component-fm-synthesizer)
include $(FM_SYNTH)/host/fm_synth_host.mk
CPPFLAGS += $(FM_SYNTH_HOST_CPPFLAGS)
# the packer takes its tools from the same copy
export FM_SYNTHESIZER_DIR := $(FM_SYNTH_ROOT)
SYNTH_TOOLS := $(ROOT)/tools/dgx_ge_synth.py $(wildcard $(FM_SYNTH_ROOT)/tools/*.py) $(wildcard $(FM_SYNTH_ROOT)/tools/music_sets/*.mml)
# the synthesizers of music, as a game's build says them (fm_synth_use): all three
SYNTHS   := -DFM_SYNTH_CHIP=1 -DFM_SYNTH_NES=1 -DFM_SYNTH_FM=1
CPPFLAGS += $(SYNTHS)
# the display input DGX-DI, as DGX is found: the managed component of the project the engine sits in, a component
# beside the engine (named as ESP-IDF names it, or not), or a checkout next to the engine's; the join of its touch
# with the input (dgx_ge_input_di.h) is tested then, without it that test is skipped
DI      ?= $(firstword $(wildcard $(ROOT)/../../managed_components/jef-sure__dgx-di) $(wildcard $(ROOT)/../jef-sure__dgx-di) $(wildcard $(ROOT)/../dgx-di) $(wildcard $(ROOT)/../esp32-component-dgx-di))
DI_SRCS := $(if $(DI),$(DI)/src/dgx_di_touch.c)
DI_FLAGS := $(if $(DI),-I$(DI)/include)
# dgx-ui, the talks' widgets, as DGX is found: the managed component of the project the engine sits in, else a
# checkout next to the engine's (../esp32-component-dgx-ui); DGX_UI=<path> takes another copy. Built once into a
# library of the tests' flags, which every test links after the engine's sources (the frame composes its trees)
DGX_UI  ?= $(firstword $(wildcard $(ROOT)/../../managed_components/jef-sure__dgx-ui) $(ROOT)/../esp32-component-dgx-ui)
include $(DGX_UI)/host/dgx_ui_host.mk
CPPFLAGS += $(DGX_UI_HOST_CPPFLAGS)
UI_OBJS := $(patsubst $(DGX_UI_ROOT)/src/%.c,$(BUILD)/dgx_ui/%.o,$(DGX_UI_HOST_SRCS))
UI_LIB  := $(BUILD)/libdgx_ui.a
ENGINE_SRCS := $(addprefix $(ROOT)/src/, dgx_ge_image.c dgx_ge_frame.c dgx_ge_scene.c) $(UI_LIB)
HEADERS := $(wildcard $(ROOT)/include/*.h) $(wildcard $(ROOT)/src/*.h) $(wildcard $(FM_SYNTH_ROOT)/include/*.h) check.h

# the tools that make or run scripts in Tcl: with the compiler of this DGX, built once here
TCL_PYTHON = CC=$(CC) DGX_DIR=$(abspath $(DGX)) XDG_CACHE_HOME=$(abspath $(BUILD))/cache $(PYTHON)

all: $(addprefix run-, $(TESTS)) run-sprites run-scenes run-strings-rules run-talk-rules run-text-layout run-pack-rules run-palettes run-music-rules run-now-rules run-game-vars run-orient-rules run-going-rules run-kinds run-translate run-translate-talks run-new run-build-of-game run-new-names run-log-statement

$(BUILD)/dgx_ui/%.o: $(DGX_UI_ROOT)/src/%.c | $(BUILD)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(CFLAGS) -c $< -o $@

$(UI_LIB): $(UI_OBJS)
	$(AR) rcs $@ $^

# every test links it after the engine's sources: made before any of them, whatever the rule of each names
$(addprefix $(BUILD)/,$(TESTS)): $(UI_LIB)

run-test_pack: $(BUILD)/test_pack
	./$< $(BUILD)/test.pack

run-test_anim: $(BUILD)/test_anim
	./$< $(BUILD)/test.pack

run-test_shots: $(BUILD)/test_shots $(BUILD)/test.pack
	./$(BUILD)/test_shots $(BUILD)/test.pack

run-test_pockets: $(BUILD)/test_pockets $(BUILD)/test.pack
	./$(BUILD)/test_pockets $(BUILD)/test.pack

run-test_cells: $(BUILD)/test_cells $(BUILD)/test.pack
	./$(BUILD)/test_cells $(BUILD)/test.pack

run-test_graph: $(BUILD)/test_graph $(BUILD)/test.pack
	./$(BUILD)/test_graph $(BUILD)/test.pack

run-test_timers: $(BUILD)/test_timers $(BUILD)/test.pack
	./$(BUILD)/test_timers $(BUILD)/test.pack

run-test_show: $(BUILD)/test_show $(BUILD)/test.pack
	./$(BUILD)/test_show $(BUILD)/test.pack

run-test_crowd: $(BUILD)/test_crowd $(BUILD)/test.pack
	./$(BUILD)/test_crowd $(BUILD)/test.pack

run-test_orient: $(BUILD)/test_orient $(BUILD)/orient/orient.pack
	./$(BUILD)/test_orient $(BUILD)/orient/orient.pack

run-test_take: $(BUILD)/test_take $(BUILD)/test.pack
	./$(BUILD)/test_take $(BUILD)/test.pack

run-test_things: $(BUILD)/test_things $(BUILD)/test.pack
	./$(BUILD)/test_things $(BUILD)/test.pack

run-test_rooms: $(BUILD)/test_rooms $(BUILD)/rooms/rooms.pack
	./$(BUILD)/test_rooms $(BUILD)/rooms/rooms.pack

run-test_touch: $(BUILD)/test_touch $(BUILD)/touch/touch.pack
	./$(BUILD)/test_touch $(BUILD)/touch/touch.pack

run-test_roamers: $(BUILD)/test_roamers $(BUILD)/rooms/rooms.pack
	./$(BUILD)/test_roamers $(BUILD)/rooms/rooms.pack

run-test_course: $(BUILD)/test_course $(BUILD)/course/course.pack
	./$(BUILD)/test_course $(BUILD)/course/course.pack

run-test_board: $(BUILD)/test_board
	./$<

run-test_going: $(BUILD)/test_going $(BUILD)/test.pack
	./$(BUILD)/test_going $(BUILD)/test.pack

run-test_keys: $(BUILD)/test_keys $(BUILD)/keys/keys.pack
	./$(BUILD)/test_keys $(BUILD)/keys/keys.pack

run-test_hits: $(BUILD)/test_hits $(BUILD)/test.pack
	./$(BUILD)/test_hits $(BUILD)/test.pack

run-test_now: $(BUILD)/test_now $(BUILD)/test.pack
	./$(BUILD)/test_now $(BUILD)/test.pack

run-test_now_2: $(BUILD)/test_now_2 $(BUILD)/test.pack
	./$(BUILD)/test_now_2 $(BUILD)/test.pack

run-test_layout: $(BUILD)/test_layout $(BUILD)/layout/layout.pack
	./$(BUILD)/test_layout $(BUILD)/layout/layout.pack

run-test_chase: $(BUILD)/test_chase $(BUILD)/test.pack
	./$(BUILD)/test_chase $(BUILD)/test.pack

run-test_walk: $(BUILD)/test_walk
	./$(BUILD)/test_walk

run-test_walk_bind: $(BUILD)/test_walk_bind $(BUILD)/test.pack
	./$(BUILD)/test_walk_bind $(BUILD)/test.pack

run-test_dialog: $(BUILD)/test_dialog $(BUILD)/test.pack
	./$(BUILD)/test_dialog $(BUILD)/test.pack

run-test_game_vars: $(BUILD)/test_game_vars $(BUILD)/test.pack
	./$(BUILD)/test_game_vars $(BUILD)/test.pack

run-test_text: $(BUILD)/test_text
	./$(BUILD)/test_text

run-test_label: $(BUILD)/test_label
	./$(BUILD)/test_label

run-test_input: $(BUILD)/test_input
	./$(BUILD)/test_input

run-test_sounds: $(BUILD)/test_sounds $(BUILD)/test.pack $(BUILD)/synth/synth.sounds
	./$(BUILD)/test_sounds $(BUILD)/test.pack $(BUILD)/synth/synth.sounds

run-test_music: $(BUILD)/test_music
	./$< $(BUILD)/music

run-test_talk_view: $(BUILD)/test_talk_view $(BUILD)/test.pack
	./$(BUILD)/test_talk_view $(BUILD)/test.pack

run-test_world: $(BUILD)/test_world $(BUILD)/test.pack
	./$(BUILD)/test_world $(BUILD)/test.pack

run-test_save: $(BUILD)/test_save $(BUILD)/test.pack
	./$(BUILD)/test_save $(BUILD)/test.pack

run-test_mask: $(BUILD)/test_mask $(BUILD)/test.pack
	./$(BUILD)/test_mask

run-test_tiles: $(BUILD)/test_tiles $(BUILD)/test.pack
	./$(BUILD)/test_tiles

run-test_glue: $(BUILD)/test_glue $(BUILD)/test.pack $(BUILD)/few.pack
	./$(BUILD)/test_glue $(BUILD)/test.pack $(BUILD)/few.pack

run-test_freertos: $(BUILD)/test_freertos $(BUILD)/test.pack
	./$(BUILD)/test_freertos $(BUILD)/test.pack

run-%: $(BUILD)/%
	./$<

$(BUILD)/test.pack $(BUILD)/test_pack.h $(BUILD)/test_sounds.h &: make_test_pack.py test.po $(shell find kinds/test -type f) $(wildcard $(ROOT)/tools/*.py) $(wildcard $(ROOT)/src/tcl/*.tcmd) $(SYNTH_TOOLS) | $(BUILD)
	$(TCL_PYTHON) -I make_test_pack.py $(BUILD)/test.pack $(BUILD)/test_pack.h

$(BUILD)/test_pack: test_pack.c $(ROOT)/src/dgx_ge_pack.c $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_pack.c $(ROOT)/src/dgx_ge_pack.c -o $@

# a pack of sets of a few colors and pictures of 4 bits only, for the room the maps of colors take
$(BUILD)/few.pack $(BUILD)/few_pack.h &: make_few_pack.py $(ROOT)/tools/dgx_ge_pack.py | $(BUILD)
	$(PYTHON) -I make_few_pack.py $(BUILD)/few.pack $(BUILD)/few_pack.h

# what every game wrote alike between its pack and the screen: the frame for the display, the colors of the sets, actors as items
$(BUILD)/test_glue: test_glue.c $(ROOT)/src/dgx_ge_glue.c $(ROOT)/src/dgx_ge_pack.c $(ENGINE_SRCS) $(BUILD)/test_pack.h $(BUILD)/few_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_glue.c $(ROOT)/src/dgx_ge_glue.c $(ROOT)/src/dgx_ge_pack.c $(ENGINE_SRCS) $(DGX_SRCS) -lm -o $@

# the engine on FreeRTOS (dgx_ge_pace.h) and the sound of a pack there, over a board of the test's own (its sound, its clock, its pause): the
# test's stubs before DGX's (the mutex, the pause, the clock)
FREERTOS_SRCS := $(ROOT)/src/dgx_ge_freertos.c $(FM_SYNTH_ROOT)/src/fm_synth_freertos.c $(FM_SYNTH_HOST_SRCS)
FREERTOS_DEPS := $(FREERTOS_SRCS) $(wildcard stubs/*.h stubs/*/*.h) $(HEADERS)
$(BUILD)/test_freertos: test_freertos.c $(FREERTOS_DEPS) $(ROOT)/src/dgx_ge_pack.c $(BUILD)/test_pack.h | $(BUILD)
	$(CC) -Istubs $(CPPFLAGS) $(CFLAGS) test_freertos.c $(FREERTOS_SRCS) $(ROOT)/src/dgx_ge_pack.c -o $@ -pthread

# a header checked in the languages ESP-IDF builds in, no warning let by
HEADER_C    = $(CC) -Wall -Wextra -Werror -Wno-unused-parameter -Wno-sign-compare -Istubs $(CPPFLAGS) -fsyntax-only
HEADER_CXX  = $(CXX) -Wall -Wextra -Werror -Wno-unused-parameter -Wno-sign-compare -Wno-missing-field-initializers -Istubs $(CPPFLAGS) -x c++ -fsyntax-only

# a game on the names of fm-synthesizer: in C and in C++ its two files linked; then every header of the engine,
# each before the headers of fm-synthesizer
NEW_NAMES_HEADERS := $(filter-out $(if $(DI),,dgx_ge_input_di.h),$(notdir $(wildcard $(ROOT)/include/*.h)))
$(BUILD)/dgx_ge_freertos.o: $(ROOT)/src/dgx_ge_freertos.c $(FREERTOS_DEPS) | $(BUILD)
	$(CC) -Istubs $(CPPFLAGS) $(CFLAGS) -c $< -o $@
run-new-names: $(BUILD)/dgx_ge_freertos.o
	$(CC) $(CPPFLAGS) $(CFLAGS) -Werror test_new_names.c test_new_names_board.c $< -o $(BUILD)/test_new_names
	./$(BUILD)/test_new_names
	$(CXX) $(CPPFLAGS) $(filter-out -std=%,$(CFLAGS)) -std=gnu++20 -Werror -x c++ test_new_names.c test_new_names_board.c -x none $< -o $(BUILD)/test_new_names_cxx
	./$(BUILD)/test_new_names_cxx
	@set -e; for h in $(NEW_NAMES_HEADERS); do \
	    $(HEADER_C) $(DI_FLAGS) -std=gnu23 "-DENGINE_HEADER=\"$$h\"" test_new_names.c; \
	    $(HEADER_CXX) $(DI_FLAGS) -std=gnu++26 "-DENGINE_HEADER=\"$$h\"" test_new_names.c; \
	done
	@echo "test_new_names.c: ok in C and in C++, after each header of the engine"

$(BUILD)/test_scene: test_scene.c $(ENGINE_SRCS) $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_scene.c $(ENGINE_SRCS) $(DGX_SRCS) -lm -o $@

$(BUILD)/test_frame: test_frame.c $(ENGINE_SRCS) $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_frame.c $(ENGINE_SRCS) $(DGX_SRCS) $(DGX)/src/fonts/GLCD5x7.c -lm -o $@

# DGX's Tcl, built once into a library (the Tcl part below): an actor steps by its light context, so each
# test of the actors links it
TCL_OBJS  := $(patsubst $(DGX_ROOT)/src/tcl/%.c,$(BUILD)/dgx_tcl/%.o,$(DGX_HOST_SRCS_TCL))
TCL_LIB   := $(BUILD)/libdgx_tcl.a
# the scripts: what draws from pockets and lays into the world goes with them, and the Tcl library
ANIM_SRCS := $(ROOT)/src/dgx_ge_anim.c $(ROOT)/src/dgx_ge_mask.c $(ROOT)/src/dgx_ge_pockets.c $(ROOT)/src/dgx_ge_world.c $(ROOT)/src/dgx_ge_cells.c $(ROOT)/src/dgx_ge_links.c $(ROOT)/src/dgx_ge_graph.c $(ROOT)/src/dgx_ge_game.c $(ROOT)/src/dgx_ge_timers.c $(ROOT)/src/dgx_ge_save.c $(TCL_LIB)

# the whole engine that plays packs, with its commands of Tcl, built once into a library of the tests' flags: what a test
# needs of it is taken; image, frame and scene it links itself (ENGINE_SRCS)
SCRIPTED_OBJS := $(patsubst $(ROOT)/src/%.c,$(BUILD)/scripted/%.o,$(filter-out $(addprefix $(ROOT)/src/dgx_ge_,image.c frame.c scene.c di.c board.c freertos.c),$(wildcard $(ROOT)/src/*.c))) \
                 $(addprefix $(BUILD)/scripted/,dgx_ge_actor_tcl.o dgx_ge_music_tcl.o dgx_ge_timer_tcl.o)
SCRIPTED_LIB  := $(BUILD)/libscripted.a
SCRIPTED      := $(SCRIPTED_LIB) $(TCL_LIB)

$(BUILD)/test_tiles: test_tiles.c pack_scripts.h $(ENGINE_SRCS) $(ROOT)/src/dgx_ge_tiles.c $(SCRIPTED) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_tiles.c $(ENGINE_SRCS) $(ROOT)/src/dgx_ge_tiles.c $(SCRIPTED) $(DGX_SRCS) -lm -o $@

$(BUILD)/test_things: test_things.c pack_scripts.h $(ENGINE_SRCS) $(SCRIPTED) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_things.c $(SCRIPTED) $(ENGINE_SRCS) $(DGX_SRCS) -lm -o $@

# the rooms of a map (a pack of its own)
$(BUILD)/rooms/rooms.pack $(BUILD)/rooms/rooms_pack.h &: make_rooms_pack.py $(wildcard kinds/rooms/*.tcl) $(wildcard $(ROOT)/tools/*.py) $(wildcard $(ROOT)/src/tcl/*.tcmd) | $(BUILD)
	mkdir -p $(BUILD)/rooms
	$(TCL_PYTHON) -I make_rooms_pack.py $(BUILD)/rooms/rooms.pack $(BUILD)/rooms/rooms_pack.h

$(BUILD)/test_rooms: test_rooms.c pack_scripts.h $(ENGINE_SRCS) $(SCRIPTED) $(BUILD)/rooms/rooms_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) -I$(BUILD)/rooms $(CFLAGS) test_rooms.c $(SCRIPTED) $(ENGINE_SRCS) $(DGX_SRCS) -lm -o $@

$(BUILD)/test_roamers: test_roamers.c pack_scripts.h $(ENGINE_SRCS) $(SCRIPTED) $(BUILD)/rooms/rooms_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) -I$(BUILD)/rooms $(CFLAGS) test_roamers.c $(SCRIPTED) $(ENGINE_SRCS) $(DGX_SRCS) -lm -o $@

# what the masks of an actor touch, asked by its script (a pack of its own)
$(BUILD)/touch/touch.pack $(BUILD)/touch/touch_pack.h &: make_touch_pack.py $(wildcard kinds/touch/*.tcl) $(wildcard $(ROOT)/tools/*.py) $(wildcard $(ROOT)/src/tcl/*.tcmd) | $(BUILD)
	mkdir -p $(BUILD)/touch
	$(TCL_PYTHON) -I make_touch_pack.py $(BUILD)/touch/touch.pack $(BUILD)/touch/touch_pack.h

$(BUILD)/test_touch: test_touch.c pack_scripts.h $(ENGINE_SRCS) $(SCRIPTED) $(BUILD)/touch/touch_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) -I$(BUILD)/touch $(CFLAGS) test_touch.c $(SCRIPTED) $(ENGINE_SRCS) $(DGX_SRCS) -lm -o $@

# the course of a game (a pack of its own)
$(BUILD)/course/course.pack $(BUILD)/course/course_pack.h &: make_course_pack.py $(wildcard kinds/course/*.tcl) $(wildcard $(ROOT)/tools/*.py) $(wildcard $(ROOT)/src/tcl/*.tcmd) | $(BUILD)
	mkdir -p $(BUILD)/course
	$(TCL_PYTHON) -I make_course_pack.py $(BUILD)/course/course.pack $(BUILD)/course/course_pack.h

$(BUILD)/test_course: test_course.c pack_scripts.h $(ENGINE_SRCS) $(SCRIPTED) $(BUILD)/course/course_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) -I$(BUILD)/course $(CFLAGS) test_course.c $(SCRIPTED) $(ENGINE_SRCS) $(DGX_SRCS) -lm -o $@

$(BUILD)/test_ticks: test_ticks.c $(ROOT)/src/dgx_ge_ticks.c $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_ticks.c $(ROOT)/src/dgx_ge_ticks.c -o $@

$(BUILD)/test_mask: test_mask.c $(ROOT)/src/dgx_ge_mask.c $(ROOT)/src/dgx_ge_pack.c $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_mask.c $(ROOT)/src/dgx_ge_mask.c $(ROOT)/src/dgx_ge_pack.c -o $@

$(BUILD)/test_anim: test_anim.c pack_scripts.h $(SCRIPTED) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_anim.c $(SCRIPTED) -lm -o $@

$(BUILD)/test_hits: test_hits.c pack_scripts.h $(SCRIPTED) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_hits.c $(SCRIPTED) -lm -o $@

# events at once from an actor's own say, with the queue the Makefile says (and with one of 2: test_now_2, below)
$(BUILD)/test_now: test_now.c pack_scripts.h $(SCRIPTED) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_now.c $(SCRIPTED) -lm -o $@

# a sheet of the pictures of a pack, to look at: build/pack_sheet <pack> <first> <count> <set> <out.ppm>
$(BUILD)/pack_sheet: pack_sheet.c $(ROOT)/src/dgx_ge_pack.c $(ROOT)/src/dgx_ge_image.c $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) pack_sheet.c $(ROOT)/src/dgx_ge_pack.c $(ROOT)/src/dgx_ge_image.c $(DGX_SRCS) -lm -o $@

$(BUILD):
	mkdir -p $@

clean:
	rm -rf $(BUILD)

.PHONY: all clean run-log-statement run-new-names run-strings-rules run-talk-rules run-text-layout run-pack-rules run-music-rules run-now-rules run-game-vars run-palettes run-orient-rules run-build-of-game

# dgx_ge_now_events of project_include.cmake, by cmake -P
run-now-rules:
	$(PYTHON) -I test_now_events.py

run-pack-rules: | $(BUILD)
	$(TCL_PYTHON) -I test_pack_rules.py

# a set of a ready palette (tools/palettes/, a document's palettes): the packer brings the pictures' colors to it
run-palettes: | $(BUILD)
	$(PYTHON) -I test_palettes.py

run-text-layout: $(BUILD)/text_lay
	DGX=$(DGX) $(PYTHON) -I test_text_layout.py $(BUILD)/text_lay

# strings, their translations and letters, the text fields
run-strings-rules: | $(BUILD)
	$(TCL_PYTHON) -I test_strings_rules.py

# dialogs in Tcl, as the packer makes them
run-talk-rules: | $(BUILD)
	$(TCL_PYTHON) -I test_talk_rules.py

# the game's variables in the tools: the packer, scripts, dialogs
run-game-vars: | $(BUILD)
	$(TCL_PYTHON) -I test_game_vars.py

# an actor's orientation in the packer: a show, a crowd
run-orient-rules: | $(BUILD)
	$(TCL_PYTHON) -I test_orient_rules.py

# a graph of scenes in the packer: its exits, their time, the rules of its maps
run-going-rules: | $(BUILD)
	$(TCL_PYTHON) -I test_going_rules.py

# kinds whose scripts are Tcl: the packer compiles them with the compiler of DGX, which it builds into the cache of the
# tests; the pack of kinds/ in build/kinds/. The kinds shown in the documents of docs/ are packed with them, then played
run-kinds: $(BUILD)/test_examples $(BUILD)/test_doc_c | $(BUILD)
	$(TCL_PYTHON) -I test_kinds.py
	./$(BUILD)/test_examples $(BUILD)/kinds/examples
	./$(BUILD)/test_doc_c $(BUILD)/kinds/examples

# a new game made from an example (tools/dgx_ge_new.py)
run-new:
	$(PYTHON) -I test_new.py

# what the engine gives the build of a game (project_include.cmake), by real configurations of cmake
run-build-of-game:
	CC=$(CC) $(PYTHON) -I test_build.py

run-sprites: | $(BUILD)
	$(TCL_PYTHON) -I test_sprites.py

$(BUILD)/test_world: test_world.c pack_scripts.h $(SCRIPTED) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_world.c $(SCRIPTED) -lm -o $@

$(BUILD)/test_save: test_save.c pack_scripts.h $(SCRIPTED) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_save.c $(SCRIPTED) -lm -o $@

$(BUILD)/test_shots: test_shots.c pack_scripts.h $(ROOT)/src/dgx_ge_shots.c $(SCRIPTED) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_shots.c $(ROOT)/src/dgx_ge_shots.c $(SCRIPTED) -lm -o $@

$(BUILD)/test_pockets: test_pockets.c pack_scripts.h $(SCRIPTED) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_pockets.c $(SCRIPTED) -lm -o $@

$(BUILD)/test_cells: test_cells.c pack_scripts.h $(SCRIPTED) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_cells.c $(SCRIPTED) -lm -o $@

$(BUILD)/test_graph: test_graph.c pack_scripts.h $(SCRIPTED) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_graph.c $(SCRIPTED) -lm -o $@

$(BUILD)/test_timers: test_timers.c pack_scripts.h $(SCRIPTED) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_timers.c $(SCRIPTED) -lm -o $@

# the scenes of the editor's file: the packer's checks (test_scenes.py), and the pack the engine's test opens
$(BUILD)/layout/layout.pack $(BUILD)/layout/layout_pack.h &: test_scenes.py $(wildcard $(ROOT)/tools/*.py) $(wildcard $(ROOT)/src/tcl/*.tcmd) | $(BUILD)
	$(TCL_PYTHON) -I test_scenes.py

run-scenes: $(BUILD)/layout/layout.pack

$(BUILD)/test_layout: test_layout.c pack_scripts.h $(ROOT)/src/dgx_ge_layout.c $(ROOT)/src/dgx_ge_tiles.c $(SCRIPTED) $(BUILD)/layout/layout_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) -I$(BUILD)/layout $(CFLAGS) test_layout.c $(ROOT)/src/dgx_ge_layout.c $(ROOT)/src/dgx_ge_tiles.c $(SCRIPTED) $(ENGINE_SRCS) $(DGX_SRCS) -lm -o $@

$(BUILD)/test_crowd: test_crowd.c pack_scripts.h $(ROOT)/src/dgx_ge_crowd.c $(ROOT)/src/dgx_ge_tiles.c $(SCRIPTED) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_crowd.c $(ROOT)/src/dgx_ge_crowd.c $(ROOT)/src/dgx_ge_tiles.c $(SCRIPTED) $(ENGINE_SRCS) $(DGX_SRCS) -lm -o $@

# an actor's orientation, its mirror and its quarter turn: drawn, its masks, its scripts, what keeps it (a pack of its own)
$(BUILD)/orient/orient.pack $(BUILD)/orient/orient_pack.h &: make_orient_pack.py $(wildcard kinds/orient/*.tcl) $(wildcard $(ROOT)/tools/*.py) $(wildcard $(ROOT)/src/tcl/*.tcmd) | $(BUILD)
	mkdir -p $(BUILD)/orient
	$(TCL_PYTHON) -I make_orient_pack.py $(BUILD)/orient/orient.pack $(BUILD)/orient/orient_pack.h
ORIENT_SRCS := $(ROOT)/src/dgx_ge_crowd.c $(ROOT)/src/dgx_ge_tiles.c $(ROOT)/src/dgx_ge_show.c $(ROOT)/src/dgx_ge_glue.c $(SCRIPTED) $(ENGINE_SRCS)
$(BUILD)/test_orient: test_orient.c $(ORIENT_SRCS) $(BUILD)/orient/orient_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) -I$(BUILD)/orient $(CFLAGS) test_orient.c $(ORIENT_SRCS) $(DGX_SRCS) -lm -o $@

# things taken as their kinds say
$(BUILD)/test_take: test_take.c pack_scripts.h $(SCRIPTED) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_take.c $(SCRIPTED) -lm -o $@

# the board's buttons as the engine's keys, over a board made by the test (board_stub/boards.h)
$(BUILD)/test_board: test_board.c $(ROOT)/src/dgx_ge_board.c $(ROOT)/src/dgx_ge_input.c board_stub/boards.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) -Iboard_stub $(CFLAGS) test_board.c $(ROOT)/src/dgx_ge_board.c $(ROOT)/src/dgx_ge_input.c -lm -o $@

# tints of the frame in layers, transitions between scenes played on it, a script's tint
$(BUILD)/test_going: test_going.c pack_scripts.h $(ENGINE_SRCS) $(SCRIPTED) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_going.c $(ENGINE_SRCS) $(SCRIPTED) $(DGX_SRCS) -lm -o $@

# the keys rules of an animation: what the buttons make of an actor once a tick (a pack of its own)
$(BUILD)/keys/keys.pack $(BUILD)/keys/keys_pack.h &: make_keys_pack.py $(wildcard kinds/keys/*.tcl) $(wildcard $(ROOT)/tools/*.py) $(wildcard $(ROOT)/src/tcl/*.tcmd) | $(BUILD)
	mkdir -p $(BUILD)/keys
	$(TCL_PYTHON) -I make_keys_pack.py $(BUILD)/keys/keys.pack $(BUILD)/keys/keys_pack.h
$(BUILD)/test_keys: test_keys.c pack_scripts.h $(SCRIPTED) $(BUILD)/keys/keys_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) -I$(BUILD)/keys $(CFLAGS) test_keys.c $(SCRIPTED) -lm -o $@

$(BUILD)/test_show: test_show.c pack_scripts.h $(ROOT)/src/dgx_ge_show.c $(ROOT)/src/dgx_ge_glue.c $(SCRIPTED) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_show.c $(ROOT)/src/dgx_ge_show.c $(ROOT)/src/dgx_ge_glue.c $(SCRIPTED) $(ENGINE_SRCS) $(DGX_SRCS) -lm -o $@

$(BUILD)/test_chase: test_chase.c $(ROOT)/src/dgx_ge_chase.c $(ROOT)/src/dgx_ge_pack.c $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_chase.c $(ROOT)/src/dgx_ge_chase.c $(ROOT)/src/dgx_ge_pack.c $(ENGINE_SRCS) $(DGX_SRCS) -lm -o $@

# the walker moves an actor bound to it: the scripts go with it
$(BUILD)/test_walk: test_walk.c $(ROOT)/src/dgx_ge_walk.c $(ANIM_SRCS) $(ROOT)/src/dgx_ge_ask.c $(ROOT)/src/dgx_ge_pack.c $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_walk.c $(ROOT)/src/dgx_ge_walk.c $(ANIM_SRCS) $(ROOT)/src/dgx_ge_ask.c $(ROOT)/src/dgx_ge_pack.c -lm -o $@

$(BUILD)/test_walk_bind: test_walk_bind.c pack_scripts.h $(ROOT)/src/dgx_ge_walk.c $(SCRIPTED) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_walk_bind.c $(ROOT)/src/dgx_ge_walk.c $(SCRIPTED) -lm -o $@

$(BUILD)/test_dialog: test_dialog.c pack_scripts.h $(SCRIPTED) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_dialog.c $(SCRIPTED) -lm -o $@

# the game's variables: the store, scripts, dialogs, saving
$(BUILD)/test_game_vars: test_game_vars.c pack_scripts.h $(SCRIPTED) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_game_vars.c $(SCRIPTED) -lm -o $@

# the sounds and the songs of packs, as the packer made them, in the mixer of fm-synthesizer
$(BUILD)/synth/synth.pack $(BUILD)/synth/synth_pack.h $(BUILD)/synth/synth.sounds &: make_synth_pack.py $(ROOT)/tools/dgx_ge_pack.py $(SYNTH_TOOLS) | $(BUILD)
	$(PYTHON) -I make_synth_pack.py $(BUILD)/synth

$(BUILD)/test_sounds: test_sounds.c $(FM_SYNTH_HOST_SRCS) $(ROOT)/src/dgx_ge_pack.c $(BUILD)/test_pack.h $(BUILD)/test_sounds.h $(BUILD)/synth/synth_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) -I$(BUILD)/synth $(CFLAGS) test_sounds.c $(FM_SYNTH_HOST_SRCS) $(ROOT)/src/dgx_ge_pack.c -o $@

# music and scripts: a pack (the songs with the sounds, apart), a script playing its musics and waiting on one
$(BUILD)/music/music.pack $(BUILD)/music/music_pack.h $(BUILD)/music/music.sounds &: make_music_pack.py $(wildcard kinds/music/*.tcl) $(wildcard $(ROOT)/tools/*.py) $(SYNTH_TOOLS) $(wildcard $(ROOT)/src/tcl/*.tcmd) | $(BUILD)
	$(TCL_PYTHON) -I make_music_pack.py $(BUILD)/music

$(BUILD)/test_music: test_music.c pack_scripts.h $(FM_SYNTH_HOST_SRCS) $(SCRIPTED) $(BUILD)/music/music_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) -I$(BUILD)/music $(CFLAGS) test_music.c $(FM_SYNTH_HOST_SRCS) $(SCRIPTED) -lm -o $@

run-music-rules: | $(BUILD)
	$(TCL_PYTHON) -I test_music.py
	$(PYTHON) -I test_synths.py

$(BUILD)/test_input: test_input.c $(ROOT)/src/dgx_ge_input.c $(DI_SRCS) $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(DI_FLAGS) $(CFLAGS) test_input.c $(ROOT)/src/dgx_ge_input.c $(DI_SRCS) -lm -o $@

$(BUILD)/test_label: test_label.c $(ROOT)/src/dgx_ge_label.c $(ROOT)/src/dgx_ge_text.c $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_label.c $(ROOT)/src/dgx_ge_label.c $(ROOT)/src/dgx_ge_text.c $(ENGINE_SRCS) $(DGX_SRCS) $(DGX)/src/fonts/TerminusTTFMedium12.c -lm -o $@

$(BUILD)/test_text: test_text.c $(ROOT)/src/dgx_ge_text.c $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_text.c $(ROOT)/src/dgx_ge_text.c $(DGX_SRCS) $(DGX)/src/fonts/TerminusTTFMedium12.c $(DGX)/src/fonts/font0ss.c -lm -o $@

$(BUILD)/text_lay: text_lay.c $(ROOT)/src/dgx_ge_text.c $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) text_lay.c $(ROOT)/src/dgx_ge_text.c $(DGX_SRCS) $(DGX)/src/fonts/TerminusTTFMedium12.c $(DGX)/src/fonts/DroidSansRegular9.c -lm -o $@

# the keyboard on the display for a field of the talk (dgx_ge_talk_keyboard, src/dgx_ge_di.c) when DGX-DI is found
TALK_DI := $(if $(DI),-DTEST_DI=1 $(DI_FLAGS) $(ROOT)/src/dgx_ge_di.c $(addprefix $(DI)/src/,dgx_di_keyboard.c dgx_di_keyboard_layouts.c dgx_di_pad.c dgx_di_pad_layouts.c dgx_di_pointer.c dgx_di_rects.c dgx_di_touch.c))
$(BUILD)/test_talk_view: test_talk_view.c pack_scripts.h $(ROOT)/src/dgx_ge_talk_view.c $(ROOT)/src/dgx_ge_text.c $(ROOT)/src/dgx_ge_di.c $(SCRIPTED) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) test_talk_view.c $(ROOT)/src/dgx_ge_talk_view.c $(ROOT)/src/dgx_ge_text.c $(SCRIPTED) $(ENGINE_SRCS) $(DGX_SRCS) $(DGX)/src/fonts/TerminusTTFMedium12.c $(DGX)/src/fonts/font0ss.c $(TALK_DI) -lm -o $@

# the packer, for the packs with scripts in Tcl
PACK_TOOLS := $(addprefix $(ROOT)/tools/, dgx_ge_pack.py dgx_ge_anim.py dgx_ge_dialog.py dgx_ge_graph.py dgx_ge_talk.py dgx_ge_tcl.py) $(SYNTH_TOOLS)

# --- Tcl of DGX: the interpreter, the compiler of scripts, the commands of an actor -----------------------------------
# DGX's Tcl built here once into a library of the tests' flags, and its compiler dgx_tclc of the same sources
TCL_CPPFLAGS := $(DGX_HOST_CPPFLAGS_TCL) -I$(ROOT)/src
TCLC         := $(BUILD)/dgx_tclc
# the descriptions of the commands, and the names the C of their functions has: dgx_tclc -H makes the headers and the
# tables of them, dgx_ge_*_tcl, named as a build of DGX for ESP-IDF names them
# the owner line of the actor's description holds as many variables as the actor has params (an interpreter reads them
# straight from its array): the build gives it the count of the build, as a game's build gives its own
ACTOR_TCMD   := $(BUILD)/dgx_ge_actor.tcmd
BIG_TCMD     := $(BUILD)/dgx_ge_actor_big.tcmd
TCMDS        := $(ACTOR_TCMD) $(addprefix $(ROOT)/src/tcl/, dgx_ge_music.tcmd dgx_ge_timer.tcmd)
TCL_CMDS     := $(BUILD)/dgx_ge_actor_tcl $(BUILD)/dgx_ge_music_tcl $(BUILD)/dgx_ge_timer_tcl
TCL_GEN      := $(addsuffix .h,$(TCL_CMDS)) $(addsuffix .c,$(TCL_CMDS))
TCL_SRCS     := $(ROOT)/src/dgx_ge_tcl.c $(ROOT)/src/dgx_ge_talk_tcl.c $(addsuffix .c,$(TCL_CMDS)) $(TCL_LIB)

$(BUILD)/dgx_tcl/%.o: $(DGX_ROOT)/src/tcl/%.c | $(BUILD)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(TCL_CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/scripted/%.o: $(ROOT)/src/%.c $(HEADERS) $(TCL_GEN) | $(BUILD)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(TCL_CPPFLAGS) $(CFLAGS) -c $< -o $@

$(BUILD)/scripted/%.o: $(BUILD)/%.c $(HEADERS) $(TCL_GEN) | $(BUILD)
	@mkdir -p $(dir $@)
	$(CC) $(CPPFLAGS) $(TCL_CPPFLAGS) $(CFLAGS) -c $< -o $@

$(SCRIPTED_LIB): $(SCRIPTED_OBJS)
	rm -f $@ # a source that is gone leaves none of its functions here
	$(AR) rcs $@ $^

$(TCL_LIB): $(TCL_OBJS)
	$(AR) rcs $@ $^

$(TCLC): $(DGX_ROOT)/tools/dgx_tclc.c $(TCL_LIB) | $(BUILD)
	$(CC) $(CPPFLAGS) $(TCL_CPPFLAGS) $(CFLAGS) $< $(TCL_LIB) -lm -o $@

$(ACTOR_TCMD): $(ROOT)/src/tcl/dgx_ge_actor.tcmd | $(BUILD)
	sed 's/^\(owner .* params \)[0-9]* /\1$(ANIM_PARAMS) /' $< > $@
	grep -q '^owner .* params $(ANIM_PARAMS) ' $@

# the same with room for more variables than an actor holds: a module compiled against it is the one an interpreter
# of the actor's own owner must refuse
$(BIG_TCMD): $(ROOT)/src/tcl/dgx_ge_actor.tcmd | $(BUILD)
	sed 's/^\(owner .* params \)[0-9]* /\1$(shell expr $(ANIM_PARAMS) + 8) /' $< > $@

$(BUILD)/dgx_ge_actor_tcl.h $(BUILD)/dgx_ge_actor_tcl.c &: $(ACTOR_TCMD) $(ROOT)/src/tcl/dgx_ge_music.tcmd $(ROOT)/src/tcl/dgx_ge_timer.tcmd $(TCLC)
	$(TCLC) -H $< -c $(ROOT)/src/tcl/dgx_ge_music.tcmd -c $(ROOT)/src/tcl/dgx_ge_timer.tcmd -o $(BUILD)/dgx_ge_actor_tcl

$(BUILD)/dgx_ge_music_tcl.h $(BUILD)/dgx_ge_music_tcl.c &: $(ROOT)/src/tcl/dgx_ge_music.tcmd $(ACTOR_TCMD) $(ROOT)/src/tcl/dgx_ge_timer.tcmd $(TCLC)
	$(TCLC) -H $< -c $(ACTOR_TCMD) -c $(ROOT)/src/tcl/dgx_ge_timer.tcmd -o $(BUILD)/dgx_ge_music_tcl

$(BUILD)/dgx_ge_timer_tcl.h $(BUILD)/dgx_ge_timer_tcl.c &: $(ROOT)/src/tcl/dgx_ge_timer.tcmd $(ACTOR_TCMD) $(ROOT)/src/tcl/dgx_ge_music.tcmd $(TCLC)
	$(TCLC) -H $< -c $(ACTOR_TCMD) -c $(ROOT)/src/tcl/dgx_ge_music.tcmd -o $(BUILD)/dgx_ge_timer_tcl

# the variables of the game of the tests, which the scripts see as ::game: the table made of their description
GAME_GEN     := $(BUILD)/tcl_game_desc.h $(BUILD)/tcl_game_desc.c

$(GAME_GEN) &: tcl_game.tcmd $(TCLC) | $(BUILD)
	$(TCLC) -H $< -o $(BUILD)/tcl_game_desc

# the kind the description of the actor's commands shows as its example (the lines of a comment set in by five spaces),
# taken out of it to be compiled and played, so that it is right as it stands there
$(BUILD)/tcl_example.tcl: $(ROOT)/src/tcl/dgx_ge_actor.tcmd | $(BUILD)
	sed -n '/^# --- dialogs ---/q; s/^#     //p' $< > $@
	grep -q '^oo::class create WALKER ' $@

# the module of the test's scripts, compiled against the descriptions of the actor's commands, the names of hello's
# pictures and the variables of the game, and the procedures it holds
$(BUILD)/tcl_hop.dgxt $(BUILD)/tcl_hop.procs &: tcl_hop.tcl tcl_bitten.tcl tcl_lives.tcl $(BUILD)/tcl_example.tcl $(BUILD)/hello/hello.tcmd tcl_game.tcmd $(TCMDS) $(TCLC) | $(BUILD)
	$(TCLC) $(addprefix -c ,$(TCMDS)) -c $(BUILD)/hello/hello.tcmd -c tcl_game.tcmd -g -p $(BUILD)/tcl_hop.procs -o $(BUILD)/tcl_hop.dgxt tcl_hop.tcl tcl_bitten.tcl tcl_lives.tcl $(BUILD)/tcl_example.tcl

$(BUILD)/tcl_big.dgxt: tcl_big.tcl $(BIG_TCMD) $(ROOT)/src/tcl/dgx_ge_music.tcmd $(ROOT)/src/tcl/dgx_ge_timer.tcmd $(TCLC) | $(BUILD)
	$(TCLC) -c $(BIG_TCMD) -c $(ROOT)/src/tcl/dgx_ge_music.tcmd -c $(ROOT)/src/tcl/dgx_ge_timer.tcmd -o $@ tcl_big.tcl

# the example hello: its pack, and the pictures of the pack by their names
HELLO_DATA  := $(ROOT)/examples/hello/game_data
HELLO_FILES := $(addprefix $(BUILD)/hello/, hello.pack hello_pack.h hello.tcmd)
$(HELLO_FILES) &: make_hello.py $(shell find $(HELLO_DATA) -type f) $(PACK_TOOLS) $(wildcard $(ROOT)/src/tcl/*.tcmd) | $(BUILD)
	mkdir -p $(BUILD)/hello
	$(TCL_PYTHON) -I make_hello.py $(HELLO_DATA)/hello.json $(BUILD)/hello

TCL_ACTOR_SRCS := $(ROOT)/src/dgx_ge_scripts.c $(ROOT)/src/dgx_ge_shots.c $(TCL_SRCS) $(ANIM_SRCS) $(ROOT)/src/dgx_ge_ask.c $(ROOT)/src/dgx_ge_pack.c $(ROOT)/src/dgx_ge_input.c
TCL_ACTOR_DEPS := test_tcl_actor.c test_tcl.h trace.h $(TCL_ACTOR_SRCS) $(BUILD)/test_pack.h $(TCL_GEN) tcl_game.h $(GAME_GEN) $(HELLO_FILES) $(ROOT)/src/dgx_ge_script.h $(HEADERS)
TCL_ACTOR_CC    = $(CC) $(CPPFLAGS) $(TCL_CPPFLAGS) -I$(BUILD)/hello -I. $(CFLAGS) test_tcl_actor.c $(BUILD)/tcl_game_desc.c $(TCL_ACTOR_SRCS) -lm
TCL_ACTOR_ARGS := $(BUILD)/tcl_hop.dgxt $(BUILD)/tcl_hop.procs $(BUILD)/tcl_big.dgxt $(BUILD)/test.pack $(BUILD)/hello/hello.pack traces/actor.txt
$(BUILD)/test_tcl_actor: $(TCL_ACTOR_DEPS) | $(BUILD)
	$(TCL_ACTOR_CC) -o $@
run-test_tcl_actor: run-%: $(BUILD)/% $(TCL_ACTOR_ARGS)
	./$< $(TCL_ACTOR_ARGS)

# the scripts of tcl_parity.tcl by tapes, against the recorded trace (trace.h)
$(BUILD)/tcl_parity.dgxt $(BUILD)/tcl_parity.procs &: tcl_parity.tcl tcl_parity.tcmd tcl_game.tcmd $(TCMDS) $(TCLC) | $(BUILD)
	$(TCLC) $(addprefix -c ,$(TCMDS)) -c tcl_parity.tcmd -c tcl_game.tcmd -g -p $(BUILD)/tcl_parity.procs -o $(BUILD)/tcl_parity.dgxt tcl_parity.tcl

$(BUILD)/test_tcl_parity: test_tcl_parity.c test_tcl.h $(ENGINE_SRCS) $(ROOT)/src/dgx_ge_tiles.c $(BUILD)/test_pack.h $(TCL_SRCS) $(ANIM_SRCS) $(ROOT)/src/dgx_ge_ask.c $(ROOT)/src/dgx_ge_pack.c $(ROOT)/src/dgx_ge_input.c $(TCL_GEN) tcl_game.h $(GAME_GEN) tcl_parity_kind.h trace.h $(ROOT)/src/dgx_ge_script.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(TCL_CPPFLAGS) -I. $(CFLAGS) test_tcl_parity.c $(BUILD)/tcl_game_desc.c $(ENGINE_SRCS) $(ROOT)/src/dgx_ge_tiles.c $(TCL_SRCS) $(ANIM_SRCS) $(ROOT)/src/dgx_ge_ask.c $(ROOT)/src/dgx_ge_pack.c $(ROOT)/src/dgx_ge_input.c $(DGX_SRCS) -lm -o $@

run-test_tcl_parity: $(BUILD)/test_tcl_parity $(BUILD)/tcl_parity.dgxt $(BUILD)/tcl_parity.procs $(BUILD)/test.pack traces/parity.txt
	./$(BUILD)/test_tcl_parity $(BUILD)/tcl_parity.dgxt $(BUILD)/tcl_parity.procs $(BUILD)/test.pack traces/parity.txt

# the scripts of a pack opened by one call: the packs of the kinds of kinds/, in a directory of their own, compiled as
# run-kinds compiles its own; a command of the game beside those of the engine
SCRIPTS_PACKS := $(BUILD)/scripts/scripts.pack $(BUILD)/scripts/scripts_pack.h $(BUILD)/scripts/own_pack.h $(BUILD)/scripts/fails_pack.h $(BUILD)/scripts/ruled_pack.h
$(SCRIPTS_PACKS) &: make_scripts_pack.py lamp.tcmd $(shell find kinds -type f) $(PACK_TOOLS) $(wildcard $(ROOT)/src/tcl/*.tcmd) | $(BUILD)
	$(TCL_PYTHON) -I make_scripts_pack.py $(BUILD)/scripts

$(BUILD)/lamp_tcl.h $(BUILD)/lamp_tcl.c &: lamp.tcmd $(TCMDS) $(TCLC) | $(BUILD)
	$(TCLC) -H $< $(addprefix -c ,$(TCMDS)) -o $(BUILD)/lamp_tcl

SCRIPTS_SRCS := $(ROOT)/src/dgx_ge_scripts.c $(ROOT)/src/dgx_ge_dialog.c $(TCL_SRCS) $(ANIM_SRCS) $(ROOT)/src/dgx_ge_ask.c $(ROOT)/src/dgx_ge_pack.c $(ROOT)/src/dgx_ge_input.c

# test_now with a queue of 2
$(BUILD)/test_now_2: test_now.c pack_scripts.h $(SCRIPTS_SRCS) $(TCL_GEN) $(BUILD)/test_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) -UDGX_GE_ANIM_NOW_EVENTS -DDGX_GE_ANIM_NOW_EVENTS=2 $(TCL_CPPFLAGS) $(CFLAGS) test_now.c $(SCRIPTS_SRCS) -lm -o $@

# the local variables of a script as the pack needs them (SCRIPTS_ACTOR_CELLS), as a game's build takes them from its pack
$(BUILD)/test_scripts: test_scripts.c test_tcl.h $(SCRIPTS_SRCS) $(TCL_GEN) $(BUILD)/lamp_tcl.h $(BUILD)/lamp_tcl.c $(SCRIPTS_PACKS) $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(TCL_CPPFLAGS) -DDGX_GE_ACTOR_CELLS=5 -I$(BUILD)/scripts $(CFLAGS) test_scripts.c $(BUILD)/lamp_tcl.c $(SCRIPTS_SRCS) -lm -o $@

# dialogs played against the recorded trace (trace.h), and what ends one; the actors keep as many local variables as the pack needs
$(BUILD)/talk_tcl/talks.pack $(BUILD)/talk_tcl/talks_pack.h &: make_talks_pack.py $(ROOT)/tools/dgx_ge_dialog_tcl.py $(ROOT)/tools/dgx_ge_anim_tcl.py $(PACK_TOOLS) $(wildcard $(ROOT)/src/tcl/*.tcmd) | $(BUILD)
	$(TCL_PYTHON) -I make_talks_pack.py $(BUILD)/talk_tcl

$(BUILD)/test_talk_tcl: test_talk_tcl.c test_tcl.h trace.h $(SCRIPTS_SRCS) $(TCL_GEN) $(BUILD)/talk_tcl/talks_pack.h $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(TCL_CPPFLAGS) -I$(BUILD)/talk_tcl $(CFLAGS) test_talk_tcl.c $(SCRIPTS_SRCS) -lm -o $@

run-test_talk_tcl: $(BUILD)/test_talk_tcl $(BUILD)/talk_tcl/talks.pack
	./$(BUILD)/test_talk_tcl $(BUILD)/talk_tcl/talks.pack traces/talks.txt

run-test_scripts: $(BUILD)/test_scripts $(BUILD)/scripts/scripts.pack
	./$(BUILD)/test_scripts $(BUILD)/scripts

# dialogs and expressions of tiles translated: what the translator writes
run-translate-talks: | $(BUILD)
	$(TCL_PYTHON) -I test_translate_talks.py $(BUILD)/translate_talks

# scripts of .anim translated into Tcl (tools/dgx_ge_anim_tcl.py): what the translator writes; the kinds translated, played
# against the recorded trace (trace.h); and the tapes of test_tcl_parity.c on its scripts translated
TRANSLATED := $(addprefix $(BUILD)/translate/, translated.pack kinds.txt tcl_parity.tcl)
$(TRANSLATED) &: test_translate.py tcl_parity.tcl $(wildcard *.anim) $(ROOT)/tools/dgx_ge_anim_tcl.py $(PACK_TOOLS) $(wildcard $(ROOT)/src/tcl/*.tcmd) | $(BUILD)
	$(TCL_PYTHON) -I test_translate.py $(BUILD)/translate

$(BUILD)/test_translate: test_translate.c test_tcl.h trace.h $(SCRIPTS_SRCS) $(TCL_GEN) $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(TCL_CPPFLAGS) $(CFLAGS) test_translate.c $(SCRIPTS_SRCS) -lm -o $@

$(BUILD)/test_examples: test_examples.c test_tcl.h $(SCRIPTS_SRCS) $(TCL_GEN) $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(TCL_CPPFLAGS) $(CFLAGS) test_examples.c $(SCRIPTS_SRCS) -lm -o $@

# the C the overview shows for scripts: the blocks under <!-- c -->, as they stand there
$(BUILD)/doc_c.h: $(ROOT)/docs/overview-en.md | $(BUILD)
	sed -n '/^<!-- c -->$$/,/^```$$/p' $< | sed '/^<!-- c -->$$/d;/^```/d' > $@

$(BUILD)/test_doc_c: test_doc_c.c test_tcl.h $(BUILD)/doc_c.h $(ROOT)/src/dgx_ge_course.c $(ROOT)/src/dgx_ge_show.c $(ROOT)/src/dgx_ge_ticks.c $(ROOT)/src/dgx_ge_tiles.c $(ROOT)/src/dgx_ge_things.c $(ROOT)/src/dgx_ge_rooms.c $(ROOT)/src/dgx_ge_touch.c $(ROOT)/src/dgx_ge_roamers.c $(ROOT)/src/dgx_ge_glue.c $(SCRIPTS_SRCS) $(UI_LIB) $(TCL_GEN) $(HEADERS) | $(BUILD)
	$(CC) $(CPPFLAGS) $(TCL_CPPFLAGS) $(CFLAGS) test_doc_c.c $(ROOT)/src/dgx_ge_course.c $(ROOT)/src/dgx_ge_show.c $(ROOT)/src/dgx_ge_ticks.c $(ROOT)/src/dgx_ge_tiles.c $(ROOT)/src/dgx_ge_things.c $(ROOT)/src/dgx_ge_rooms.c $(ROOT)/src/dgx_ge_touch.c $(ROOT)/src/dgx_ge_roamers.c $(ROOT)/src/dgx_ge_glue.c $(SCRIPTS_SRCS) $(ENGINE_SRCS) $(DGX_SRCS) -lm -o $@

$(BUILD)/translate/tcl_parity.dgxt $(BUILD)/translate/tcl_parity.procs &: $(TRANSLATED) tcl_parity.tcmd tcl_game.tcmd $(TCMDS) $(TCLC)
	$(TCLC) $(addprefix -c ,$(TCMDS)) -c tcl_parity.tcmd -c tcl_game.tcmd -g -p $(BUILD)/translate/tcl_parity.procs -o $(BUILD)/translate/tcl_parity.dgxt $(BUILD)/translate/tcl_parity.tcl

run-translate: $(BUILD)/test_translate $(BUILD)/test_tcl_parity $(TRANSLATED) $(BUILD)/translate/tcl_parity.dgxt $(BUILD)/translate/tcl_parity.procs $(BUILD)/test.pack
	./$(BUILD)/test_translate $(BUILD)/translate traces/translated.txt
	./$(BUILD)/test_tcl_parity $(BUILD)/translate/tcl_parity.dgxt $(BUILD)/translate/tcl_parity.procs $(BUILD)/test.pack traces/parity.txt

# every source of the engine compiled with a log that is a statement as ESP-IDF's is, and with nothing in it that nobody
# calls; the touch of the display only with DGX-DI, as its test
LOG_SRCS  := $(filter-out $(if $(DI),,%/dgx_ge_di.c),$(wildcard $(ROOT)/src/*.c))
LOG_FLAGS  = -include log_statement.h -Iboard_stub $(DI_FLAGS) $(CFLAGS)
run-log-statement: $(TCL_GEN)
	for f in $(LOG_SRCS); do $(CC) -Istubs $(CPPFLAGS) $(TCL_CPPFLAGS) $(LOG_FLAGS) -Werror=unused -S -o /dev/null $$f || exit 1; done
