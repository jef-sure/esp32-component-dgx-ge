"""
The pack of test_course.c: titles, a tale (shows), a house of two rooms with rules, a yard of one with others; the rules of the
game and of the hero, timers of the game, of a map and of a cell, one who falls, a coin for the pockets.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_pack import Pack  # noqa: E402
from dgx_ge_graph import Graph  # noqa: E402

pack = Pack("CR")
art = pack.add_set("ART", [(16 * i, 0, 0) for i in range(1, 16)])
dot = pack.add_image("DOT", art, 2, 2, [1, 2, 3, 4], 4, (0, 1))
brick = pack.add_image("BRICK", art, 8, 8, [1 + (i % 7) for i in range(64)], 4, (0, 7))
pack.add_sound("CRACK", samples=[0, 1000, -1000, 0], rate=8000)
pack.add_variable("lives", 9)
pack.add_variable("placed", 0)
pack.add_who("game_rules", "fate", "level", "shade")

here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "kinds", "course")
kinds = ("LEVEL", "GAMER", "FATE", "SHADE", "LAMP", "PLATE", "HERO", "COIN", "SINGER")
pack.add_kinds([(name, os.path.join(here, name + ".tcl")) for name in kinds],
               later={"exit": ["start", "end"], "timer": ["clock", "bomb", "flicker"]})
pack.add_timer("clock", every="1s", event="second", start="game")
pack.add_timer("bomb", once="300ms", reset="map", event="bomb")
pack.add_timer("flicker", once="400ms", reset="map", event="flicker")
pack.add_tileset("TILES", 8, 8, [
    {"name": "wall", "solid": {"top": True, "left": True, "right": True, "bottom": True}, "pieces": [{"image": brick, "slot": 0}]},
    {"name": "lamp", "life": "LAMP", "pieces": [{"image": dot, "slot": 0}]},
], ["back"])

pack.add_show("TITLES", pictures=[{"picture": "BRICK", "x": 4, "y": 12}],
              actors=[{"name": "singer", "kind": "SINGER", "x": 20, "y": 20, "layer": 1}],
              cues=[("200ms", "singer", "sings"), ("1s", "end", None)])
pack.add_show("TALE", pictures=[{"picture": "DOT", "x": 1, "y": 2}], cues=[("500ms", "end", None)])

g = Graph("WORLD")
g.map("titles", data="TITLES")
g.map("house", rules="LEVEL", number=1)
g.map("yard", rules="LEVEL", number=2)
g.map("tale", data="TALE")
g.map("broken")  # a show with no data
g.map("shut")    # a map that the game cannot load
titles = g.scene("titles", 1, "show")
hall = g.scene("house", 1, on_enter="came")
cellar = g.scene("house", 2)
yard = g.scene("yard", 1, on_enter="came")
tale = g.scene("tale", 1, "show")
broken = g.scene("broken", 1, "show")
shut = g.scene("shut", 1)
g.side(hall, "right", cellar)
g.side(cellar, "left", hall)
g.leave(hall, "right", "left")
g.leave(cellar, "down", "died")  # out of the map
g.entry(hall, "in", 3, 5, left=True, arrive="bomb")
g.entry(cellar, "stairs", 7, 6)
g.entry(yard, "gate", 1, 2)
g.entry(shut, "in", 0, 0)
g.entry(titles, "in", 0, 0)
g.exit(titles, "next", tale, "none", "wipe", ms=200)
g.exit(titles, "skip", hall, "in", "fade", ms=100, new_game=True)
g.exit(hall, "hatch", cellar, "stairs")
g.exit(hall, "window", yard, "gate")
g.exit(hall, "lost", shut, "in")
g.exit(hall, "nowhere", broken, "none")
g.exit(broken, "next", yard, "gate")
g.exit("house", "start", hall, "in", "fade", ms=100)
g.exit("house", "end", tale, "none", "fade", ms=100)
g.exit("house", "smooth", yard, "gate", "seamless")
g.exit("house", "again", titles, "none", new_game=True)
g.exit("yard", "start", yard, "gate")
g.exit("yard", "back", hall, "in")
g.exit(tale, "next", yard, "gate")
g.exit(yard, "show", tale, "none")   # of the scene, not of the map: what it leads back to begins anew all the same
g.start(titles, "none")
pack.add_graph(g)
pack.write(sys.argv[1], sys.argv[2])
