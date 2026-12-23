"""
fm-synthesizer, the component that plays the sounds and the music of a game, for the packer of DGX-GE: its tools of
Python make the samples and the songs of a pack (Pack.add_sound, add_music of dgx_ge_pack.py). A pack that only names
its sounds and musics does without it.

Where it is: FM_SYNTHESIZER_DIR, which a build of ESP-IDF sets for what runs while it is configured to the copy the
firmware is made of. Else where that build would take it from, seen from the engine: components/ of the project, beside
the engine, managed_components/; else a checkout beside the engine's. A relative FM_SYNTHESIZER_DIR is read from the
folder the script is in at the moment, as any path is. A command the build runs later has no variable from it: give it
one, COMMAND ${CMAKE_COMMAND} -E env FM_SYNTHESIZER_DIR=$ENV{FM_SYNTHESIZER_DIR} python3 ...
"""

import importlib
import os
import sys

ENGINE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
NAME = "jef-sure__fm-synthesizer"


def synth_dir():
    """The directory of fm-synthesizer; ValueError, with the places looked in, when it is in none of them."""
    given = os.environ.get("FM_SYNTHESIZER_DIR")
    beside = [os.path.join(ENGINE, *p) for p in (("..", "..", "components", NAME), ("..", NAME), ("..", "..", "managed_components", NAME),
                                                 ("..", "esp32-component-fm-synthesizer"))]
    # the paths as they are written: of an engine that is a link, or a folder of them, beside the link and not beside
    # what it leads to
    paths = list(dict.fromkeys(os.path.abspath(p) for p in ([given] if given else beside)))
    for path in paths:
        if os.path.isfile(os.path.join(path, "tools", "fm_synth_sounds.py")):
            return path
    need = "the samples and the songs of a pack are made by the component fm-synthesizer"
    raise ValueError(f"FM_SYNTHESIZER_DIR: no fm-synthesizer in {paths[0]}; {need}" if given else
                     f"no fm-synthesizer beside the engine ({', '.join(paths)}): FM_SYNTHESIZER_DIR says where it is; {need}")


def synth_module(name):
    """A module of its tools, fm_synth_sounds or fm_synth_music, of the copy synth_dir() finds."""
    tools = os.path.join(synth_dir(), "tools")
    sys.path.insert(0, tools)
    try:
        module = importlib.import_module(name)
    finally:
        sys.path.remove(tools)
    taken = os.path.dirname(os.path.abspath(module.__file__))
    if os.path.realpath(taken) != os.path.realpath(tools):  # Python keeps the one it imported first
        raise ValueError(f"{name} is taken from {taken} already, and the fm-synthesizer of this pack is in {tools}: FM_SYNTHESIZER_DIR names one for both")
    return module
