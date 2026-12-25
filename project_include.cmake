# The engine's part of a project's configuration: ESP-IDF includes this before the CMakeLists of any component.

set(DGX_GE_COMPONENT_DIR "${COMPONENT_DIR}")

# --- the scripts of actors, in Tcl ---

# The description of the actor's commands as this build has it, build/dgx_ge/dgx_ge_actor.tcmd: the engine's, its line
# owner with as many params as an actor of the build keeps (4, or what dgx_ge_params_of_pack says). Written only when it
# changes: every module and table of commands is made again after it.
function(_dgx_ge_actor_tcmd)
    get_property(params GLOBAL PROPERTY DGX_GE_TCL_OWNER_PARAMS)
    if(NOT params)
        set(params 4)
    endif()
    set(source "${DGX_GE_COMPONENT_DIR}/src/tcl/dgx_ge_actor.tcmd")
    set(made "${CMAKE_BINARY_DIR}/dgx_ge/dgx_ge_actor.tcmd")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
    file(READ "${source}" text)
    string(REGEX REPLACE "(\nowner [^\n]* params )[0-9]+ " "\\1${params} " text "${text}")
    if(NOT text MATCHES "\nowner [^\n]* params ${params} ")
        message(FATAL_ERROR "${source}: no line owner with its params")
    endif()
    set(was "")
    if(EXISTS "${made}")
        file(READ "${made}" was)
    endif()
    if(NOT text STREQUAL was)
        file(WRITE "${made}" "${text}")
    endif()
endfunction()

# Always on, once the configuration is read. A project that includes dgx_ge.cmake is here before that too.
if(CONFIG_DGX_GE_TCL)
    # the engine does not look at it: for games that do, and for headers of packs made by 0.8, which check it
    idf_build_set_property(COMPILE_DEFINITIONS "DGX_GE_TCL=1" APPEND)
    # the packer, which a game runs as the build is configured, compiles the scripts for the interpreter of this build
    idf_component_get_property(_dgx_ge_dgx jef-sure__dgx COMPONENT_DIR)
    set(ENV{DGX_DIR} "${_dgx_ge_dgx}")
    # when the game's CMakeLists has told the params
    cmake_language(DEFER CALL _dgx_ge_actor_tcmd)
endif()

# dgx_ge_fonts(<file>): the fonts of a game, the requests the engine's packer wrote for them (Pack.write_fonts: DGX's
# file of font requests, beside the pack and the letters it prints), handed to DGX, which makes them for the board
# (dgx_font_needs_file of DGX's project_include.cmake, DGX 0.7.2). The path from the CMakeLists that calls it. The game
# says the rest once: the display (dgx_fonts_board), the scale of its frame (dgx_fonts_scale), the rules of faces
# (dgx_fonts_rules).
function(dgx_ge_fonts path)
    get_filename_component(abs "${path}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_LIST_DIR}")
    if(NOT COMMAND dgx_font_needs_file)
        message(FATAL_ERROR "dgx_ge_fonts(${path}): DGX 0.7.2 or later is needed (its dgx_font_needs_file)")
    endif()
    dgx_font_needs_file("${abs}")
endfunction()

# dgx_ge_params_of_pack(<header>): what the actors of the game need of the build, as its pack says. The header of the pack
# (made by dgx_ge_pack.py) says how many params an actor keeps at most, <PREFIX>_ANIM_PARAMS, how many local variables a
# script keeps over a frame, <PREFIX>_ACTOR_CELLS, and the commands the scripts call, <PREFIX>_TCL_COMMANDS. The whole
# build (the engine and the game alike) gets DGX_GE_ANIM_PARAMS and DGX_GE_ACTOR_CELLS so many, and the firmware has those
# commands and no others. The path from the CMakeLists that calls it, main/CMakeLists.txt, after its
# idf_component_register:
#     dgx_ge_params_of_pack(assets/game_pack.h)
# One pack of a build has scripts. Packs of the same scripts, one for each language of the texts, have the same header: one
# call for them all.
# ESP-IDF hands build definitions to every component when the build is generated, so one set here reaches the engine
# as well, though the engine's CMakeLists may have been read before.
function(dgx_ge_params_of_pack header)
    get_filename_component(path "${header}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_LIST_DIR}")
    file(STRINGS "${path}" line REGEX "^#define [A-Z0-9_]+_ANIM_PARAMS [0-9]+$")
    if(NOT line)
        message(FATAL_ERROR "${path}: no _ANIM_PARAMS (made by dgx_ge_pack.py, with a kind of actors?)")
    endif()
    string(REGEX REPLACE "^.* ([0-9]+)$" "\\1" params "${line}")
    string(REGEX REPLACE "^#define ([A-Z0-9_]+)_ANIM_PARAMS .*$" "\\1" prefix "${line}")
    file(STRINGS "${path}" cells REGEX "^#define ${prefix}_ACTOR_CELLS [0-9]+$")
    file(STRINGS "${path}" commands REGEX "^#define ${prefix}_TCL_COMMANDS \"[^\"]*\"$")
    if(NOT cells OR NOT commands)
        message(FATAL_ERROR "dgx_ge_params_of_pack(${header}): the pack is made by an engine older than 0.9: pack it again")
    endif()
    if(NOT COMPONENT_LIB)
        message(FATAL_ERROR "dgx_ge_params_of_pack(${header}): call it from main/CMakeLists.txt, after idf_component_register()")
    endif()
    get_property(told GLOBAL PROPERTY DGX_GE_TCL_PACK)
    if(told)
        message(FATAL_ERROR "dgx_ge_params_of_pack(${header}): ${told} is told already, and a build has one pack with scripts; packs of the "
                            "same scripts, in several languages, have the same header: one call for them all")
    endif()
    set_property(GLOBAL PROPERTY DGX_GE_TCL_PACK "${path}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
    idf_build_set_property(COMPILE_DEFINITIONS "DGX_GE_ANIM_PARAMS=${params}" APPEND)
    idf_build_set_property(COMPILE_DEFINITIONS "DGX_GE_TCL_OWNER_PARAMS=${params}" APPEND)
    set_property(GLOBAL PROPERTY DGX_GE_TCL_OWNER_PARAMS "${params}")
    string(REGEX REPLACE "^.* ([0-9]+)$" "\\1" cells "${cells}")
    idf_build_set_property(COMPILE_DEFINITIONS "DGX_GE_ACTOR_CELLS=${cells}" APPEND)
    # DGX keeps in the firmware the commands of the modules it compiles itself, and the module of the pack is none of them:
    # this one, of no use otherwise, stands for it
    string(REGEX REPLACE "^.* \"([^\"]*)\"$" "\\1" commands "${commands}")
    string(REPLACE "," ";" commands "${commands}")
    if(commands)
        list(PREPEND commands KEEP)
    endif()
    dgx_tcl_need("${DGX_GE_COMPONENT_DIR}/src/tcl/dgx_ge_scripts.tcl" ${commands})
endfunction()

# dgx_ge_embed_pack(<pack>): the pack of the game in its program, as EMBED_FILES of idf_component_register puts a file
# there, by the same names (game.pack is _binary_game_pack_start to _binary_game_pack_end), but at an address divisible by
# 16. The scripts are run where they lie in the pack and need one divisible by 4, which EMBED_FILES does not promise.
# The path from the CMakeLists that calls it, after its idf_component_register:
#     dgx_ge_embed_pack(assets/game.pack)
function(dgx_ge_embed_pack pack)
    if(NOT COMPONENT_LIB)
        message(FATAL_ERROR "dgx_ge_embed_pack(${pack}): call it after idf_component_register()")
    endif()
    get_filename_component(path "${pack}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_LIST_DIR}")
    if(NOT EXISTS "${path}")
        message(FATAL_ERROR "dgx_ge_embed_pack(${pack}): no ${path}")
    endif()
    get_filename_component(file "${path}" NAME)
    string(MAKE_C_IDENTIFIER "_binary_${file}" name)
    set(source "${CMAKE_CURRENT_BINARY_DIR}/${file}.S")
    file(CONFIGURE OUTPUT "${source}" CONTENT [=[
/* made by dgx_ge_embed_pack() */
#if defined(__APPLE__)
    .const_data
#else
    .section .rodata.embedded,"a"
#endif
    .balign 16
    .global @name@_start
@name@_start:
    .incbin "@path@"
    .global @name@_end
@name@_end:
#if defined(__linux__) && defined(__ELF__)
    .section .note.GNU-stack,"",%progbits
#endif
]=] @ONLY)
    # the pack is no dependency CMake sees in the assembly
    set_source_files_properties("${source}" PROPERTIES OBJECT_DEPENDS "${path}")
    target_sources(${COMPONENT_LIB} PRIVATE "${source}")
endfunction()

# dgx_ge_now_events(<n>): how many events at once an actor's own say may give in one step, taken in turn (the queue of
# dgx_ge_actor_event, 2 bytes a place in every actor); one more is refused. The whole build (the engine and the game
# alike) gets DGX_GE_ANIM_NOW_EVENTS so many, 1 to 255; not said, the engine's header says 4. From the game's
# main/CMakeLists.txt, after its idf_component_register, beside dgx_ge_params_of_pack:
#     dgx_ge_now_events(4)
function(dgx_ge_now_events n)
    if(NOT n MATCHES "^[0-9]+$" OR n LESS 1 OR n GREATER 255)
        message(FATAL_ERROR "dgx_ge_now_events(${n}): a whole number from 1 to 255")
    endif()
    idf_build_get_property(defined COMPILE_DEFINITIONS)
    if(defined MATCHES "DGX_GE_ANIM_NOW_EVENTS=")
        message(FATAL_ERROR "dgx_ge_now_events(${n}): said already; one value for the whole build")
    endif()
    idf_build_set_property(COMPILE_DEFINITIONS "DGX_GE_ANIM_NOW_EVENTS=${n}" APPEND)
endfunction()
