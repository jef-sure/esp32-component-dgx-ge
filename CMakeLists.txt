# The engine is plain C on top of DGX screens and builds on a host as well, see test/host. No board in the library: a
# game sets up its hardware (its display, its touch, its sound) by jef-sure/boards, or by its own code, and gives the
# engine a screen of DGX.

# A checkout of the engine linked into a project as jef-sure__dgx-ge is two components to ESP-IDF, the link and the folder
# it leads to. The commands of the scripts in Tcl are described to DGX once in a build, so the link is then the engine, and
# the folder has its headers alone. Two different folders are two engines, and which of them the game would get is not
# plain: that stops the build.
if(CONFIG_DGX_GE_TCL AND NOT COMPONENT_NAME STREQUAL "jef-sure__dgx-ge")
	idf_build_get_property(components BUILD_COMPONENTS)
	if("jef-sure__dgx-ge" IN_LIST components)
		idf_component_get_property(linked jef-sure__dgx-ge COMPONENT_DIR)
		get_filename_component(linked "${linked}" REALPATH)
		get_filename_component(here "${CMAKE_CURRENT_LIST_DIR}" REALPATH)
		if(NOT linked STREQUAL here)
			message(FATAL_ERROR "two engines DGX-GE in this build: ${here} (the component ${COMPONENT_NAME}) and ${linked} (jef-sure__dgx-ge). Leave one: a checkout of your own goes in as components/jef-sure__dgx-ge")
		endif()
		idf_component_register(INCLUDE_DIRS "include" REQUIRES jef-sure__dgx jef-sure__dgx-ui jef-sure__fm-synthesizer esp_timer)
		return()
	endif()
endif()

# The code that the steps of actors in Tcl run, marked DGX_GE_STEP (src/dgx_ge_step.h), in IRAM by request; and the
# functions the tool of DGX writes, which hand the words of a command to it. The fragment names the archive, which is named
# after the folder of the component or by the component manager, so it is written here.
set(ge_ldfragments "")
if(CONFIG_DGX_GE_TCL_IN_IRAM AND NOT CMAKE_BUILD_EARLY_EXPANSION)
	set(ge_ldfragments "${CMAKE_CURRENT_BINARY_DIR}/dgx_ge.lf")
	file(WRITE "${ge_ldfragments}" "[sections:dgx_ge_step]\nentries:\n    .dgx_ge_step+\n\n[scheme:dgx_ge_step_iram]\nentries:\n    dgx_ge_step -> iram0_text\n\n[mapping:dgx_ge]\narchive: lib${COMPONENT_NAME}.a\nentries:\n    * (dgx_ge_step_iram)\n    dgx_ge_actor_tcl (noflash_text)\n")
endif()

idf_component_register(
	SRCS "src/dgx_ge_image.c" "src/dgx_ge_frame.c" "src/dgx_ge_scene.c" "src/dgx_ge_pack.c" "src/dgx_ge_anim.c" "src/dgx_ge_input.c" "src/dgx_ge_mask.c" "src/dgx_ge_tiles.c" "src/dgx_ge_expr.c" "src/dgx_ge_world.c" "src/dgx_ge_shots.c" "src/dgx_ge_pockets.c" "src/dgx_ge_dialog.c" "src/dgx_ge_text.c" "src/dgx_ge_talk_view.c" "src/dgx_ge_cells.c" "src/dgx_ge_links.c" "src/dgx_ge_graph.c" "src/dgx_ge_game.c" "src/dgx_ge_timers.c" "src/dgx_ge_show.c" "src/dgx_ge_chase.c" "src/dgx_ge_walk.c" "src/dgx_ge_label.c" "src/dgx_ge_save.c" "src/dgx_ge_crowd.c" "src/dgx_ge_layout.c" "src/dgx_ge_glue.c" "src/dgx_ge_freertos.c" "src/dgx_ge_scripts.c" "src/dgx_ge_tcl.c" "src/dgx_ge_talk_tcl.c"
	INCLUDE_DIRS "include"
	# jef-sure__fm-synthesizer: the sound of the game, its headers a part of the engine's. esp_timer: the loop paced by its
	# clock (dgx_ge_pace). Not src/dgx_ge_di.c, the touch of the display as the game's: DGX-DI's, a game that has it
	# compiles it (dgx_ge_di.cmake)
	REQUIRES jef-sure__dgx jef-sure__dgx-ui jef-sure__fm-synthesizer esp_timer
	LDFRAGMENTS ${ge_ldfragments}
)
if(ge_ldfragments)
	target_compile_definitions(${COMPONENT_LIB} PRIVATE DGX_GE_STEP_SECTION)
endif()
# The expression machine picks a step by one switch on dense codes: a table of jumps, not a tree of comparisons.
# ESP-IDF turns tables of jumps off for everything (a table in flash breaks code that must run from IRAM while the
# cache is off); this code lives in flash anyway and never runs then, so its table may live there too. The second flag
# is GCC's own, as ESP-IDF gives its opposite only to GCC.
if(CMAKE_C_COMPILER_ID MATCHES "GNU")
	set_source_files_properties(src/dgx_ge_expr.c PROPERTIES COMPILE_OPTIONS "-fjump-tables;-ftree-switch-conversion")
else()
	set_source_files_properties(src/dgx_ge_expr.c PROPERTIES COMPILE_OPTIONS "-fjump-tables")
endif()
# The commands of the scripts of actors in Tcl, as DGX makes their tables of their descriptions: MANUAL, since the engine
# gives them to the interpreter of its scripts itself (src/dgx_ge_scripts.c). Those of an actor by the description of this
# build, with its params, which project_include.cmake writes; here before the game has told them, for DGX to find a file.
if(CONFIG_DGX_GE_TCL)
	# an older DGX does not know the word phrase of the descriptions; the packs of files it has had since 0.12.24
	if(NOT COMMAND dgx_tcl_commands OR NOT COMMAND dgx_romfs_create_partition_image)
		message(FATAL_ERROR "CONFIG_DGX_GE_TCL: scripts in Tcl need DGX 0.13 or newer (jef-sure/dgx), and this build has an older one")
	endif()
	if(NOT EXISTS ${CMAKE_BINARY_DIR}/dgx_ge/dgx_ge_actor.tcmd)
		_dgx_ge_actor_tcmd()
	endif()
	target_include_directories(${COMPONENT_LIB} PRIVATE src)
	dgx_tcl_commands(${CMAKE_BINARY_DIR}/dgx_ge/dgx_ge_actor.tcmd MANUAL)
	dgx_tcl_commands(src/tcl/dgx_ge_music.tcmd MANUAL)
	dgx_tcl_commands(src/tcl/dgx_ge_timer.tcmd MANUAL)
endif()
