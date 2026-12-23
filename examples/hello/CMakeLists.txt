# hello for a board of jef-sure/boards, or for the computer. The boards are chosen once, by tools/board_select.py of
# jef-sure/boards, which wrote sdkconfig.defaults.<board> here and CMakePresets.json, whose preset builds a board in
# build/<board> with its sdkconfig.<board> here (ESP-IDF 6 reads the presets; ESP-IDF 5: idf.py -B build/<board>
# -D SDKCONFIG=sdkconfig.<board> -D BOARD=<board> build):
#   idf.py build                                  the CYD (cyd_s028r), the current board
#   idf.py --preset jc8012p4a1c build             the 10", the 7" (jc1060p470c), the 4.3" (jc4827w543c)
#   idf.py --preset host_jc8012p4a1c build        the computer, a window as large as the 10"'s display:
#                                                 build/host_jc8012p4a1c/hello.elf
# The pack is made by the build from game_data/, what the sprite editor keeps (main/CMakeLists.txt). Its sdkconfig: the
# board's settings, then the game's own (sdkconfig.defaults, and for the computer sdkconfig.defaults.linux, which ESP-IDF
# adds by its target), a later file over an earlier.
cmake_minimum_required(VERSION 3.22)

# BOARD=<board>, which the preset of a board sets, builds with sdkconfig.defaults.<board> that board_select.py wrote,
# then with the game's own sdkconfig.defaults. A -D SDKCONFIG_DEFAULTS=... on the command line wins.
set(BOARD "" CACHE STRING "a board of this project: its file sdkconfig.defaults.<board>")
if(NOT SDKCONFIG_DEFAULTS AND BOARD)
	if(NOT EXISTS ${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults.${BOARD})
		message(FATAL_ERROR "no sdkconfig.defaults.${BOARD} here: run board_select.py ${BOARD} . of jef-sure/boards")
	endif()
	# the file of the board names its target; set-target asks another into the build directory of this board
	file(STRINGS ${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults.${BOARD} _boards_target REGEX "^CONFIG_IDF_TARGET=")
	string(REGEX REPLACE "^CONFIG_IDF_TARGET=\"(.*)\"$" "\\1" _boards_target "${_boards_target}")
	if(IDF_TARGET AND _boards_target AND NOT IDF_TARGET STREQUAL _boards_target)
		message(FATAL_ERROR "${BOARD} is built for ${_boards_target}, and this configuration is for ${IDF_TARGET}: a board builds by "
		                    "its own preset, idf.py --preset <board> build. set-target, or -D BOARD with the preset of another "
		                    "board, chooses no board.")
	endif()
	set(SDKCONFIG_DEFAULTS "sdkconfig.defaults.${BOARD};sdkconfig.defaults")
elseif(NOT BOARD AND NOT SDKCONFIG)
	# no board: its sdkconfig stays in build/, as idf.py checks the target of <project>/sdkconfig while a board has no build
	set(SDKCONFIG ${CMAKE_BINARY_DIR}/sdkconfig)
endif()

# the engine this example lies in; an example made from the registry has the registry's, in managed_components/
if(EXISTS ${CMAKE_CURRENT_LIST_DIR}/../../dgx_ge.cmake)
	# the engine a component of the project under the name the component manager knows it by, jef-sure__dgx-ge: ESP-IDF
	# names a component after its folder, and the engine's is esp32-component-dgx-ge, or dgx-ge; override_path in
	# main/idf_component.yml then leaves jef-sure__dgx-ge unknown. So a folder of that name in the build's, its files
	# links to the engine's. (A link to the whole engine would make two of it: the component manager adds the folder
	# behind the link beside the link.)
	# A checkout of fm-synthesizer, the engine's sound, beside the engine's (esp32-component-fm-synthesizer) goes in the
	# same way; without one the registry's is taken.
	get_filename_component(engine ${CMAKE_CURRENT_LIST_DIR}/../.. ABSOLUTE)
	get_filename_component(synth ${engine}/../esp32-component-fm-synthesizer ABSOLUTE)
	foreach(checkout "jef-sure__dgx-ge;${engine}" "jef-sure__fm-synthesizer;${synth}")
		list(GET checkout 0 name)
		list(GET checkout 1 from)
		if(EXISTS ${from}/idf_component.yml)
			set(component ${CMAKE_BINARY_DIR}/component/${name})
			file(MAKE_DIRECTORY ${component})
			foreach(part CMakeLists.txt Kconfig idf_component.yml include project_include.cmake src tools)
				if(EXISTS ${from}/${part})
					file(CREATE_LINK ${from}/${part} ${component}/${part} SYMBOLIC)
				endif()
			endforeach()
			list(APPEND EXTRA_COMPONENT_DIRS ${component})
		endif()
	endforeach()
else()
	set(engine ${CMAKE_CURRENT_LIST_DIR}/managed_components/jef-sure__dgx-ge)
endif()

# the computer (BOARD=host_<board>, the linux target of ESP-IDF): main and what it requires, the drivers of a chip are
# not there
if(BOARD MATCHES "^host_")
	set(COMPONENTS main)
	# in a shell of ESP-IDF the linker of a chip comes first in PATH: the compiler of the computer looks in /usr/bin first
	set(CMAKE_EXE_LINKER_FLAGS "-B/usr/bin/")
endif()

# cmake run outside ESP-IDF, as CMake Tools of VS Code is before the project's first configuration by idf.py
if(NOT DEFINED ENV{IDF_PATH})
	message(FATAL_ERROR "IDF_PATH is not set: configure the project once with idf.py reconfigure in a terminal of ESP-IDF")
endif()
# no BOARD while the presets of board_select.py are here: cmake run with no preset would build none of the boards, or
# fail at the compiler of the computer
if(NOT BOARD AND NOT SDKCONFIG_DEFAULTS AND EXISTS ${CMAKE_CURRENT_LIST_DIR}/CMakePresets.json)
	file(READ ${CMAKE_CURRENT_LIST_DIR}/CMakePresets.json _boards_presets)
	if(_boards_presets MATCHES "\"jef-sure/boards\"")
		message(FATAL_ERROR "no board chosen: this configuration has no BOARD. On ESP-IDF 6 idf.py build builds the current "
		                    "board and idf.py --preset <board> build another; on ESP-IDF 5 idf.py -B build/<board> "
		                    "-D SDKCONFIG=sdkconfig.<board> -D BOARD=<board> build.")
	endif()
endif()
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# each board has its lock of the components beside the project: dependencies.lock.<board>
if(BOARD)
	idf_build_set_property(DEPENDENCIES_LOCK ${CMAKE_CURRENT_LIST_DIR}/dependencies.lock.${BOARD})
endif()
# the engine for main/CMakeLists.txt (its touch, its packer): a property of the build, which ESP-IDF hands on even where
# it reads that file early
idf_build_set_property(GAME_ENGINE ${engine})
project(hello)
