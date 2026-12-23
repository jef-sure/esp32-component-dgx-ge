"""
A new game made by tools/dgx_ge_new.py: from hello, which takes the board's buttons by today's dgx_ge_board.h, with the scripts
of its robot, which the build of the new game looks at; a copy
of hello on the engine's boards of before 0.5.0 (one of their calls) refused, saying which.
"""
import os
import shutil
import subprocess
import sys
import tempfile

here = os.path.dirname(os.path.abspath(__file__))
root = os.path.join(here, "..", "..")
new = os.path.join(root, "tools", "dgx_ge_new.py")
failed = []


def check(ok, what):
    if not ok:
        failed.append(what)


with tempfile.TemporaryDirectory() as out:
    made = subprocess.run([sys.executable, "-I", new, os.path.join(out, "game"), "--from", "hello"], capture_output=True, text=True)
    check(made.returncode == 0 and os.path.isfile(os.path.join(out, "game", "main", "main.c")), f"from hello: {made.stderr[-400:]}")
    with open(os.path.join(out, "game", "main", "main.c")) as f:
        check('"dgx_ge_board.h"' in f.read(), "hello's main.c takes dgx_ge_board.h")
    with open(os.path.join(root, "examples", "hello", "game_data", "BOT.tcl"), "rb") as f, open(os.path.join(out, "game", "game_data", "BOT.tcl"), "rb") as g:
        check(f.read() == g.read(), "the robot's scripts go to the new game")
    with open(os.path.join(out, "game", "main", "CMakeLists.txt")) as f:
        inputs = f.read()
        check("/game_data/*.tcl" in inputs and "/game_data/scripts/*.tcl" in inputs, "a change of the scripts makes the pack of the new game again")
    with open(os.path.join(out, "game", "sdkconfig.defaults")) as f:
        settings = f.read().splitlines()
        check("CONFIG_DGX_GE_TCL=y" in settings, "scripts in Tcl are on in the new game")
        check("CONFIG_DGX_GE_ANIM=n" in settings, "the machine of .anim is off in the new game, whose scripts are all in Tcl")
        check("CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192" in settings, "the stack scripts in Tcl need")
    # ESP-IDF reads it after sdkconfig.defaults when the target is the computer, whose window needs more
    linux = os.path.join(out, "game", "sdkconfig.defaults.linux")
    check(os.path.isfile(linux) and "CONFIG_ESP_MAIN_TASK_STACK_SIZE=16384" in open(linux).read().splitlines(), "the stack the window needs")
    with open(os.path.join(out, "game", "README.md")) as f:
        check("`sdkconfig.defaults.linux`" in f.read(), "the README of the new game tells of it")
    # a copy of hello calling a board of before 0.5.0
    old = os.path.join(out, "old")
    shutil.copytree(os.path.join(root, "examples", "hello"), old, ignore=shutil.ignore_patterns("build", "managed_components", "sdkconfig.*[!s]"))
    with open(os.path.join(old, "main", "main.c"), "a") as f:
        f.write("\nstatic void pace(void) { board_pace(0, 0); }\n")
    refused = subprocess.run([sys.executable, "-I", new, os.path.join(out, "game2"), "--from", old], capture_output=True, text=True)
    check(refused.returncode != 0 and "board_pace" in refused.stdout + refused.stderr, f"a board of before: {refused.stdout[-300:]} {refused.stderr[-300:]}")

print("test_new.py: ok" if not failed else "test_new.py: " + "\n".join(failed))
sys.exit(1 if failed else 0)
