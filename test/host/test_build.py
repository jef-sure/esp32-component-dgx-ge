"""
What the engine's project_include.cmake does for a game whose pack has scripts in Tcl, by a configuration of a small
project over it (stand-ins of what ESP-IDF and DGX give there): dgx_ge_params_of_pack says to the whole build what the
header of the pack asks for, gives DGX the commands to keep, and writes the description of the actor's commands with as
many params as an actor of the build has; a pack of .anim alone asks for no more than it did. dgx_ge_embed_pack: the
pack at an address divisible by 16, by the names EMBED_FILES gives it.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", ".."))
STAND_INS = """
cmake_minimum_required(VERSION 3.19)
project(t C ASM)
function(idf_build_get_property var prop)
    get_property(v GLOBAL PROPERTY IDF_BUILD_${prop})
    set(${var} "${v}" PARENT_SCOPE)
endfunction()
function(idf_build_set_property prop value)
    set_property(GLOBAL APPEND PROPERTY IDF_BUILD_${prop} "${value}")
endfunction()
function(idf_component_get_property var component prop)
    get_property(dir GLOBAL PROPERTY DIR_OF_${component})
    if(NOT dir)
        set(dir "/of/${component}/${prop}")
    endif()
    set(${var} "${dir}" PARENT_SCOPE)
endfunction()
function(dgx_tcl_need)
    list(JOIN ARGV "|" words)
    message(STATUS "NEED ${words}")
endfunction()
cmake_language(DEFER CALL told)
function(told)
    get_property(v GLOBAL PROPERTY IDF_BUILD_COMPILE_DEFINITIONS)
    message(STATUS "DEFS ${v}")
    message(STATUS "DGX_DIR $ENV{DGX_DIR}")
endfunction()
"""
OLD = "#define T_ANIM_PARAMS 6\n"
TCL = OLD + '#define T_ACTOR_CELLS 7\n#define T_TCL_COMMANDS "frame,key held,lsort"\n'

failed = []


def check(ok, what):
    if not ok:
        failed.append(what)


class Project:
    """
    A project of the calls given, in a directory of its own, configured as often as asked. tcl, anim: the settings of the
    build, as ESP-IDF gives them, "y" or empty; None: they are not known yet, as before project().
    """

    def __init__(self, folder, calls, tcl=True, header=TCL, anim=True):
        self.folder, self.build = folder, os.path.join(folder, "build")
        os.makedirs(folder)
        self.write("t_pack.h", header)
        self.write("CMakeLists.txt", STAND_INS
                   + "".join(f"set(CONFIG_DGX_GE_{name} \"{'y' if on else ''}\")\n" for name, on in (("TCL", tcl), ("ANIM", anim)) if on is not None)
                   + f'set(COMPONENT_DIR "{ROOT}")\ninclude("{ROOT}/project_include.cmake")\nunset(COMPONENT_DIR)\n' + calls)

    def write(self, name, text):
        with open(os.path.join(self.folder, name), "w") as f:
            f.write(text)

    def configure(self):
        env = {k: v for k, v in os.environ.items() if k != "DGX_DIR"}
        r = subprocess.run(["cmake", "-S", self.folder, "-B", self.build], capture_output=True, text=True, env=env)
        self.said = " ".join((r.stdout + r.stderr).split())
        told = {word: line for word, line in re.findall(r"^-- (NEED|DEFS|DGX_DIR) ?(.*)$", r.stdout, re.M)}
        self.need, self.defs, self.dgx = told.get("NEED"), told.get("DEFS", "").split(";"), told.get("DGX_DIR")
        return r.returncode

    def owner(self):
        path = os.path.join(self.build, "dgx_ge", "dgx_ge_actor.tcmd")
        with open(path, encoding="utf-8") as f:
            return re.findall(r"^owner .*$", f.read(), re.M), os.stat(path).st_mtime_ns


if not shutil.which("cmake"):
    print("test_build.py: skipped (no cmake)")
    sys.exit(0)

REGISTERED = "set(COMPONENT_LIB lib)\n"
with tempfile.TemporaryDirectory() as tmp:
    def project(name, *args, **kw):
        return Project(os.path.join(tmp, name), *args, **kw)

    p = project("tcl", REGISTERED + "dgx_ge_params_of_pack(t_pack.h)\n")
    check(p.configure() == 0, f"a pack of Tcl: {p.said[-600:]}")
    check(sorted(p.defs) == ["DGX_GE_ACTOR_CELLS=7", "DGX_GE_ANIM=1", "DGX_GE_ANIM_PARAMS=6", "DGX_GE_TCL=1", "DGX_GE_TCL_OWNER_PARAMS=6"], f"its definitions: {p.defs}")
    check(p.need == f"{ROOT}/src/tcl/dgx_ge_scripts.tcl|KEEP|frame|key held|lsort", f"the commands kept: {p.need}")
    check(p.dgx == "/of/jef-sure__dgx/COMPONENT_DIR", f"the DGX of the build, for the packer: {p.dgx}")
    lines, made = p.owner()
    check(lines == ["owner dgx_ge_actor_t params 6 set"], f"the params of the owner: {lines}")
    with open(os.path.join(ROOT, "src", "tcl", "dgx_ge_actor.tcmd"), encoding="utf-8") as f, \
            open(os.path.join(p.build, "dgx_ge", "dgx_ge_actor.tcmd"), encoding="utf-8") as g:
        check(f.read().replace("params 4 set", "params 6 set") == g.read(), "the rest of the description as it is")
    check(p.configure() == 0 and p.owner() == (lines, made), "configured again: the description is not written anew")
    p.write("t_pack.h", TCL.replace("PARAMS 6", "PARAMS 9"))
    check(p.configure() == 0 and p.owner()[0] == ["owner dgx_ge_actor_t params 9 set"], "another pack: the description follows")

    p = project("early", "dgx_ge_params_of_pack(t_pack.h)\n")
    check(p.configure() != 0 and "after idf_component_register" in p.said, f"called too early: {p.said[-300:]}")

    p = project("none", "")
    check(p.configure() == 0 and sorted(p.defs) == ["DGX_GE_ANIM=1", "DGX_GE_TCL=1"] and p.owner()[0] == ["owner dgx_ge_actor_t params 4 set"],
          f"no pack named: the engine's defaults: {p.defs}")

    # a pack of .anim alone: with Tcl in the build (scripts of another kind), and in a game that knows nothing of it, called
    # where such a game may have called it; a name of the game that only looks like one of the packer's
    p = project("anim", REGISTERED + "dgx_ge_params_of_pack(t_pack.h)\n", header=OLD)
    check(p.configure() == 0 and p.need is None and sorted(p.defs) == ["DGX_GE_ANIM=1", "DGX_GE_ANIM_PARAMS=6", "DGX_GE_TCL=1", "DGX_GE_TCL_OWNER_PARAMS=6"],
          f".anim with Tcl on: {p.need} {p.defs}")
    p = project("old", "dgx_ge_params_of_pack(t_pack.h)\n", tcl=False, header=OLD + "#define T_BOSS_ACTOR_CELLS 5\n")
    check(p.configure() == 0 and p.need is None and sorted(p.defs) == ["DGX_GE_ANIM=1", "DGX_GE_ANIM_PARAMS=6"] and not p.dgx, f"an old game: {p.need} {p.defs} {p.dgx}")
    check(not os.path.exists(os.path.join(p.build, "dgx_ge")), "an old game: nothing made for Tcl")

    # the machine of .anim turned off: the whole build is told
    p = project("tcl_alone", REGISTERED + "dgx_ge_params_of_pack(t_pack.h)\n", anim=False)
    check(p.configure() == 0 and "DGX_GE_ANIM=0" in p.defs and "DGX_GE_ANIM=1" not in p.defs and "DGX_GE_TCL=1" in p.defs, f"no .anim: {p.defs}")
    # included by the project itself (dgx_ge.cmake) before the configuration is there: nothing told of it
    p = project("before", "dgx_ge_params_of_pack(t_pack.h)\n", tcl=None, header=OLD, anim=None)
    check(p.configure() == 0 and p.defs == ["DGX_GE_ANIM_PARAMS=6"], f"no configuration yet: {p.defs}")
    # and a pack with scripts in Tcl there: whether the build runs them is not known, so nothing of it could be told
    p = project("before_tcl", "dgx_ge_params_of_pack(t_pack.h)\n", tcl=None, anim=None)
    check(p.configure() != 0 and "main/CMakeLists.txt" in p.said and "after idf_component_register()" in p.said and "t_pack.h" in p.said,
          f"a pack of Tcl, no configuration yet: {p.said[-400:]}")

    # one pack with scripts in Tcl in a build; one of .anim beside it is as it was
    p = project("two_packs", REGISTERED + "dgx_ge_params_of_pack(t_pack.h)\ndgx_ge_params_of_pack(u_pack.h)\n")
    p.write("u_pack.h", TCL.replace("T_", "U_", 1).replace(" T_", " U_"))
    check(p.configure() != 0 and "t_pack.h" in p.said and "u_pack.h" in p.said and "one pack with scripts in Tcl" in p.said, f"two packs of Tcl: {p.said[-500:]}")
    p = project("two_packs_anim", REGISTERED + "dgx_ge_params_of_pack(t_pack.h)\ndgx_ge_params_of_pack(u_pack.h)\n")
    p.write("u_pack.h", OLD)
    check(p.configure() == 0, f"a pack of .anim beside one of Tcl: {p.said[-400:]}")

    # Tcl off and a pack that needs it: the header of the pack says what to turn on, as it is compiled
    p = project("off", REGISTERED + "dgx_ge_params_of_pack(t_pack.h)\n", tcl=False)
    check(p.configure() == 0 and p.need is None and sorted(p.defs) == ["DGX_GE_ANIM=1", "DGX_GE_ANIM_PARAMS=6"], f"Tcl off: {p.need} {p.defs}")

    # a checkout of the engine linked into a project is there twice, as the link and as its own folder: the commands are
    # described to DGX by the link, once; the folder alone describes them itself. Another engine beside it is refused
    linked, another = os.path.join(tmp, "linked"), os.path.join(tmp, "another")
    os.symlink(ROOT, linked)
    os.makedirs(another)
    ENGINE = ("function(idf_component_register)\n    file(APPEND ${CMAKE_BINARY_DIR}/requires \"${ARGV}\\n\")\n    set(COMPONENT_LIB ${COMPONENT_NAME} PARENT_SCOPE)\n    list(JOIN ARGV \" \" words)\n"
              "    file(WRITE ${CMAKE_BINARY_DIR}/${COMPONENT_NAME}.c \"\")\n    add_library(${COMPONENT_NAME} ${CMAKE_BINARY_DIR}/${COMPONENT_NAME}.c)\n"
              "    if(words MATCHES dgx_ge_tcl.c)\n        file(APPEND ${CMAKE_BINARY_DIR}/whole \"${COMPONENT_NAME} \")\n    endif()\nendfunction()\n"
              "function(dgx_tcl_commands file how)\n    get_filename_component(n ${file} NAME)\n    file(APPEND ${CMAKE_BINARY_DIR}/described \"${n} ${how} \")\nendfunction()\n")
    NEWER = "function(dgx_romfs_create_partition_image)\nendfunction()\n"  # what DGX has since 0.12.24
    COMMANDS = "dgx_ge_actor.tcmd MANUAL dgx_ge_music.tcmd MANUAL dgx_ge_timer.tcmd MANUAL "
    for name, parts, whole in (("twice", ("engine", "jef-sure__dgx-ge"), "jef-sure__dgx-ge "), ("twice_other_order", ("jef-sure__dgx-ge", "engine"), "jef-sure__dgx-ge "),
                               ("alone", ("engine",), "engine ")):
        p = project(name, ENGINE + NEWER + f'set_property(GLOBAL PROPERTY DIR_OF_jef-sure__dgx-ge "{linked}")\n' + f"idf_build_set_property(BUILD_COMPONENTS \"{';'.join(parts)}\")\n"
                    + "".join(f'set(COMPONENT_NAME {c})\ninclude("{ROOT}/CMakeLists.txt")\n' for c in parts))
        ok = p.configure() == 0
        check(ok, f"the engine {name}: {p.said[-600:]}")
        if ok:
            told = [open(os.path.join(p.build, f)).read() for f in ("whole", "described")]
            check(told == [whole, COMMANDS], f"the engine {name}: {told}")
            # what a game gets of the engine it gets of its folder too: the headers of fm-synthesizer, which the engine's include
            with open(os.path.join(p.build, "requires")) as f:
                asked = [line.split("REQUIRES;", 1)[1].split(";") for line in f.read().splitlines()]
            check(len(asked) == len(parts) and all({"jef-sure__dgx", "jef-sure__dgx-ui", "jef-sure__fm-synthesizer"} <= set(a) for a in asked),
                  f"the engine {name} requires: {asked}")
    p = project("two_engines", ENGINE + f'set_property(GLOBAL PROPERTY DIR_OF_jef-sure__dgx-ge "{another}")\n'
                "idf_build_set_property(BUILD_COMPONENTS \"engine;jef-sure__dgx-ge\")\n"
                f'set(COMPONENT_NAME engine)\ninclude("{ROOT}/CMakeLists.txt")\n')
    check(p.configure() != 0 and ROOT in p.said and another in p.said and "two engines" in p.said, f"two engines: {p.said[-400:]}")

    # DGX 0.12.21 to 0.12.23 describe commands too, and do not know all the engine's descriptions say
    p = project("older_dgx", ENGINE + f'set(COMPONENT_NAME engine)\ninclude("{ROOT}/CMakeLists.txt")\n')
    check(p.configure() != 0 and "DGX 0.12.24 or newer" in p.said, f"a DGX that is older: {p.said[-400:]}")

    # the pack in the program, at whatever address the data before it end; made anew, it is taken anew
    p = project("embed", 'file(WRITE "${CMAKE_BINARY_DIR}/before.S" ".section .rodata.a,\\"a\\"\\n.byte 1\\n.section .note.GNU-stack,\\"\\",%progbits\\n")\n'
                'add_executable(t main.c "${CMAKE_BINARY_DIR}/before.S")\nset(COMPONENT_LIB t)\ndgx_ge_embed_pack(data/my-game.pack)\n')
    p.write("main.c", '#include <stdint.h>\n#include <stdio.h>\nextern const char from[] asm("_binary_my_game_pack_start"), to[] asm("_binary_my_game_pack_end");\n'
                      'int main(void) { printf("%d ", (int)((uintptr_t)from % 16)); fwrite(from, 1, (size_t)(to - from), stdout); return 0; }\n')
    os.makedirs(os.path.join(p.folder, "data"))
    for text in ("odd", "a longer one"):
        p.write("data/my-game.pack", text)
        check(p.configure() == 0, f"a pack embedded: {p.said[-600:]}")
        r = subprocess.run(["cmake", "--build", p.build], capture_output=True, text=True)
        check(r.returncode == 0, f"a pack embedded: {(r.stdout + r.stderr)[-600:]}")
        out = subprocess.run([os.path.join(p.build, "t")], capture_output=True, text=True).stdout if not r.returncode else ""
        check(out == "0 " + text, f"a pack embedded: {out!r}")
    p = project("embed_early", "dgx_ge_embed_pack(t_pack.h)\n")
    check(p.configure() != 0 and "after idf_component_register" in p.said, f"a pack embedded too early: {p.said[-300:]}")
    p = project("embed_none", REGISTERED + "dgx_ge_embed_pack(none.pack)\n")
    check(p.configure() != 0 and "none.pack" in p.said, f"a pack that is not there: {p.said[-300:]}")

if failed:
    print("\n".join(failed))
    sys.exit(1)
print("test_build.py: ok")
