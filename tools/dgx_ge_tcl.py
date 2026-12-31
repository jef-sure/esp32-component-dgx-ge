"""
The scripts of kinds in Tcl for the packer of DGX-GE (Pack.add_kinds of dgx_ge_pack.py): the compiler of DGX, dgx_tclc,
makes one module of all of them, the blob SCRIPTS of the pack, and each kind gets a blob of its own, DGAN 14, which says
by numbers which methods of the module are its scripts and what its declarations say (on, keys, take, ...). The dialogs of
the pack are classes of the same module (dgx_ge_talk.py). The commands of the scripts are described in src/tcl/*.tcmd.

The compiler is built once for each DGX, from its sources, into $XDG_CACHE_HOME/dgx-ge (~/.cache/dgx-ge), by the C
compiler of the computer; DGX_TCLC names one made otherwise, DGX_DIR the DGX to take, 0.13.3 or newer.
"""

import difflib
import hashlib
import os
import re
import struct
import subprocess
import sys
import tempfile
from collections import Counter, namedtuple

MAGIC = 0x4E414744  # "DGAN"
VERSION = 14
WHEN_GROUP = 0x80  # DGX_GE_ANIM_RULE_GROUP: the source of a rule is a group
TAKE = {"pockets": 1, "hand": 2, "search": 3}  # DGX_GE_TAKE_*
SCRIPTS_MAX = 255
VARS_MAX = 255  # a struct of DGX has so many fields
LATER = ("kind", "talk", "exit", "timer", "music")  # what may be added to the pack after the scripts that name it
# send with the name after -to not written out: a line that is no comment, up to the command, its words, the $ or [
SENT_TO = re.compile(r"^(?!\s*#)(?:(?!;\s*#).)*?(?:^|[;\[{])\s*(send\b(?:\$\{\w+\}|\\\n|[^;\n}])*?\s-to(?:\s|\\\n)+(\$(?:\{\w+\}|\w+)|\[[^\n\]]*\]?))", re.M)
IMAGE_LAST = 32767  # the last picture a script can name
PROMISED = "it was to be added after the scripts (later), and the pack has none"

ENGINE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
NAME = "jef-sure__dgx"
EXE = ".exe" if os.name == "nt" else ""


# --- the compiler ----------------------------------------------------------------------------------------------------

def dgx_dir():
    """
    The directory of DGX: DGX_DIR, else where a build of ESP-IDF takes it from, seen from the engine: components/ of the
    project, beside the engine, managed_components/; else a checkout beside the engine's.
    """
    given = os.environ.get("DGX_DIR")
    beside = [os.path.join(ENGINE, *p) for p in (("..", "..", "components", NAME), ("..", NAME), ("..", "..", "managed_components", NAME),
                                                 ("..", "esp32-component-dgx"))]
    # the paths as they are written: of an engine that is a link, or a folder of them, beside the link and not beside
    # what it leads to
    paths = list(dict.fromkeys(os.path.abspath(p) for p in ([given] if given else beside)))
    for path in paths:
        if os.path.isdir(os.path.join(path, "src")):
            return path
    raise ValueError(f"DGX_DIR: no DGX in {paths[0]}" if given else f"no DGX beside the engine ({', '.join(paths)}): DGX_DIR says where it is")


def _cache():
    """The folder the compiler is kept in, from the root: the compiler is run in the folder of the scripts, not here."""
    return os.path.abspath(os.path.join(os.environ.get("XDG_CACHE_HOME") or os.path.join(os.path.expanduser("~"), ".cache"), "dgx-ge"))


def compiler(dgx=None):
    """The path of dgx_tclc: DGX_TCLC, else the one of this DGX (dgx_dir()), built into the cache when it is not there."""
    if os.environ.get("DGX_TCLC"):
        named = os.path.abspath(os.environ["DGX_TCLC"])
        if not os.path.isfile(named):
            raise ValueError(f"DGX_TCLC: no compiler {named}")
        return named
    dgx = dgx or dgx_dir()
    tcl, include, builder = os.path.join(dgx, "src", "tcl"), os.path.join(dgx, "include"), os.path.join(dgx, "tools", "dgx_tclc_build.py")
    if not os.path.isfile(builder):
        raise ValueError(f"the DGX in {dgx} has no compiler of Tcl ({os.path.join('tools', os.path.basename(builder))}): the scripts of kinds in Tcl "
                         "need DGX 0.13.3 or newer")
    sources = [builder, os.path.join(dgx, "tools", "dgx_tclc.c")]
    for folder, names in ((tcl, r".*\.[ch]"), (include, r"dgx_tcl.*\.h")):
        sources += [os.path.join(folder, n) for n in sorted(os.listdir(folder)) if re.fullmatch(names, n)]
    digest = hashlib.sha256()
    for path in sources:
        with open(path, "rb") as f:
            text = f.read()
        digest.update(f"{os.path.basename(path)} {len(text)}\n".encode() + text)
    cache = _cache()
    made = os.path.join(cache, f"dgx_tclc-{digest.hexdigest()[:16]}{EXE}")
    if os.path.isfile(made):
        return made
    try:
        os.makedirs(cache, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=cache) as tmp:  # made beside its place, then put there: two builds may run at once
            path = os.path.join(tmp, "dgx_tclc" + EXE)
            run = subprocess.run([sys.executable, builder, dgx, path], capture_output=True, text=True)
            if run.returncode:
                raise ValueError(run.stderr.strip() or f"{builder}: exit code {run.returncode}")
            try:
                os.replace(path, made)
            except OSError:
                if not os.path.isfile(made):  # another build has put its own there, and runs it (Windows)
                    raise
    except OSError as e:
        raise ValueError(f"the compiler of the scripts in Tcl cannot be kept in {cache} ({e.strerror or e}): XDG_CACHE_HOME names another folder "
                         "for it") from e
    return made


def _run(command, folder):
    """The compiler run in the folder of the scripts: what it answers; one that does not run is told of, with the variable to set."""
    try:
        return subprocess.run(command, capture_output=True, text=True, encoding="utf-8", cwd=folder)
    except OSError as e:
        cure = "DGX_TCLC names it" if os.environ.get("DGX_TCLC") else f"XDG_CACHE_HOME names another folder for it than {_cache()}"
        raise ValueError(f"the compiler of the scripts in Tcl, {command[0]}, does not run ({e.strerror or e}): {cure}") from e


def run_tcl(text, name):
    """
    What a script prints, run here by the interpreter the firmware has (dgx_tclc -r): the packer works out by it what the
    board only looks up. name: the file its errors name. An error of the script is a ValueError with its file and line.
    """
    with tempfile.TemporaryDirectory() as folder:
        with open(os.path.join(folder, name), "w", encoding="utf-8") as f:
            f.write(text)
        command = compiler()
        run = _run([command, "-r", name], folder)
    if run.returncode:
        if run.stderr.startswith("usage:"):
            raise ValueError(f"the expressions in Tcl need DGX 0.13.3 or newer: {command} runs no scripts")
        raise ValueError(run.stderr.strip())
    return run.stdout


# --- the expressions of tiles -------------------------------------------------------------------------------------------

CELL_BITS = 12  # an expression of a tile reads so many bits of its cell at most: a table of 4096 answers


def _names_read(text, fields, where):
    """The fields an expression of a tile reads, in order; an error for a name that is none, and for a name with no $."""
    read = [a or b for a, b in re.findall(r"\$(?:\{(\w+)\}|(\w+))", text)]
    for n in read:
        if n not in fields:
            raise ValueError(f"{where}: '{text}': no ${n} in a tile: there are {', '.join('$' + f for f in fields)}")
    bare = re.sub(r'\$(\{\w+\}|\w+)|"[^"]*"|\w+\s*\(|\d\w*', " ", text)
    for n in re.findall(r"[A-Za-z_]\w*", bare):
        if n in fields or n in ("and", "or", "not"):
            instead = f"${n}" if n in fields else {"and": "&&", "or": "||", "not": "!"}[n]
            raise ValueError(f"{where}: '{text}': {instead}, not {n}: an expression of a tile is one of expr of Tcl "
                             "(tools/dgx_ge_anim_tcl.py translates a document of the old language)")
    return list(dict.fromkeys(read))


def _runs(read, fields):
    """The bits the fields take of the words of a cell, each once: [(word, first, bits)], those side by side together."""
    taken = sorted({(fields[n][0], b) for n in read for b in range(fields[n][1], fields[n][1] + fields[n][2])})
    runs = []
    for word, bit in taken:
        if runs and runs[-1][0] == word and runs[-1][1] + runs[-1][2] == bit:
            runs[-1][2] += 1
        else:
            runs.append([word, bit, 1])
    return runs


def cell_tables(expressions, fields):
    """
    The expressions of tiles worked out for all a cell may be, so a board only looks an answer up. expressions: {the text of
    one: where it stands, for its errors}; fields: {name: (word, first, bits)}, the words 0 the modifier of a cell and 1 its
    variant. Gives {text: a whole number, when it is the same in every cell, else the bytes of its table}, a table as
    dgx_ge_tiles.h tells of it. Each answer is rounded to the nearest whole number, a half away from zero.
    """
    runs, texts, script, lines = {}, list(expressions), [], {}
    for i, text in enumerate(texts):
        where = expressions[text]
        if "\n" in text:
            raise ValueError(f"{where}: '{text}': an expression of a tile is one line")
        read = _names_read(text, fields, where)
        runs[text] = _runs(read, fields)
        count = sum(r[2] for r in runs[text])
        if count > CELL_BITS:
            whole = f"; ${read[0]} is all of it: name the bits it reads as a field" if len(read) == 1 and read[0] == "variant" else ""
            raise ValueError(f"{where}: '{text}' reads {count} bits of its cell, {CELL_BITS} at most{whole or ': name fewer of them as a field'}")
        # 0n and 0r: no field is named so
        script.append(f"for {{set 0n 0}} {{$0n < {1 << count}}} {{incr 0n}} {{")
        for n in read:
            word, first, bits = fields[n]
            at = 0
            for w, f, b in runs[text]:
                if w == word and f <= first < f + b:
                    at += first - f
                    break
                at += b
            script.append(f"set {n} [expr {{($0n >> {at}) & {(1 << bits) - 1}}}]")
        # what it answers is taken apart from the rounding: 1 + 1 rounded is 2, and "a" is told as no number
        script += [f"if {{[catch {{expr {{{text}}}}} 0r] || [catch {{expr {{round($0r)}}}} 0r]}} {{puts \"! {i} $0n $0r\"; break}}", "puts $0r", "}", f"puts \"= {i}\""]
        lines[len(script) - 3] = text
    out = {}
    if not texts:
        return out
    try:
        said = run_tcl("\n".join(script) + "\n", "expressions.tcl")
    except ValueError as e:
        told = re.match(r"expressions\.tcl:(\d+): (.*)", str(e), re.S)
        if not told or int(told[1]) not in lines:
            raise
        text = lines[int(told[1])]
        raise ValueError(f"{expressions[text]}: '{text}': {told[2]}") from None
    answers = []
    for line in said.splitlines():
        if line[0] == "!":
            _, i, n, why = line.split(" ", 3)
            text, values, at = texts[int(i)], [], {}
            for w, f, b in runs[text]:
                for bit in range(b):
                    at[w, f + bit] = int(n) >> len(at) & 1
            for name in _names_read(text, fields, ""):
                w, f, b = fields[name]
                values.append(f"{name} = {sum(at[w, f + bit] << bit for bit in range(b))}")
            raise ValueError(f"{expressions[text]}: '{text}'" + (f" at {', '.join(values)}" if values else "") + f": {why}")
        if line[0] != "=":
            answers.append(int(line))
            continue
        text, low = texts[int(line[2:])], min(answers)
        span = max(answers) - low
        if low < -32768 or max(answers) > 32767:
            raise ValueError(f"{expressions[text]}: '{text}' answers {low}..{max(answers)}, -32768..32767 at most")
        if not span:
            out[text] = low
        else:
            width = 0 if span == 1 else 1 if span < 256 else 2
            if width:
                body = b"".join((a - low).to_bytes(width, "little") for a in answers)
            else:
                body = sum(a - low << i for i, a in enumerate(answers)).to_bytes((len(answers) + 7) // 8, "little")
            out[text] = struct.pack("<BBh", len(runs[text]), width, low) + b"".join(bytes(r) for r in runs[text]) + body
        answers = []
    return out


# what the compiler lists of a module (dgx_tclc -p). procs: (name, number, local variables); classes: by name; declared:
# (class, the word of the declaration, its words), in order; enums: (file, enum) -> the names it gives, by their numbers
Procs = namedtuple("Procs", "procs classes declared enums")
# methods: (name, the number of its procedure, exported); variables: (name, the value it starts with), by their numbers;
# base: the name of the class it is below, None none
Class = namedtuple("Class", "number base methods variables fields")
# a module: its bytes, its list (Procs), what it uses (the lines of dgx_tclc -u), the warnings, the texts of its files by
# the names errors show, the file of each class, the one with its line oo::class create <name>, the tables of lines when
# they are not in it, else None; phrases: (class, text, where) of the texts of dialogs, by their numbers; calls: (class,
# command, where, {word: phrase, -1 an empty text}, {word: value} of those written as they are) of the commands that have one
Module = namedtuple("Module", "bytes procs used warnings texts homes lines phrases calls")


def _words(line):
    """The elements of a list of Tcl on a line, as dgx_tclc writes them: bare, in braces, or with backslashes."""
    words, i = [], 0
    while i < len(line):
        if line[i] == " ":
            i += 1
            continue
        word = ""
        if line[i] == "{":
            depth, start = 1, i + 1
            while depth:
                i += 1
                if line[i] == "\\":
                    i += 1
                else:
                    depth += {"{": 1, "}": -1}.get(line[i], 0)
            word, i = line[start:i], i + 1
        else:
            while i < len(line) and line[i] != " ":
                if line[i] == "\\":
                    i += 1
                    word += {"n": "\n", "t": "\t", "r": "\r", "f": "\f", "v": "\v"}.get(line[i], line[i])
                else:
                    word += line[i]
                i += 1
        words.append(word)
    return words


def read_procs(text):
    """The list of a module, as dgx_tclc -p writes it: Procs."""
    got = Procs([], {}, [], {})
    for line in text.splitlines():
        w = _words(line)
        if len(w) == 3 and w[1].isdigit() and w[2].isdigit():  # a procedure, whatever its name: no other line is of a name and two numbers
            got.procs.append((w[0], int(w[1]), int(w[2])))
        elif not w:
            continue
        elif w[0] == "class":
            got.classes[w[1]] = Class(int(w[2]), w[3] or None, [], [], [])
        elif w[0] == "method":
            got.classes[w[1]].methods.append((w[2], int(w[3]), w[4] == "1"))
        elif w[0] == "variable":
            got.classes[w[1]].variables.append((w[2], int(w[4])))
        elif w[0] == "field":
            got.classes[w[1]].fields.append(w[2])
        elif w[0] == "declare":
            got.declared.append((w[1], w[2], w[3:]))
        elif w[0] == "enum":
            got.enums.setdefault((w[1], w[2]), []).append(w[3])
    return got


def read_phrases(text):
    """The phrases of a module and the calls that have them, as dgx_tclc -P writes them: Module.phrases and Module.calls."""
    phrases, calls = [], []
    for line in text.split("\n")[:-1]:
        w = _words(line)
        if w[0] != "call":
            phrases.append((w[1], w[2], f"{w[3]}:{w[4]}"))
            continue
        texts, words = _words(w[5]), _words(w[6])
        calls.append((w[1], w[2], f"{w[3]}:{w[4]}", {n: int(v) for n, v in zip(texts[::2], texts[1::2])}, dict(zip(words[::2], words[1::2]))))
    return phrases, calls


NO_VARIABLES = "no_variables"  # the field of ::game in a pack that declares none: no variable, so that every name is a mistake


def _names_text(names, own_game=False):
    """
    The names of the pack as a file of descriptions of dgx_tclc: those a script can write as a name. own_game: a file of
    the game's own describes ::game (struct game), whose variables the game links itself.
    """
    def ok(name):
        return re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", name)

    lines = []
    for enum, members in names.items():
        if enum not in ("const", "game", "who", "why") and any(ok(n) for n in members):
            lines.append(f"enum {enum} " + " ".join(f"{{{n} {v}}}" for n, v in members.items() if ok(n)))
    lines += [f"const {n} {v}" for n, v in names.get("const", {}).items()]
    if names.get("game") or not own_game:
        lines.append("struct game dgx_ge_game_vars_t " + " ".join(f"{{{n} int32}}" for n in names.get("game") or [NO_VARIABLES]))
    return "\n".join(lines) + "\n"


def _mistake(text, names):
    """What dgx_tclc says of a mistake; of a name the pack has not, why not, where that is known, or the names alike."""
    text = "\n".join(line for line in text.splitlines() if ": warning: " not in line)
    text = re.sub(r"^names\.tcmd:\d+: ", "the names of the pack: ", text)
    m = re.search(r': bad (\w+) "([^"]*)": (?P<list>must be )?', text)
    if m and m.group(1) in names:
        why = names.get("why", {}).get(m.group(1, 2))
        alike = difflib.get_close_matches(m.group(2), names[m.group(1)], 3)
        if m.group(1) == "talk" and m.group("list"):  # a dialog has its name and that of its blob there: said once
            twins = {name.upper() for name in names["talk"] if name != name.upper()}
            told = [n for n in re.split(r",? or |, (?:or )?", text[m.end():].split("\n")[0]) if n not in twins]
            listed = ", ".join(told[:-1]) + (", or " if len(told) > 2 else " or ") + told[-1] if len(told) > 1 else "".join(told)
            text = text[:m.end()] + listed + text[m.end():].partition("\n")[1] + text[m.end():].partition("\n")[2]
        if why:
            text += f"; {why}"
        elif m.group(1) == "who" and len(names["who"]) == 1:
            text += f'; the pack gives no names: add_who("{m.group(2)}"), or "who" of a document, before the scripts that name it'
        elif alike and not m.group("list"):
            text += f"; names alike: {', '.join(alike)}"
        if not why and m.group(1) in LATER:
            text += f'; one the pack gets after the scripts is named to them ahead: later={{"{m.group(1)}": ["{m.group(2)}"]}}'
    text = re.sub(rf'(: bad field "([^"]*)" of game: )must be {NO_VARIABLES}$', r"\1the pack declares no variables of the game: "
                  r'add_variable("\2", <its first value>), or "variables" of a document, before the scripts that name it', text, flags=re.M)
    return text or "dgx_tclc failed, and says nothing"


EXPORTS = "(exports)"  # the name of the file compile_kinds adds


def compile_kinds(files, names, commands=(), lines=None, exports=None):
    """
    The module of these files of scripts: Module. files: [(name, path)], the name errors show, the path from one folder
    for all of them, in which the compiler runs: no path of the computer gets into the module. names: the names of the
    pack: by enum of src/tcl/*.tcmd (image, talk, ...) names to their numbers; "const": the constants of the game; "game":
    the names of its variables, with none of which a script that names one is refused; "why": (enum, name) -> why the pack
    has no such name, for its error. commands: files of descriptions (.tcmd) of commands of the game in C. lines: true, the
    tables of lines are left out of the module and given beside it (dgx_tclc -l). exports: {class: methods} for its class to
    export though their names begin with a capital letter. A mistake is a ValueError that begins with the file and the line.
    """
    folder = next(os.path.abspath(path)[:-len(name)] for name, path in files if not name.startswith(".."))
    texts = {}
    for name, path in files:
        with open(path, encoding="utf-8") as f:
            texts[name] = f.read()
    own_game = False
    for path in filter(os.path.isfile, commands):  # one that is not there is told of by the compiler
        with open(path, encoding="utf-8") as f:
            own_game = own_game or bool(re.search(r"^\s*struct\s+game\s", f.read(), flags=re.M))
    engine = os.path.join(ENGINE, "src", "tcl")
    with tempfile.TemporaryDirectory() as tmp:
        def at(name):
            return os.path.join(tmp, name)

        # the params of an actor are counted by the packer, for the header: here a class has as many as it likes
        with open(os.path.join(engine, "dgx_ge_actor.tcmd"), encoding="utf-8") as f:
            actor = re.sub(r"^(owner .* params )\d+", r"\g<1>255", f.read(), flags=re.M)
        # the names for send -to beside the engine's own: as members of its file they are words of -to and no constants, so
        # that a variable of a script may be named as they are
        members = "".join(f" {{{n} {v}}}" for n, v in names.get("who", {}).items() if n != "holder")
        actor = re.sub(r"^enum who .*", lambda m: m.group() + members, actor, flags=re.M)
        for name, text in (("dgx_ge_actor.tcmd", actor), ("names.tcmd", _names_text(names, own_game))):
            with open(at(name), "w", encoding="utf-8") as f:
                f.write(text)
        described = [at("dgx_ge_actor.tcmd"), os.path.join(engine, "dgx_ge_music.tcmd"), os.path.join(engine, "dgx_ge_timer.tcmd"),
                     at("names.tcmd")] + [os.path.relpath(c, folder) for c in commands]
        command = [compiler()] + [w for path in described for w in ("-c", path)] + ["-p", at("procs"), "-P", at("phrases"), "-u", at("used"), "-o",
                                                                                          at("module")]
        if lines:
            command += ["-l", at("lines")]
        more = []
        if exports:  # said by one file more, after the classes: beside copies of the others, for its path to be as short as theirs
            above = max(name.split("/").count("..") for name, _ in files)
            home = os.path.join(tmp, "files", *["in"] * above)
            os.makedirs(home)
            for name, text in {**texts, EXPORTS: "".join(f"oo::define {cls} {{export {' '.join(of)}}}\n" for cls, of in exports.items())}.items():
                os.makedirs(os.path.dirname(os.path.join(home, name)), exist_ok=True)
                with open(os.path.join(home, name), "w", encoding="utf-8", newline="") as f:
                    f.write(text)
            command[1:] = [os.path.abspath(os.path.join(folder, word)) if before == "-c" else word for before, word in zip(command, command[1:])]
            folder, more = home, [EXPORTS]
        run = _run(command + [name for name, _ in files] + more, folder)
        said = run.stderr.replace(tmp + os.sep, "").strip()
        if run.returncode:
            # one that knows not the words of its command line, or the engine's own descriptions, right by the DGX they are for
            if said.startswith("usage:") or re.match(r"(\S.*[/\\])?dgx_ge_(actor|music|timer)\.tcmd:\d+: ", said):
                said = said.split("\n")[0]
                raise ValueError(f"the scripts in Tcl need DGX 0.13.3 or newer, and {os.environ.get('DGX_TCLC') or dgx_dir()} is older: {said}")
            raise ValueError(_mistake(said, names))
        with open(at("module"), "rb") as f:
            module = f.read()
        with open(at("procs"), encoding="utf-8") as f:
            procs = read_procs(f.read())
        with open(at("used"), encoding="utf-8") as f:
            used = f.read().split("\n")
        with open(at("phrases"), encoding="utf-8", newline="") as f:
            phrases, calls = read_phrases(f.read())
        tables = None
        if lines:
            with open(at("lines"), encoding="utf-8") as f:
                tables = f.read()
    if "objects" in used:
        where = next((f"{name}:{n}" for name, text in texts.items() for n, line in enumerate(text.splitlines(), 1)
                      if re.search(r"^[^#]*[\w}\])]\s+(new|create)\b", line) and "oo::class" not in line), ", ".join(texts))
        raise ValueError(f"{where}: an object made by new: the engine runs classes of actors only, and an actor comes by appear")
    for name, text in texts.items():
        for m in SENT_TO.finditer(text):
            raise ValueError(f"{name}:{text.count(chr(10), 0, m.start(1)) + 1}: send ... -to {m.group(2)}: the name is to be written out there, "
                             f"send hit -to holder: the board has the numbers of the names, and one out of a variable or a command is only a text to it")
    homes = {cls: name for name, text in texts.items() for cls in re.findall(r'^oo::class\s+create\s+["{]?(?:::)?(\w+)', text, flags=re.M)}
    for cls in procs.classes:
        if cls not in homes:
            raise ValueError(f"class {cls}: its line oo::class create {cls} is to begin at the start of a line, in {', '.join(texts)}")
    return Module(module, procs, [u for u in used if u], [w for w in said.splitlines() if ": warning: " in w], texts, homes, tables, phrases, calls)


def _bases_first(files, module):
    """
    The files in an order where the class another is made of comes before it, else as they were: a class takes over the
    methods of its superclass, in their order and before its own, only from one compiled already.
    """
    needs = {name: [] for name, _ in files}
    for cls, of in module.procs.classes.items():
        if of.base in module.homes:
            needs[module.homes[cls]].append(module.homes[of.base])
    paths, order = dict(files), []

    def add(name, above=()):
        if name in order or name in above:
            return
        for base in needs[name]:
            add(base, (*above, name))
        order.append(name)

    for name, _ in files:
        add(name)
    return [(name, paths[name]) for name in order]


# --- a kind of a module ----------------------------------------------------------------------------------------------

def names_of(kind, module, enum):
    """The names the file of a kind gives of an enum (event, game), by their numbers there; else that of its base does."""
    while kind in module.procs.classes:
        names = module.procs.enums.get((module.homes[kind], enum))
        if names is not None:
            return names
        kind = module.procs.classes[kind].base
    return []


def _declarations(kind, module):
    """The declarations of a kind, in order: (word, words, where it is: the file and the line)."""
    file, lines, seen = module.homes[kind], {}, {}
    # the k-th line of the file that begins with the word is the k-th such declaration the compiler lists for the file
    for n, line in enumerate(module.texts[file].splitlines(), 1):
        if not line.lstrip().startswith("#"):
            for word in re.findall(r"(?:^|;)\s*(\w+)\s", line):
                lines.setdefault(word, []).append(n)
    here = [d for d in module.procs.declared if module.homes[d[0]] == file]
    count = Counter(word for _, word, _ in here)
    for cls, word, words in here:
        k = seen[word] = seen.get(word, -1) + 1
        if cls == kind:
            yield word, words, f"{file}:{lines[word][k]}" if len(lines.get(word, ())) == count[word] else file


def scripts_of(kind, module):
    """The scripts of a kind: (name, the number of its method) of those its class exports, but the methods of keys."""
    keys = {int(words[0]) for _, word, words in module.procs.declared if word == "keys"}
    scripts = [(name, proc) for name, proc, exported in module.procs.classes[kind].methods if exported and proc not in keys]
    if not 1 <= len(scripts) <= SCRIPTS_MAX:
        raise ValueError(f"{module.homes[kind]}: {kind} has {len(scripts) or 'no'} scripts: a script is a method the class exports, and a kind "
                         f"has 1..{SCRIPTS_MAX}")
    return scripts


def _goes_to(texts, commands):
    """
    The names of what the scripts of these texts may go on in, in place of the method that runs: the words after goto and
    tailcall, as Tcl lets them be written ({Lab}, "Lab", ::far, on the next line after a backslash), and after the game's
    own commands (.tcmd files) that take a method or a procedure, which may jump there. None when one is known only as the
    script runs. A word too many does no harm, one missed does: such an actor stops with an error.
    """
    own = set()
    for path in commands:
        with open(path, encoding="utf-8") as f:
            own.update(re.findall(r"^\s*command\s+(\w+)\b.*\{\w+\s+(?:method|proc)\b", f.read(), flags=re.M))
    text = re.sub(r"^[ \t]*#.*", "", "\n".join(texts), flags=re.M)
    names, starts = set(), "|".join(sorted({"goto", "tailcall"} | own))
    # a command ends with its line, but for a backslash there, or with a semicolon
    for m in re.finditer(rf"\b(?=({starts})\b((?:[^\\\n;]|\\.)*))", text, flags=re.S):
        words = [w for w in re.split(r'(?:\\\r?\n|[\s{}"\]])+', m.group(2)) if w]
        while words and words[0] in ("goto", "tailcall", "my"):
            words.pop(0)
        if any(re.match(r"[$\[*]|.*\\", w) for w in (words if m.group(1) in own else words[:1])) or not words:
            return None
        names.update(w.lstrip(":") for w in words)
    return names


def cells_of(kinds, dialogs, module, commands=()):
    """
    The most local variables of what an actor is in as time goes by: a script, or what a script goes on in, a label (a
    method a goto leads to) or a procedure a tailcall calls; and of what a dialog is in, any method of it, since an answer
    leads to one. commands: the .tcmd files of the game.
    """
    classes, texts = module.procs.classes, module.texts
    goes = {file: _goes_to([text], commands) for file, text in texts.items()}
    # what a procedure goes to is a method of whatever kind has called it
    shared = {file for file, text in texts.items() if re.search(r"(?m)^\s*(?:::)?(?:proc|namespace)\b", text)}

    def led(files):
        """The names the scripts of these files go to; None: any."""
        names = [goes[file] for file in files]
        return None if None in names else set().union(*names)

    cells = {number: count for _, number, count in module.procs.procs}
    entered = {proc for kind in kinds for _, proc in scripts_of(kind, module)}
    entered |= {proc for dialog in dialogs for _, proc, _ in classes[dialog].methods}
    for kind in kinds:
        files, cls = set(shared), kind
        while cls in classes:  # a goto of its base leads to a method of its own of that name
            files.add(module.homes[cls])
            cls = classes[cls].base
        names = led(files)
        entered |= {proc for name, proc, _ in classes[kind].methods if names is None or name in names}
    names, methods = led(texts), {proc for cls in classes.values() for _, proc, _ in cls.methods}
    entered |= {number for name, number, _ in module.procs.procs if number not in methods and (names is None or name in names)}
    return max(1, *(cells[proc] for proc in entered))


def _take(words, event, tells, talks, points, where):
    """The record of a take rule but for its event: how, the point, the event told the taker, the dialog."""
    usage = f"{where}: should be take {event} pockets ?-draw point? | hand point | search, then ?-event event? ?-talk dialog?"

    def known(word, names, what, most):
        number = names.get(word, int(word) if word.isdigit() else None)
        if number is None or number > most:
            raise ValueError(f"{where}: take {event}: no {what} {word} in the pack")
        return number

    how, rest = words[0] if words else None, words[1:]
    point = tell = 0xFF
    talk = 0xFFFF
    if how not in TAKE or (how == "hand" and (not rest or rest[0].startswith("-"))):
        raise ValueError(usage)
    if how == "hand":
        point, rest = known(rest[0], points, "point of the pictures", 254), rest[1:]
    options = dict(zip(rest[::2], rest[1::2]))
    allowed = {"-event", "-talk"} | ({"-draw"} if how == "pockets" else set())
    if len(rest) != 2 * len(options) or set(options) - allowed:
        raise ValueError(f"{usage}, not {' '.join(words)}")
    if "-draw" in options:
        point = known(options["-draw"], points, "point of the pictures", 254)
    if "-event" in options:
        tell = known(options["-event"], tells, "event", 254)
    if "-talk" in options:
        talk = known(options["-talk"], talks, "dialog", 65534)
    return TAKE[how], point, tell, talk


def kind_blob(kind, module, events, talks, points):
    """
    The blob of a kind, DGAN 14 (include/dgx_ge_anim.h): its class in the module by its name. events: the names of the
    events of the pack, by their numbers; talks, points: names to numbers, of the dialogs and of the points of pictures.
    """
    cls, scripts, named = module.procs.classes[kind], scripts_of(kind, module), names_of(kind, module, "event")
    row = {proc: i for i, (_, proc) in enumerate(scripts)}
    number = {name: i for i, name in enumerate(events)}
    method = {str(proc): name for name, proc, _ in cls.methods}
    groups, cells, rules, keys, takes, sizes = {}, {}, set(), {}, {}, {"pockets": 0, "stack": 1}
    if any(number[e] > 254 for e in named):
        raise ValueError(f"{module.homes[kind]}: event {max(named, key=number.get)}: 255 events of the pack at most")

    def members(word, where):
        """The scripts a word of a declaration names: those of a group, or one, by the numbers of the kind."""
        procs = groups[word] if word in groups else [word]
        for proc in procs:
            if int(proc) not in row:
                raise ValueError(f"{where}: {method[proc]} is a method of rules of keys, and no script")
        return [row[int(proc)] for proc in procs]

    for word, words, where in _declarations(kind, module):
        if word == "group":
            groups[words[0]] = words[1:]
        elif word == "on":
            event, source, target, when = named[int(words[0])], words[1], members(words[2], where)[0], int(words[3])
            for i in members(source, where):
                was = cells.setdefault((event, i), (target, when, where))
                if was[:2] != (target, when):
                    raise ValueError(f"{where}: {scripts[i][0]} on {event} is given otherwise at {was[2]}")
            rules.add((event, source, target, when))
        elif word == "keys":
            for i in (i for w in words[1:] for i in members(w, where)):
                if keys.setdefault(i, int(words[0])) != int(words[0]):
                    raise ValueError(f"{where}: keys: {scripts[i][0]} has the rules of keys {method[str(keys[i])]} already")
        elif word == "take":
            event = named[int(words[0])]
            if event in takes:
                raise ValueError(f"{where}: take {event} is given already")
            takes[event] = (number[event], *_take(words[1:], event, number, talks, points, where))
        elif word in sizes:
            least = 1 if word == "stack" else 0
            if not least <= int(words[0]) <= 255:
                raise ValueError(f"{where}: {word} {words[0]}: {least}..255")
            sizes[word] = int(words[0])

    # the rules by event and then source, a script before a group, and the groups they name, in the order they are given
    used = [g for g in groups if any(source == g for _, source, _, _ in rules)]
    if len(used) > 256:
        raise ValueError(f"{module.homes[kind]}: the rules name more than 256 groups")
    kept = sorted({(number[event], source in groups, used.index(source) if source in groups else row[int(source)], target + 1, when)
                   for event, source, target, when in rules})
    blob = struct.pack("<IHHHHHHBBHHHB3x", MAGIC, VERSION, len(scripts), len(events), len(cls.variables), len(kept), len(used), sizes["pockets"],
                       sizes["stack"], cls.number, len(named), len(takes), 1 if keys else 0)
    blob += b"".join(struct.pack("<H", proc) for _, proc in scripts)
    if keys:
        blob += b"".join(struct.pack("<H", keys[i] + 1 if i in keys else 0) for i in range(len(scripts)))
    blob += b"".join(struct.pack("<i", value) for _, value in cls.variables)
    blob += b"".join(struct.pack("<BBBB", e, s, t, w | (WHEN_GROUP if g else 0)) for e, g, s, t, w in kept)
    for g in used:
        blob += sum(1 << i for i in {row[int(proc)] for proc in groups[g]}).to_bytes((len(scripts) + 7) // 8, "little")
    blob += bytes(number[e] for e in named)
    blob += b"".join(struct.pack("<BBBBH", *take) for take in takes.values())
    return blob + b"".join(name.encode() + b"\0" for name, _ in cls.variables)


# --- the names of the pack -------------------------------------------------------------------------------------------

def series_of(images):
    """
    The series among the pictures of a pack (their names, by their numbers): <name>_<n>, two at least, that lie one after
    another as n grows, up to picture 32767: {name: the first | how many << 16}. A picture of the name itself is that
    name, and no series. Also why the others of one name are none: {name: why}.
    """
    found, names, series, broken = {}, set(images), {}, {}
    for i, name in enumerate(images):
        m = re.fullmatch(r"(.+)_(\d+)", name)
        if m and m.group(1) not in names:
            found.setdefault(m.group(1), []).append((int(m.group(2)), i))
    for name, members in found.items():
        members.sort()
        first, count = members[0][1], len(members)
        if count < 2:
            continue
        if len({n for n, _ in members}) == count and [i for _, i in members] == list(range(first, first + count)) and first + count - 1 <= IMAGE_LAST:
            series[name] = first | count << 16
        else:
            told = [images[i] for _, i in members]
            told = told if count <= 4 else told[:3] + ["..."] + told[-1:]
            broken[name] = f"{', '.join(told)} are no series: one lies in the pack one after another by its numbers, up to picture {IMAGE_LAST}"
    return series, broken


def later_of(doc, folder):
    """What a document adds to its pack after its scripts, by name (Pack.add_kinds): its dialogs, exits, timers, musics."""
    talks, dialogs = [], os.path.join(folder, "dialogs")
    for name in sorted(os.listdir(dialogs)) if os.path.isdir(dialogs) else []:
        if name.endswith(".tcl"):
            talks.append(name[:-4])
    scenes = doc.get("scenes", [])
    return {"talk": talks, "timer": [t["name"] for t in doc.get("timers", [])],
            "exit": [ex["name"] for of in scenes + doc.get("maps", []) for ex in of.get("exits", []) if not ex.get("edge")] if doc.get("graph") else [],
            "music": doc.get("music", []) + [sc["music"] for sc in scenes if isinstance(sc.get("music"), str) and sc["music"] not in ("", "stop")]}


class Scripts:
    """
    The kinds of a pack whose scripts are Tcl and its dialogs in Tcl, all of them one module. They are compiled as they are
    added, for the names of their scripts, params and events and for the strings, which the pack needs at once, and again as
    the pack is written, when the numbers of all it holds are known.
    """

    def __init__(self):
        self.kinds, self.dialogs, self.bases, self.commands = [], [], [], []  # (name, path); (name, path); paths; paths
        self.roles = {}  # of each dialog: the names of its roles but game
        self.strings = {}  # the strings of numbers the dialogs have in the pack (talk_blob)
        self.later = {word: [] for word in LATER}
        self.images = 0  # the pictures the scripts know: those of the pack as the last kinds were added
        self.module = None

    def add(self, kinds, dialogs, bases, commands, later, images):
        for word in later or {}:
            if word not in LATER:
                raise ValueError(f"later {word}: {', '.join(LATER)}")
            self.later[word] += later[word]
        self.kinds += [tuple(k) for k in kinds]
        self.dialogs += [tuple(d) for d in dialogs]
        for had, more in ((self.bases, bases), (self.commands, commands)):
            had += [path for path in more if path not in had]
        self.images = images

    def _names(self, pack, final, later):
        """The names the scripts may write, for compile_kinds; what is to come (later) has the number 0 until it is final."""
        from dgx_ge_pack import name_of

        blobs = {n: i for i, (n, _) in enumerate(pack.blobs)}
        images = [im[0] for im in pack.images[:self.images]]
        series, broken = series_of(images)
        why = {("image", name): text for name, text in broken.items()}
        names = {"image": {**series, **{n: i for i, n in enumerate(images)}, "none": -1}, "mask": pack.script_masks(), "point": pack.script_points(),
                 "kind": {**blobs, "any": -1, "cell": -2},
                 "talk": {n: blobs[name_of(d)] for d, _ in pack.dialogs for n in (d, name_of(d))}, "exit": {},
                 "timer": {n: i for i, n in enumerate(pack.timers)}, "music": {n: i for i, n in enumerate(pack.musics)},
                 "style": {n: i for i, n in enumerate(pack.styles)}, "text_field": {n: i for i, (n, _) in enumerate(pack.fields)},
                 "variable": {n: i for i, (n, _) in enumerate(pack.variables)},
                 "who": {"holder": -1, **{n: i for i, n in enumerate(pack.who)}}}
        for g in pack.graphs:
            for i, name in enumerate(g.exit_names):
                if names["exit"].setdefault(name, i) != i:
                    why["exit", name] = "two graphs of the pack have an exit of that name, of other numbers"
        for word, name in [key for key in why if key[0] == "exit"]:
            del names[word][name]
        for word, given in later.items():
            for name in dict.fromkeys(n for g in given for n in ((g, name_of(g)) if word == "talk" else (g,))):
                if name in names[word] or (word, name) in why:
                    continue
                if word == "talk" and name_of(name) in blobs:
                    names[word][name] = blobs[name_of(name)]  # a blob added in another way than as a dialog
                elif not final:
                    names[word][name] = 0
                else:
                    why[word, name] = PROMISED
        return {**names, "const": pack.constants, "game": [n for n, _ in pack.variables], "why": why}

    def _module(self, pack, names, lines=None):
        """The scripts compiled with these names, each kind and each dialog a class of its file."""
        from dgx_ge_talk import misplaced

        if len(pack.variables) > VARS_MAX:
            raise ValueError(f"{len(pack.variables)} variables of the game: scripts of Tcl know {VARS_MAX} at most")
        classes = self.kinds + self.dialogs
        folder = os.path.commonpath([os.path.dirname(os.path.abspath(path)) for _, path in classes])
        files = [(os.path.relpath(path, folder).replace(os.sep, "/"), path) for path in self.bases + [path for _, path in classes]]
        self._promised(names, files)
        module = compile_kinds(files, names, self.commands, lines)
        ordered = _bases_first(files, module)
        if ordered != files:
            module = compile_kinds(ordered, names, self.commands, lines)
        # an answer leads to any method of its dialog, and C enters only those the class exports
        hidden = {name: [m for m, _, exported in module.procs.classes[name].methods if not exported] for name, _ in self.dialogs
                  if name in module.procs.classes}
        if any(hidden.values()):
            module = compile_kinds(ordered, names, self.commands, lines, {name: of for name, of in hidden.items() if of})
        for i, ((name, _), (file, _)) in enumerate(zip(classes, files[len(self.bases):])):
            if module.homes.get(name) != file:
                what = f"the scripts of the kind {name} are" if i < len(self.kinds) else f"the dialog {name} is"
                raise ValueError(f"{file}: no line oo::class create {name}: {what} the class of that name")
        misplaced([name for name, _ in self.kinds], [name for name, _ in self.dialogs], module)
        return module

    def compile(self, pack, final=False, lines=None):
        """The module, and the blob of every kind and dialog in the pack; final: every name of it has its number now."""
        from dgx_ge_pack import name_of
        from dgx_ge_talk import styles_in, talk_blob

        texts = []
        for path in self.bases + [path for _, path in self.dialogs]:
            with open(path, encoding="utf-8") as f:
                texts.append(f.read())
        pack.styles += [n for n in styles_in(texts) if n not in pack.styles]
        names = self._names(pack, final, self.later)
        module = self._module(pack, names, lines)
        if final and {n: c.methods for n, c in module.procs.classes.items()} != {n: c.methods for n, c in self.module.procs.classes.items()}:
            raise ValueError("the scripts have changed since they were added to the pack")
        for name, _ in self.kinds + self.dialogs:
            pack.events += [e for e in names_of(name, module, "event") if e not in pack.events]
        blobs, talks = [n for n, _ in pack.blobs], self._talks(names, pack)
        for name, _ in self.dialogs:  # first: a page of settings adds the events of the interface
            blob, self.roles[name] = talk_blob(name, module, pack, talks, names["point"], self.strings)
            pack.blobs[blobs.index(name_of(name))] = (name_of(name), blob)
        for kind, _ in self.kinds:
            pack.blobs[blobs.index(kind)] = (kind, kind_blob(kind, module, pack.events, talks, names["point"]))
        self.module = module

    @staticmethod
    def _talks(names, pack):
        """The dialogs take may name: those of the scripts, and any blob."""
        return {**{n: i for i, (n, _) in enumerate(pack.blobs)}, **names["talk"]}

    @staticmethod
    def _promised(names, files):
        """A name that was to come and has not, read as a constant, $NAME: Tcl would take it for a variable of the script."""
        for word, name in [key for key, why in names["why"].items() if why is PROMISED]:
            for file, path in files:
                with open(path, encoding="utf-8") as f:
                    for n, line in enumerate(f, 1):
                        if re.search(rf"^[^#]*\${{?{re.escape(name)}\b", line):
                            raise ValueError(f'{file}:{n}: no {word} "{name}": {PROMISED}')

    def anim(self, kind):
        """The names of a kind: its scripts, its params, its questions to the game."""
        cls = self.module.procs.classes[kind]
        return [n for n, _ in scripts_of(kind, self.module)], [n for n, _ in cls.variables], names_of(kind, self.module, "game")

    def dialog_params(self):
        """How many variables of its own each dialog has: its params, kept as an actor's."""
        return [len(self.module.procs.classes[name].variables) for name, _ in self.dialogs]

    def header(self, prefix):
        """The lines of the header for the build of the game: the cells of a script, the commands the firmware keeps."""
        cells = cells_of([kind for kind, _ in self.kinds], [name for name, _ in self.dialogs], self.module, self.commands)
        commands = sorted(u.split(" ", 1)[1] for u in self.module.used if u.startswith(("command ", "core ")))
        return [f"#define {prefix}_ACTOR_CELLS {cells}", f'#define {prefix}_TCL_COMMANDS "{",".join(commands)}"',
                f"#if DGX_GE_ACTOR_CELLS < {prefix}_ACTOR_CELLS",
                f'#error "the scripts of this pack have {cells} local variables, the build keeps fewer (DGX_GE_ACTOR_CELLS): '
                'dgx_ge_params_of_pack(<this header>) in the game\'s main/CMakeLists.txt"', "#endif", ""]
