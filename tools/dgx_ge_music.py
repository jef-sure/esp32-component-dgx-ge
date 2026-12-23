"""
The assembler of music by notes by the name it had up to DGX-GE 0.7: it is fm_synth_music.py of the component
fm-synthesizer now (its head tells the language of the notes, the instruments and the sets), and this file only hands
its names on. Kept for all of 0.8.x, it leaves in 0.9.0: call fm_synth_music.py instead.

    python3 dgx_ge_music.py song.mml [song.dgmu] [--synth fm] [--sets dir]
"""

import os
import sys

if __name__ == "__main__":  # python3 -I leaves the folder of the script out of its path
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dgx_ge_synth import synth_module  # noqa: E402

try:
    synth_module("fm_synth_music")
except ValueError as e:
    if __name__ == "__main__":
        sys.exit(str(e))
    raise
from fm_synth_music import *  # noqa: E402, F401, F403
from fm_synth_music import main  # noqa: E402

if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
