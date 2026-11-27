"""
The pack of test_keys.c: the keys rules of an animation (keys of the language, dgx_ge_actor_control). A kind whose
scripts answer the buttons: a jump that uses its buttons, a turn by the arrow back, a crouch only from a set of
pictures, a piece of rules every row includes (stop when dead), a signal the game answers, lines that go on and
lines that stop; a script that reads a button in its own step; a kind with no keys rules.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_pack import Pack  # noqa: E402

pack = Pack("KY")
art = pack.add_set("ART", [(16 * i, 0, 0) for i in range(1, 16)])
for name in ("STAND", "STAND_2", "LEAP", "TURNED", "CROUCH", "RUN"):
    pack.add_image(name, art, 1, 1, [1], 4, (0, 0))

pack.add_anim("HERO", """
event jump, turn, crouch, go, ran
param dead 0
param seen 0
param went 0
table stands 0 1          # STAND, STAND_2: the pictures a crouch begins from

keys alive                # a piece: what every row of buttons begins with
    stop if dead

keys stand
    include alive
    signal 7 if pressed(select)                       # the game is told and goes on
    event jump, use up fwd, stop if fresh(fwd) and fresh(up)
    event turn, use arrows, stop if key(back)
    event crouch, stop if fresh(down) and in(stands, image)
    event go, stop if key(fwd)

keys turned, down_turned
    include alive
    event go if key(fwd)

keys running
    event ran if key(a)       # goes on: the next line reads it in the script the event led to
    signal 9 if image == 5    # RUN
    signal 11 if pressed(tap) # a finger on the display, just now

script stand
    frame STAND 100ms
    frame STAND_2 100ms
    goto stand
script leap
    frame LEAP 100ms
    hold
script turned
    flip
    frame TURNED 100ms
    hold
script down_turned
    rotate to 90
    frame TURNED 100ms
    hold
script crouch
    frame CROUCH 100ms
    hold
script running
    frame STAND 100ms
    hold
script ran
    frame RUN 100ms
    hold
script went
    set went 1
    frame STAND 100ms
    hold
# a button read by a step of the script itself: the game's input (dgx_ge_expr_input)
script waits
    frame STAND 100ms
    goto waits_on if key(a)
    goto waits
label waits_on
    set seen 1
    hold

on jump: stand -> leap now
on turn: stand -> turned now
on crouch: stand -> crouch now
group movers: stand, turned, down_turned
on go: movers -> went now
on ran: running -> ran now
""")

pack.add_anim("PLAIN", """
event go
script stand
    frame STAND 100ms
    hold
script went
    frame LEAP 100ms
    hold
on go: stand -> went now
""")

pack.write(sys.argv[1], sys.argv[2])
