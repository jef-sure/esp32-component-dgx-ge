# a dialog that stops the game, with a tell before its first line and one after a line with a time: the world stands
# while it goes on, its line goes by the talk's own time
enum role game hero
enum event hit

oo::class create rest {
    method start {} {
        tell role hero hit  ;# before the first line: as the talk begins
        say game "Resting." -ms 1000
        tell role hero hit  ;# after the line's time
    }
}

cast hero HERO

pause
