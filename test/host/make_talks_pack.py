"""
The pack of test_talk_tcl.c (talks.pack): dialogs in Tcl, those of twins/ each beside the same one in the language of
.dlg, which are to go alike whatever is pressed; the rest are dialogs that do what a dialog may not.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_pack import Pack  # noqa: E402

out = os.path.abspath(sys.argv[1])

GUARD = """enum event calm hit
oo::class create GUARD {
    variable hp anger
    constructor {} {set hp 5; set anger 1}
    method watch {} {frame A 100}
    method calmed {} {signal 7; incr hp; set anger 0; frame B 100}
    method struck {} {incr hp -1; signal 8; frame B 50}
}
pockets 4
group all watch calmed
on calm all calmed now
on hit all struck now
on hit struck struck now
"""
KID = """enum event hit
oo::class create KID {
    variable hp gold
    constructor {} {set hp 1; set gold 21}
    method rest {} {frame A 100}
    method struck {} {incr hp; frame B 100}
}
pockets 4
on hit rest struck now
on hit struck struck now
"""
WINE = "oo::class create WINE {\n    method rest {} {frame A 100}\n}\n"
SWITCH = """enum event activate more less
oo::class create SWITCH {
    variable value
    method shown {} {frame A 100; hold}
    method changed {} {set value [expr {!$value}]; frame B 100; hold}
}
on activate shown changed now
"""
SLIDER = """enum event activate more less
oo::class create SLIDER {
    variable value least most step
    constructor {} {set value 0; set least 0; set most 10; set step 5}
    method shown {} {frame A 100; hold}
    method up {} {if {$value < $most} {incr value $step}; frame B 100; hold}
    method down {} {if {$value > $least} {incr value [expr {-$step}]}; frame B 100; hold}
}
on more shown up now
on less shown down now
"""

TWINS = {
    "guard_post": ("""enum role game guard kid
enum event calm
oo::class create guard_post {
    method start {} {
        style talk
        say guard "Halt! Who goes there?"
        answer "A friend." Friend
        if {[role has kid WINE]} {answer "Have a drink." Drink}
        answer "Your death." fight
        silence 8000 Silent
        choose kid
    }
    method Friend {} {
        tell role guard calm
        say guard "Pass, then." -ms 2000
        goto start
    }
    method Drink {} {
        role give kid WINE 1 guard
        tell role guard calm
        say guard "...good wine. Pass." -ms 3000 -important
        goto start
    }
    method Silent {} {say guard "Well? Speak!" -ms 2000; goto start}
    method fight {} {style shout; say guard "So be it!" -ms 1000}
}
cast guard GUARD -name "Guard" -face A
cast kid KID -name "Prince"
""", """dialog guard_old
roles guard GUARD "Guard" face A, kid KID "Prince"
label start
    style talk
    say guard "Halt! Who goes there?"
    choose kid 8s -> silent
        "A friend." -> friend
        "Have a drink." if count(WINE) > 0 -> drink
        "Your death." -> fight
label friend
    tell guard calm
    say guard "Pass, then." 2s
    goto start
label drink
    give kid WINE 1 to guard
    tell guard calm
    say! guard "...good wine. Pass." 3s
    goto start
label silent
    say guard "Well? Speak!" 2s
    goto start
label fight
    style shout
    say guard "So be it!" 1s
    end
"""),
    "settings": ("""enum role game
oo::class create settings {
    method start {} {
        style menu
        setting "Sound" SWITCH sound
        if {$::game(board) & $GAMEPAD} {setting "Gamepad" SWITCH pad}
        if {$::game(board) & $GAMEPAD && $::game(pad)} {setting "Clear" SLIDER clear}
        field "Name" name
        answer "Back" back
        silence 5000 back
        choose game
    }
    method back {} {say game "Clear {game_var.clear}, sound {game_var.sound}" -ms 1000}
}
pause
""", """dialog settings_old
pause
label start
    style menu
    choose game 5s -> back
        "Sound" control SWITCH game_var.sound
        "Gamepad" if game_var.board & GAMEPAD control SWITCH game_var.pad
        "Clear" if game_var.board & GAMEPAD and game_var.pad control SLIDER game_var.clear
        "Name" field name
        "Back" -> back
label back
    say game "Clear {game_var.clear}, sound {game_var.sound}" 1s
    end
"""),
    "numbers": ("""enum role game guard kid
enum event hit
oo::class create numbers {
    method start {} {
        say guard "{hp} life" "{hp} lives"
        say kid "{gold} of {hp}"
        say game "Clear {game_var.clear}"
        say guard "Halt!" -important
        tell role guard hit
        tell role kid hit
        say guard "{hp} life" "{hp} lives" -ms 500
        choose kid
        answer "Again." start
        answer "Enough." enough
        choose guard
    }
    method enough {} {say kid "One life" "{hp} lives"}
}
cast guard GUARD
cast kid KID
""", """dialog numbers_old
roles guard GUARD, kid KID
label start
    say guard "{hp} life" "{hp} lives"
    say kid "{gold} of {hp}"
    say game "Clear {game_var.clear}"
    say! guard "Halt!"
    tell guard hit
    tell kid hit
    say guard "{hp} life" "{hp} lives" 500ms
    choose guard
        "Again." -> start
        "Enough." -> enough
label enough
    say kid "One life" "{hp} lives"
    end
"""),
}


def one(body, more="", roles="game", first=""):
    return f"enum role {roles}\n{first}oo::class create %s {{\n{body}\n}}\n{more}"


CAST = "cast guard GUARD\ncast kid KID\n"
ALONE = {
    # what ends a dialog, the cause in the log
    "many": one("method start {} {for {set i 0} {$i < 17} {incr i} {answer \"x\" start}; choose game}"),
    "most": one("method start {} {for {set i 0} {$i < 16} {incr i} {answer \"x\" far}; choose game}\nmethod far {} {say game \"Far.\"}"),
    "around": one("method start {} {goto start}"),
    "breaks": one("method start {} {say game \"One.\"; error oops}"),
    "deep": one("method start {} {my speaks}\nmethod speaks {} {say game \"x\"}"),
    "caught": one("method start {} {catch {my speaks}; catch {my asks}; say game \"After.\"; choose game}\nmethod speaks {} {say game \"x\"}\n"
                  "method asks {} {answer \"Yes.\" start; choose game}"),
    "empty": one("method start {} {say game [expr {1}]}").replace("[expr {1}]", '""'),
    "moves": one("method start {} {frame A 100}"),
    "counts": one("method start {} {pocket count WINE; say game \"x\"}"),
    "tells_game": one("method start {} {tell role game calm}", first="enum event calm\n"),
    "gives_none": one("method start {} {role give guard WINE 0 kid}", CAST, "game guard kid"),
    "asks_none": one("method start {} {role param guard nothing}", CAST, "game guard kid"),
    "stranger": one("method start {} {set r 2; say $r \"{anger} left\"}", CAST, "game guard kid"),
    "too_long": one("method start {} {set n 70000; say game \"x\" -ms $n}"),
    # a page of settings that does something besides
    "page_says": one("method start {} {say game \"x\"; setting \"Sound\" SWITCH sound; choose game}"),
    "page_tells": one("method start {} {tell role guard calm; setting \"Sound\" SWITCH sound; choose game}", CAST, "game guard kid", "enum event calm\n"),
    "page_writes": one("method start {} {incr ::game(clear); setting \"Sound\" SWITCH sound; choose game}"),
    "page_counts": one("variable n\nmethod start {} {incr n; field \"Name\" name; choose game}"),
    "page_later": one("method start {} {if {$::game(sound)} {say game \"Loud.\"}; setting \"Sound\" SWITCH sound; choose game}"),
    "page_goes": one("method start {} {if {$::game(sound)} {goto far}; setting \"Sound\" SWITCH sound; choose game}\nmethod far {} {say game \"x\"}"),
    # a page reached by a line and a goto, one that has no answers once its setting has changed
    "page_after": one("method start {} {say game \"First.\"; goto page}\nmethod page {} {setting \"Sound\" SWITCH sound; answer \"Back\" start; choose game}"),
    "page_ends": one("method start {} {if {!$::game(sound)} {setting \"Sound\" SWITCH sound}; choose game; say game \"Loud.\"}"),
    # what a dialog does besides lines
    "does": one("variable tries\nconstructor {} {set tries 3}\nmethod start {} {\n    incr tries; incr ::game(clear); signal 3; sound 2\n"
                "    say game \"{tries} tries\"\n    set ::game(clear) [role param kid gold]\n    say game \"{game_var.clear} gold\"\n}", CAST, "game guard kid"),
    "own_kind": one("method start {} {say game \"{gold} gold\"}", CAST + "cast game KID\n", "game guard kid"),
    "nobody": one("method start {} {tell role guard calm; role give guard WINE 1 kid; say guard \"{hp} left\"; "
                  "if {[role has guard WINE] == 0 && [role param guard hp] == 0} {say game \"None.\"}}", CAST, "game guard kid", "enum event calm\n"),
    "found": one("method start {} {say game \"Found!\"}"),
}


def written(name, text):
    path = os.path.join(out, name)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)
    return path


pack = Pack("TALKS")
art = pack.add_set("ART", [(255, 0, 0)])
for image in ("A", "B"):
    pack.add_image(image, art, 1, 1, [1], 4)
pack.add_constants(GAMEPAD=2)
for variable in ("sound", "board", "pad", "clear"):
    pack.add_variable(variable, 0)
pack.add_field("name", 16)
pack.add_kinds([(name, written(name + ".tcl", text)) for name, text in
                (("GUARD", GUARD), ("KID", KID), ("WINE", WINE), ("SWITCH", SWITCH), ("SLIDER", SLIDER))])
pack.add_dialogs([written(f"dialogs/{name}.tcl", text) for name, (text, _) in TWINS.items()]
                 + [written(f"dialogs/{name}.tcl", text.replace("%s", name)) for name, text in ALONE.items()])
for _, text in TWINS.values():
    pack.add_dialog(text)
pack.write(os.path.join(out, "talks.pack"), os.path.join(out, "talks_pack.h"))
