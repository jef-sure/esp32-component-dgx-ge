"""
The pack of test_talk_tcl.c (talks.pack): dialogs in Tcl written by hand, others translated from the language of
.dlg (dgx_ge_dialog_tcl.py), some the same as those by hand, and dialogs that do what a dialog may not.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), "..", "..", "tools"))
from dgx_ge_dialog_tcl import translate_dialog  # noqa: E402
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
        if {[role count kid WINE]} {answer "Have a drink." Drink}
        answer "Your death." fight
        silence 8000 Silent
        choose kid
    }
    method Friend {} {
        role tell guard calm
        say guard "Pass, then." -ms 2000
        goto start
    }
    method Drink {} {
        role give kid WINE 1 guard
        role tell guard calm
        say guard "...good wine. Pass." -ms 3000 -important
        goto start
    }
    method Silent {} {say guard "Well? Speak!" -ms 2000; goto start}
    method fight {} {style shout; say guard "So be it!" -ms 1000}
}
cast guard GUARD -name "Guard" -face A
cast kid KID -name "Prince"
""", """dialog guard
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
""", """dialog settings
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
        role tell guard hit
        role tell kid hit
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
""", """dialog numbers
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


# dialogs of .dlg to be translated, as are those of TWINS
TRANSLATED = {
    "swap": """dialog swap
roles guard GUARD "Guard", kid KID "Prince"
style talk
label ask
    choose kid
        "Leave." -> out
        "Take the wine." if count(WINE) == 0 -> take
        "Give back the wine." if count(WINE) > 0 -> back
        "Wait." -> ask
label take
    give guard WINE 1 to kid
    say guard "Take it."
    goto ask
label back
    give kid WINE 1 to guard
    goto ask
label out
    end
""",
    "rest": """dialog rest
roles guard GUARD, kid KID
pause
    tell guard hit             # before the first line: as the talk begins
    say game "Resting." 1s
    tell kid hit               # after the line's time
    say kid "{hp}, {gold}"
    choose kid
        "Again." if hp < 9 -> more
        "So many." if hp % 2 and gold == 21 -> even
    say guard "Nothing to say. {anger}"
    end
label more
    tell kid hit
    say! kid "it costs $5 [cash] \\"now\\" \\\\ {open"
label even
    say game "Clear {game_var.clear}" "Clears {game_var.clear}" 700ms
""",
    "loud": """dialog loud
say game "Now." 300ms
choose game 9s -> late
    "Volume" control SLIDER game_var.clear
    "Too loud." if game_var.clear > 6 -> out
    "Fine." if game_var.clear <= 6 and not game_var.sound -> out
    "Sound" control SWITCH game_var.sound
    "Motto" if game_var.sound field name
    "Leave it." -> late
label late
    say game "Too late. {game_var.clear}, {game_var.sound}" 1s
    goto last
label out
    choose game 2s -> late
        "Again." if game_var.pad == 0 -> out
        "Pad" if game_var.sound control SWITCH game_var.pad
    say game "Never."
label last
    end
""",
    "own": """dialog own
roles guard GUARD
game KID
label only
    say game "{hp} of {gold}" 2s
    say! game "Long news." 1s
    tell guard calm
    choose game 3s -> late
        "Again." if gold > 20 or count(WINE) -> only
        "Drink." if count(WINE) > 1 and hp & 1 -> late
    end
label late
    say game "Too late."
    end
""",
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
    "sends": one("method start {} {send calm -to holder}", first="enum event calm\n"),
    "asks_talk": one("method start {} {talk 0}"),
    "asks_place": one("method start {} {set r [scene here]}"),
    "enters": one("method start {} {scene enter 1}"),
    "counts": one("method start {} {pocket count WINE; say game \"x\"}"),
    "tells_game": one("method start {} {role tell game calm}", first="enum event calm\n"),
    "gives_none": one("method start {} {role give guard WINE 0 kid}", CAST, "game guard kid"),
    "asks_none": one("method start {} {role param guard nothing}", CAST, "game guard kid"),
    "stranger": one("method start {} {set r 2; say $r \"{anger} left\"}", CAST, "game guard kid"),
    "too_long": one("method start {} {set n 70000; say game \"x\" -ms $n}"),
    # a page of settings that does something besides
    "page_says": one("method start {} {say game \"x\"; setting \"Sound\" SWITCH sound; choose game}"),
    "page_tells": one("method start {} {role tell guard calm; setting \"Sound\" SWITCH sound; choose game}", CAST, "game guard kid", "enum event calm\n"),
    "page_writes": one("method start {} {incr ::game(clear); setting \"Sound\" SWITCH sound; choose game}"),
    "page_counts": one("variable n\nmethod start {} {incr n; field \"Name\" name; choose game}"),
    "page_later": one("method start {} {if {$::game(sound)} {say game \"Loud.\"}; setting \"Sound\" SWITCH sound; choose game}"),
    "page_goes": one("method start {} {if {$::game(sound)} {goto far}; setting \"Sound\" SWITCH sound; choose game}\nmethod far {} {say game \"x\"}"),
    # a page reached by a line and a goto, one that has no answers once its setting has changed
    "page_after": one("method start {} {say game \"First.\"; goto page}\nmethod page {} {setting \"Sound\" SWITCH sound; answer \"Back\" start; choose game}"),
    "page_ends": one("method start {} {if {!$::game(sound)} {setting \"Sound\" SWITCH sound}; choose game; say game \"Loud.\"}"),
    # answers, or a silence, given before the goto to the page: the page run again would lose them
    "page_before": one("method start {} {answer \"Back\" start; goto page}\nmethod page {} {setting \"Sound\" SWITCH sound; choose game}"),
    "page_hushed": one("method start {} {silence 900 start; goto page}\nmethod page {} {setting \"Sound\" SWITCH sound; choose game}"),
    # the same with no setting among them is a choice as any other
    "gathered": one("method start {} {answer \"Back\" start; goto more}\nmethod more {} {answer \"On\" more; choose game}"),
    # tells the game, and goes on
    "anew": one("method start {} {say game \"One.\"; signal 9; say game \"Two.\"}"),
    # what a dialog does besides lines
    "does": one("variable tries\nconstructor {} {set tries 3}\nmethod start {} {\n    incr tries; incr ::game(clear); signal 3; sound 2\n"
                "    say game \"{tries} tries\"\n    set ::game(clear) [role param kid gold]\n    say game \"{game_var.clear} gold\"\n}", CAST, "game guard kid"),
    "own_kind": one("method start {} {say game \"{gold} gold\"}", CAST + "cast game KID\n", "game guard kid"),
    "nobody": one("method start {} {role tell guard calm; role give guard WINE 1 kid; say guard \"{hp} left\"; "
                  "if {[role count guard WINE] == 0 && [role param guard hp] == 0} {say game \"None.\"}}", CAST, "game guard kid", "enum event calm\n"),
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
old = {name: text for name, (_, text) in TWINS.items()} | TRANSLATED
made = {}
for name, text in old.items():
    named = text.split(None, 2)[1]
    made[name], told = translate_dialog(text.replace(named, name + "_made", 1), named + ".dlg")
    assert told == [], told
pack.add_dialogs([written(f"dialogs/{name}_made.tcl", text) for name, text in made.items()])
with open(os.path.join(out, "talks_made.h"), "w", encoding="utf-8") as f:
    f.write("/* made by make_talks_pack.py: the dialogs translated */\n#define TALKS_MADE(X)"
            + "".join(f' \\\n    X("{name}", TALKS_BLOB_{name.upper()}_MADE)' for name in made) + "\n")
pack.write(os.path.join(out, "talks.pack"), os.path.join(out, "talks_pack.h"))
