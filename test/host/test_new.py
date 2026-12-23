"""
A new game made by tools/dgx_ge_new.py: from hello, which takes the board's buttons by today's dgx_ge_board.h, with the scripts
of its robot, which the build of the new game looks at; the engine of the registry, or a checkout as a component by
links to its parts, and fm-synthesizer, which comes with it, the same way when its checkout is beside the engine's; the
commands that put a checkout in by hand, also where a game of 0.7 has one link to the whole of it; a copy of hello on the
engine's boards of before 0.5.0 (one of their calls) refused, saying which.
"""
import os
import re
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
    # the engine and fm-synthesizer: of the registry, nothing in components/; of checkouts, a folder of the component's name
    # there with a link to each part. (A link to the whole checkout would be two components, the link and what it leads to)
    def game(name, engine):
        made = subprocess.run([sys.executable, "-I", new, os.path.join(out, name), "--engine", engine], capture_output=True, text=True)
        check(made.returncode == 0, f"{name}, --engine {engine}: {made.stderr[-400:]}")
        with open(os.path.join(out, name, "README.md")) as f, open(os.path.join(out, name, ".gitignore")) as g:
            told, ignored = " ".join(f.read().split()), g.read().splitlines()
        check(all(f"components/jef-sure__{c}" in ignored and f"components/jef-sure__{c}" in told for c in ("dgx-ge", "fm-synthesizer")),
              f"{name}: git ignores the checkouts and the README tells of them")
        return os.path.join(out, name, "components"), told

    def checkout(name, *parts):
        for part in (".git", *parts):
            os.makedirs(os.path.join(out, "side", name, part))
        with open(os.path.join(out, "side", name, "idf_component.yml"), "w") as f:
            f.write("version: 9.9.9\n")
        return os.path.join(out, "side", name)

    def linked(folder, of):
        """The folder of a component by links to the parts of a checkout, but for what is hidden in it."""
        parts = sorted(n for n in os.listdir(of) if not n.startswith("."))
        return not os.path.islink(folder) and os.path.isdir(folder) and sorted(os.listdir(folder)) == parts and all(
            os.path.islink(os.path.join(folder, n)) and os.path.samefile(os.path.join(folder, n), os.path.join(of, n)) for n in parts)

    components, told = game("of_registry", "registry")
    check(not os.path.exists(components), "the registry's: no checkouts")
    engine = checkout("esp32-component-dgx-ge", "include", "src", "tools")
    open(os.path.join(engine, "dgx_ge_di.cmake"), "w").close()
    components, told = game("alone", engine)
    check(linked(os.path.join(components, "jef-sure__dgx-ge"), engine), f"a checkout of the engine: {os.listdir(components)}")
    check(os.listdir(components) == ["jef-sure__dgx-ge"], f"no checkout of fm-synthesizer beside it: {os.listdir(components)}")
    synth = checkout("esp32-component-fm-synthesizer", "include", "src", "tools")
    components, told = game("both", engine)
    check(linked(os.path.join(components, "jef-sure__dgx-ge"), engine) and linked(os.path.join(components, "jef-sure__fm-synthesizer"), synth),
          f"both checkouts: {os.listdir(components)}")
    check("esp32-component-fm-synthesizer`" in told, f"the README names the checkout of fm-synthesizer: {told[-1500:]}")

    # a game that has a link to the whole checkout, as this script made in 0.7: refused, nothing put through the link
    def tree(folder):
        return sorted(os.path.join(d, n) for d, ds, fs in os.walk(folder) for n in ds + fs)

    of_07, before = os.path.join(out, "side", "of_07"), tree(engine)
    old_link = os.path.join(of_07, "components", "jef-sure__dgx-ge")
    os.makedirs(os.path.dirname(old_link))
    os.symlink("../../esp32-component-dgx-ge", old_link)
    made = subprocess.run([sys.executable, "-I", new, of_07, "--name", "g", "--engine", engine], capture_output=True, text=True)
    check(made.returncode != 0 and "there is something there already" in made.stderr, f"over a game of 0.7: {made.stderr[-400:]}")
    check(os.path.islink(old_link) and os.listdir(of_07) == ["components"] and tree(engine) == before, "over a game of 0.7: all as it was")

    # the commands the README of a game gives to put a checkout in by hand, the same in the documents: on a fresh game;
    # over that link they stop, and once it is removed, they do as on a fresh one
    def commands(path):
        with open(path, encoding="utf-8") as f:
            block = re.search(r"^ *mkdir -p components &&.*\n.*", f.read(), re.M)
        return [line.split("   #")[0].strip() for line in block[0].splitlines()] if block else []

    by_hand = os.path.join(out, "side", "by_hand")
    subprocess.run([sys.executable, "-I", new, by_hand, "--engine", "registry"], capture_output=True)
    lines = commands(os.path.join(by_hand, "README.md"))
    check(len(lines) == 2, f"the commands of the game's README: {lines}")
    for doc in ("README.md", "docs/workflow-en.md", "docs/workflow-ru.md"):
        check(commands(os.path.join(root, doc)) == lines, f"{doc}: the commands are those of a game's README")

    def shell(folder, text):
        return subprocess.run(["sh", "-c", text], cwd=folder, capture_output=True, text=True).returncode

    put = "\n".join(lines)
    check(shell(by_hand, put) == 0 and linked(os.path.join(by_hand, "components", "jef-sure__dgx-ge"), engine), "by hand, a fresh game")
    check(shell(of_07, put) != 0 and os.path.islink(old_link) and tree(engine) == before,
          f"by hand, over the link: stopped, the checkout as it was: {set(tree(engine)) ^ set(before)}")
    check(shell(of_07, "rm components/jef-sure__dgx-ge\n" + put) == 0 and linked(old_link, engine) and tree(engine) == before,
          "by hand, the link removed first")
    open(os.path.join(engine, "added.cmake"), "w").close()
    shell(by_hand, lines[1])
    check(linked(os.path.join(by_hand, "components", "jef-sure__dgx-ge"), engine), "a file added to the checkout: the second line again")

    # a copy of hello calling a board of before 0.5.0
    old = os.path.join(out, "old")
    shutil.copytree(os.path.join(root, "examples", "hello"), old, ignore=shutil.ignore_patterns("build", "managed_components", "sdkconfig.*[!s]"))
    with open(os.path.join(old, "main", "main.c"), "a") as f:
        f.write("\nstatic void pace(void) { board_pace(0, 0); }\n")
    refused = subprocess.run([sys.executable, "-I", new, os.path.join(out, "game2"), "--from", old], capture_output=True, text=True)
    check(refused.returncode != 0 and "board_pace" in refused.stdout + refused.stderr, f"a board of before: {refused.stdout[-300:]} {refused.stderr[-300:]}")

print("test_new.py: ok" if not failed else "test_new.py: " + "\n".join(failed))
sys.exit(1 if failed else 0)
