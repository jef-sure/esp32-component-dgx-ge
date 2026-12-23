# DGX-GE: путь игры от данных до платы

[English version](workflow-en.md)

Движку всё равно, откуда берутся данные игры. Картинки можно нарисовать в
любом редакторе, скрипты актёров написать руками, уровни сгенерировать
своей программой, а сцены разложить в редакторе. Для движка всё это
становится одним и тем же: пакетом ресурсов, который лежит во flash и
читается на месте, и заголовком C, где у каждой вещи есть номер. Сам я
делаю данные в своём редакторе спрайтов
([dgx-ge-editor](https://github.com/jef-sure/dgx-ge-editor)), но
движок к нему не привязан, и мне было важно, чтобы так и оставалось:
редактор — один из способов, а не обязательный путь.

Этот текст описывает путь игры с точки зрения движка. Есть данные, неважно
чьи; что с ними делать дальше, шаг за шагом, пока игра не пойдёт на плате.
Дверь в движок одна — упаковщик `tools/dgx_ge_pack.py`. К нему ведут три
входа: свой скрипт на Python, документ редактора в формате, который
упаковщик читает, или то и другое вместе. Дальше путь общий: пакет и
заголовок, код игры на C, сборка для платы и для компьютера, проверка, плата.

Как устроен сам движок, рассказано в [обзоре](overview-ru.md), как пишутся
скрипты актёров — в [animation-ru.md](animation-ru.md), сборка и запуск
игры на компьютере — в [host-ru.md](host-ru.md). Самая маленькая целая игра
лежит в [`examples/hello`](../examples/hello/README.md); общее описание
движка — в [README](../README.md). Здесь примеры называются `mygame`: это
выдуманная игра, а не та, что поставляется.

**Содержание**

1. [Картина целиком](#1-картина-целиком)
2. [Данные: три входа в упаковщик](#2-данные-три-входа-в-упаковщик)
3. [Что выходит из упаковщика](#3-что-выходит-из-упаковщика)
4. [Пакет заново сам](#4-пакет-заново-сам)
5. [Сторона C](#5-сторона-c)
6. [Сборка](#6-сборка)
7. [Цикл работы](#7-цикл-работы)
8. [Если что-то пошло не так](#8-если-что-то-пошло-не-так)
9. [Как проверен этот текст](#9-как-проверен-этот-текст)

---

## 1. Картина целиком

Игра на DGX-GE — это данные и немного кода. Данные говорят, что есть в игре
и как оно себя ведёт; код говорит то, чего данные сказать не могут. Главное
правило движка: данных как можно больше, специального кода на C как можно
меньше (обзор, [«Игра — это данные»](overview-ru.md#игра--это-данные)).

Из чего состоят данные и как каждая часть попадает в пакет (`<P>` — приставка
пакета, например `MYGAME`):

| Часть | Что это | Чем кладётся в пакет | Что видит код C |
| --- | --- | --- | --- |
| Картинки | PNG с палитрой, 1, 4 или 8 бит на точку, цвет 0 прозрачен; набор — картинки с общими цветами, своими или готовой палитры (`nes`, `gameboy`, `pico8`, палитра проекта); базовая точка («где ноги»); маски столкновений; точки привязки («где рука»); вырезки | `add_set` (`palette=` — готовая палитра), `add_png` (`add_image` для готовых значений), `add_mask`, `name_mask`, `add_meets`, `add_point`, `add_crop` | `<P>_SET_*`, `<P>_IMG_*`, `<P>_MASK_*`, `<P>_POINT_*` |
| Скрипты актёров | у каждого вида файл `<ВИД>.tcl`: кадры на время, движение, события, параметры, правила переходов ([animation-ru.md](animation-ru.md)); у игр постарше — `<ВИД>.anim`, на прежнем языке ([anim-ru.md](anim-ru.md)) | `add_kinds`; для `.anim` — `add_anim`, `add_anims`; для обоих вместе — `add_both` | `<P>_BLOB_SCRIPTS` — код всех видов на Tcl; `<P>_BLOB_<ВИД>`, `<P>_<ВИД>_SCRIPT_*`, `_EVENT_*`, `_PARAM_*`, `<P>_EVENT_*` |
| Плитки и сцены | наборы плиток с правилами; сцены из слоёв, картинок, персонажей, зон, входов и сеток | `add_tileset`; сцены — из документа редактора (`add_sprites`) | `<P>_<НАБОР>_TILE_*`, `_SLOT_*`, `<P>_SCENE_<СЦЕНА>_*` |
| Граф сцен | какие сцены есть, как из одной попасть в другую, правила карты, связи между клетками | `add_graph` (класс `Graph` из `tools/dgx_ge_graph.py`), `add_links` | `<P>_<ГРАФ>_EXIT_*`, `_ENTRY_*`, `_MAP_*` |
| Диалоги | `.dlg` на языке `tools/dgx_ge_dialog.py`: кто что говорит, ответы, что от них меняется; переводы `.po`; поля ввода | `add_dialog`, `translate`, `add_field` | `<P>_BLOB_<ДИАЛОГ>`, `<P>_<ДИАЛОГ>_ROLE_*`, `<P>_FIELD_*` |
| Стили и шрифты | как выглядит разговор; какие шрифты нужны, запросами к DGX | `add_style`, `add_font` | `<P>_STYLE_*`, `<P>_FONT_*`, `<P>_FONTS(X)` |
| Числа игры | константы игры; переменные игры; имена чисел для скриптов; таймеры; звуки; заставки; погони; толпы | `add_game`, `add_variable`, `add_constants`, `add_timer`, `add_sound`, `add_show`, `add_chase`, `add_crowd` | `<P>_GAME_*`, `<P>_GAME_VAR_*`, `<P>_<ИМЯ>` (имена чисел), `<P>_TIMER_*`, `<P>_SOUND_*`, `<P>_BLOB_*` |
| Музыка | мелодии нотами, текстом на MML (overview-ru.md, 2.16); синтезатор проекта; наборы инструментов | `add_music` (`synth=` — синтезатор одной мелодии), `set_music_synth`, `add_music_set` | `<P>_MUSIC_*` |
| Сырые байты | всё, что игра читает сама: уровень своего формата, таблица | `add_blob` | `<P>_BLOB_*` |

Код игры на C — это то, что остаётся: правила, которых данные не выражают
(куда целится враг, что такое «полная строка»), настройка платы, главный
цикл и ввод — какие кнопки становятся какими событиями.

Путь целиком:

```
 PNG, .tcl, .dlg, .po,                   документ редактора (JSON, "dgx-ge-sprites"),
 числа игры в самом скрипте              PNG, <ВИД>.tcl, dialogs/*.dlg, po/*.po рядом
            │                                          │
            └──────────►  скрипт сборки на Python  ◄───┘
                          (Pack из tools/dgx_ge_pack.py)
                                       │  write, write_fonts, write_letters, write_pot
                                       ▼
   mygame.pack   mygame_pack.h   mygame.fonts   mygame.letters   mygame.pot   (mygame.sounds)
        │              │               │
        ├──────────────┼───────────────┤
        ▼              ▼               ▼
  прошивка (idf.py, плата jef-sure/boards):  компьютер (idf.py --preset host_<плата>):
  dgx_ge_embed_pack, dgx_ge_params_of_pack,  та же сборка ESP-IDF, цель linux,
  dgx_ge_fonts → DGX делает шрифты           → DGX делает те же шрифты
        │                                          │
        ▼                                          ▼
  плата: пакет во flash, читается на месте   окно DGX: дисплей платы, мышь
```

Всё, что на схеме выше пакета, происходит на компьютере и один раз, при
сборке: компиляция скриптов, проверка имён, перевод строк, сжатие звуков,
шрифты. На плату приходит готовое, и там ничего не разбирается и не
копируется.

## 2. Данные: три входа в упаковщик

Упаковщик — это класс `Pack` из `tools/dgx_ge_pack.py`. Он принимает данные
вызовами `add_...`, проверяет всё, что можно проверить до платы, раздаёт
номера и пишет пакет и заголовок. Описание каждого вызова — в его docstring,
там же, в файле; о скриптах актёров рассказано в
[animation-ru.md](animation-ru.md), язык диалогов описан в начале
`tools/dgx_ge_dialog.py`, граф сцен — в начале `tools/dgx_ge_graph.py`.

Нужны Python 3 и Pillow (`python3-pil` или `pip install Pillow`): Pillow
читает PNG. Для скриптов на Tcl нужен ещё компилятор C на компьютере (`cc`):
им упаковщик один раз собирает компилятор Tcl из DGX. Упаковщик лежит в
движке; из реестра ESP-IDF он приходит в
`managed_components/jef-sure__dgx-ge/tools/`.

### 2.1. Свой скрипт на Python

Самый прямой вход: скрипт игры сам находит свои файлы и вызывает упаковщик.
Вот такой скрипт для `mygame`, с диалогом, шрифтом и звуком:

```python
# tools/make_pack.py: python3 tools/make_pack.py [<движок>]
import math, os, sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
engine = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "managed_components", "jef-sure__dgx-ge")
sys.path.insert(0, os.path.join(engine, "tools"))
from dgx_ge_pack import Pack


def path(*parts):
    return os.path.join(ROOT, *parts)


pack = Pack("MYGAME")

# герой: цвета набора (значения 1, 2, 3 его картинок; цвета PNG находятся среди них по RGB)
# и картинки с базовой точкой у ног
hero = pack.add_set("HERO", [(230, 80, 60), (40, 30, 30), (250, 210, 160)])
for name in ("HERO_STAND", "HERO_STEP"):
    pack.add_png(name, hero, path("art", name.lower() + ".png"), origin=(5, 9))
ground = pack.add_set("GROUND", [(60, 140, 60), (110, 200, 90)])
pack.add_png("GROUND", ground, path("art", "ground.png"), origin="top-left")
pack.add_set("UI", [(150, 205, 250), (20, 40, 80)])            # небо и чернила: цвета без картинок

pack.add_constants(STEP=2, STRIDE=1)                           # имена чисел для скриптов; в C они MYGAME_STEP и MYGAME_STRIDE
pack.add_kinds([("HERO", path("scripts", "HERO.tcl"))])        # виды на Tcl: имя и файл

pack.add_game(walk_ms=3000)                                    # число игры, C читает его по имени

rate = 22050                                                   # звук: отсчёты из скрипта или WAV
tick = [int(8000 * math.sin(2 * math.pi * 900 * t / rate) * (1 - t / 600)) for t in range(600)]
pack.add_sound("STEP", samples=tick, rate=rate)

pack.add_font("text", points=10)                               # шрифт — запрос к DGX
pack.add_style("talk", place=(4, 4, -8, 30), font="text", appear="letters", letter_ms=20)
lang = os.environ.get("MYGAME_LANG")
if lang:
    pack.translate(path("po", lang + ".po"))                   # язык пакета, до диалогов
with open(path("dialogs", "hello.dlg"), encoding="utf-8") as f:
    pack.add_dialog(f.read(), path=path("dialogs", "hello.dlg"))

out = path("main", "assets")
os.makedirs(out, exist_ok=True)
size = pack.write(os.path.join(out, "mygame.pack"), os.path.join(out, "mygame_pack.h"))
print(f"mygame.pack: {size} bytes")
pack.write_letters(os.path.join(out, "mygame.letters"))
pack.write_fonts(os.path.join(out, "mygame.fonts"), os.path.join(out, "mygame.letters"))
pack.write_pot(os.path.join(out, "mygame.pot"))
```

Скрипт принимает путь к движку первым аргументом. Так его одинаково зовут
обе сборки (раздел 4), каждая со своим знанием о том, где движок.

Скрипты героя компилирует компилятор из DGX, поэтому упаковщику надо знать,
где лежит DGX. Сборка ESP-IDF говорит ему это сама. Запущенный вручную, он
найдёт DGX рядом с движком (в `managed_components/` они лежат вместе), а
иначе каталог называют ему так: `DGX_DIR=<dgx> python3 tools/make_pack.py`.
Сам компилятор собирается один раз, в `~/.cache/dgx-ge/`.

Отсчёты звуков и мелодии готовят инструменты
[fm-synthesizer](https://github.com/jef-sure/esp32-component-fm-synthesizer),
компонента, который их и играет. Находит его упаковщик похоже: сборка ESP-IDF
передаёт в `FM_SYNTHESIZER_DIR` ту копию, с которой собирается прошивка, а
запущенный вручную он ищет его в `components/` проекта, рядом с движком, в
`managed_components/` и в клоне `esp32-component-fm-synthesizer` рядом с клоном
движка. Другой каталог называют сами: `FM_SYNTHESIZER_DIR=<fm-synthesizer>
python3 tools/make_pack.py`. Пакету, где нет ни отсчётов, ни нот, он не нужен.

Скрипты героя, `scripts/HERO.tcl`: он стоит, а когда игра говорит `go`,
шагает, и каждый шаг — это звук и сигнал игре:

<!-- file HERO.tcl -->
```tcl
# Герой: стоит, а когда скажут, шагает и о каждом шаге говорит игре.
enum event go halt

oo::class create HERO {
    variable strides
    constructor {} {set strides 0}

    method stand {} {
        frame HERO_STAND 500
    }

    method walk {} {
        frame HERO_STEP 120
        dx $STEP
        frame HERO_STAND 120
        dx $STEP
        incr strides
        signal $STRIDE           ;# сделан шаг
        sound 0                  ;# первый звук пакета, STEP
        branch
    }
}

on go stand walk now
on halt walk stand branch
```

И диалог, `dialogs/hello.dlg`:

```
dialog hello
roles hero HERO "Hero"
style talk
    say hero "Hello! I am going for a walk."
    end
```

Картинки — обычные PNG с палитрой из любого редактора; цвет 0 палитры
прозрачен.

Набор может вместо своих цветов взять готовую палитру:
`pack.add_set("SHIP", palette="nes")`. Имя — палитра проекта (`palettes`
документа, они идут первыми) или палитра движка из `tools/palettes/`: `nes`,
`gameboy`, `pico8`; можно дать и сами цвета списком. Тогда `add_png`
приводит каждый цвет картинки к ближайшему цвету палитры (CIE76, расстояние в
CIELAB), а в набор идут только взятые цвета палитры, в её порядке: набор
перенумеровывает свои картинки, когда приходит новый цвет, и номера его
цветов окончательны, когда все его картинки добавлены. Значения, данные как
есть (`add_image`, `add_png` с `by_index=True`), в таком наборе — номера
цветов палитры, 1 — первый. `write` один раз на набор говорит, сколько
цветов картинок не из палитры, и самый далёкий из них.

**Порядок вызовов важен.** Упаковщик проверяет ссылки сразу, поэтому то, на
что ссылаются, добавляется раньше:

| Вызов | Что должно быть добавлено до него |
| --- | --- |
| `add_png`, `add_image` | набор (`add_set`) |
| `add_kinds(kinds, bases, commands, later)` | картинки, которые называют скрипты; точки (`add_point`); имена масок (`name_mask`); имена чисел (`add_constants`); переменные игры (`add_variable`). Виды одного вызова знают друг друга, в каком бы порядке ни стояли |
| `add_anim` | то же самое и виды, которые он называет (`appear`, `shoot`, `draw`, `sense`). Виды, которые знают друг друга (волк и овцы), добавляются вместе: `add_anims`, а виды на обоих языках — `add_both(anims, kinds, …)` |
| `add_tileset` с `life` | вид, который живёт в клетке |
| `add_dialog` | виды, которые играют роли; перевод (`translate`); поля (`add_field`); картинки портретов |
| `add_show`, `add_crowd`, `add_chase` | их виды |
| `add_style` с рамкой из картинки | сама картинка |
| `add_graph` | блобы данных его карт |

Что ещё принимает `add_kinds`: `bases` — файлы с общими классами, теми, что
стоят в `superclass`; `commands` — файлы `.tcmd` с описанием собственных
команд игры («Скрипты», раздел 5); `later` — имена, которые скрипты уже
называют, а в пакет они попадут позже, `{"talk": ["HELLO"], "timer": […],
"exit": […], "music": […]}`. Обещанное в `later` надо добавить до `write`.

В `.anim` таймер можно прочитать (`timer(clock)`) раньше, чем он описан
`add_timer`, и без такого обещания, но описан он должен быть тоже до `write`.

`write` пишет пакет и заголовок вместе и только целиком: если один из
файлов записать нельзя, оба старых остаются как были. Шрифты, буквы и шаблон
перевода пишутся отдельными вызовами (раздел 3), потому что нужны не каждой
игре. Предупреждения (цвет картинки, которого нет в наборе, взят ближайший)
упаковщик печатает в `stderr` и держит в `pack.warnings`.

### 2.2. Документ редактора: `add_sprites`

Второй вход — один вызов (так собран `examples/hello`: его `game_data/` —
каталог, который ведёт редактор, его `tools/pack.py` — весь упаковщик):

```python
pack = Pack("MYGAME")
pack.add_sprites("game_data/mygame.json")
pack.write("main/assets/mygame.pack", "main/assets/mygame_pack.h")
```

`add_sprites` читает документ формата `dgx-ge-sprites`: JSON, который пишет
мой редактор спрайтов. Но формат не принадлежит редактору. Его может
написать любой другой редактор, генератор уровней или скрипт, переводящий
данные из чужого формата, — упаковщик проверит его так же, как всё
остальное. Документ сам по себе — это разметка: картинки в нём не лежат, а
называются по именам файлов.

В общих чертах (полностью — в docstring `Pack.add_sprites` и в функциях,
которые он зовёт: `_add_layout`, `_links_of`, `_add_graph_of`, `_add_game_of`,
`add_tileset`, `add_style`; они описывают сам формат `dgx-ge-sprites`, поле
за полем, как его читает упаковщик):

| Поле | Что это | Что делает упаковщик |
| --- | --- | --- |
| `format`, `formatVersion` | `"dgx-ge-sprites"` и `1` | другой формат или версия новее — отказ |
| `masks` | `[{index, name}]`: какие маски есть | `name_mask`: `<P>_MASK_<NAME>` |
| `meets` | текст: какие маски встречаются | `add_meets` |
| `constants` | `{NAME: число}`: имена чисел для скриптов и условий диалогов | `add_constants`: в заголовке `<P>_<NAME>` с числом |
| `variables` | `[{name, value}]`: переменные игры, номера — по порядку | `add_variable` для каждой, до диалогов и скриптов документа: в скриптах `$::game(<имя>)`, в диалогах `game_var.<имя>`, в заголовке `<P>_GAME_VAR_<ИМЯ>` |
| `sets` | наборы кадров: `{name, defaultMask, palette, frames: [{image, width, height, origin: {x, y}, masks, points, packName}]}` | набор цветов из палитр его PNG; с `palette` (`"nes"`, `"gameboy"`, `"pico8"` или имя одной из `palettes` документа) — набор готовой палитры: каждый цвет кадров приводится к ближайшему её цвету, значения кадров совпадать не обязаны, в наборе — взятые цвета палитры в её порядке; каждый кадр — картинка `<НАБОР>_<ФАЙЛ>` (или `packName`) с базовой точкой, масками (строки битов в шестнадцатеричных цифрах), точками; кадр без масок в наборе с `defaultMask` получает маску этого номера из своих непрозрачных точек |
| `palettes` | наборы цветов без картинок | `add_set`; `palette` набора может назвать такую |
| `tilesets` | `{name, cellWidth, cellHeight, tiles: [{name, kind, solid, pieces, ...}]}` | `add_tileset`; имена слоёв кусков становятся слотами |
| `styles` | стили разговоров | `add_style` |
| `screen` | `{width, height}`: экран игры | `<P>_SCREEN_WIDTH`, `_HEIGHT` |
| `scenes` | сцены: бумага (`background`, `"#rrggbb"`; без него бумаги у сцены нет), музыка (`music` — имя мелодии или `"stop"` — тишина; без него играющая продолжается; `musicFade` — мс затухания, без него 500), слои с объектами `picture`, `actor` (у каждого `flip` и `rotation`), `zone`, `entry`; сетки плиток; выходы; связи | блоб `SCENE_<ИМЯ>` (формат — в `include/dgx_ge_layout.h`) и имена его объектов в заголовке |
| `graph`, `maps` | граф сцен и его карты | `Graph` и `add_graph`; связи карты — `add_links` |
| `game`, `timers`, `sounds`, `crops`, `shows`, `chases` | игра целиком | `add_game`, `add_timer`, `add_sound` (имя; отсчёты — из `sounds/<имя>.wav` рядом с документом, если такой файл есть), `add_crop`, `add_show`, `add_chase` |
| `music` | имена мелодий | `add_music` с текстом из `music/<имя>.mml` рядом с документом; нет такого файла — только имя. `#set <имя>` мелодии берёт набор `music/sets/<имя>.mml` рядом с документом или готовый набор fm-synthesizer |
| `synth` | синтезатор музыки проекта: `"fm"` (без указания), `"chip"` или `"nes"` | `set_music_synth`; мелодия может назвать свой (`#synth`) |

Как лежат картинки и актёры: у `picture` и `actor` сцены и у картинок и
актёров представления (`shows`) `"flip": true` — отражение (актёр смотрит
влево), `"rotation"` — затем поворот по часовой, 0, 90, 180 или 270 градусов
(любое целое кратное 90, −90 — это 270; без него 0). Другой поворот
упаковщик отвергает. Группа толпы (`add_crowd`) тоже берёт `"rotation"` или
`"any"` — одно из четырёх по костям толпы.

Рядом с документом упаковщик ищет файлы, которых в JSON нет:

- картинки кадров — в `<набор>/<файл>.png` или прямо рядом;
- скрипты набора — `<набор>.tcl` рядом с JSON или, на прежнем языке,
  `<набор>.anim`; набор, у которого есть оба, упаковщик не примет. Все они
  собираются вместе и знают друг друга, на каком бы языке ни были;
- общие классы (`superclass`) — `scripts/*.tcl`;
- правила карты, которые она называет, — `<правила>.anim`: они пока только
  на прежнем языке. Это не вид, а правила графа;
- диалоги — `dialogs/*.dlg`;
- ноты мелодий, которые документ называет в `music`, — `music/<имя>.mml`,
  а наборы инструментов, которые мелодии берут (`#set <имя>`), —
  `music/sets/<имя>.mml`;
- перевод — `po/<язык>.po`, если до вызова сказать язык:
  `pack.language = "ru"`;
- отсчёты звуков — `sounds/<имя>.wav` для каждого звука, который документ
  называет.

Небольшой документ — один набор, плитки, одна сцена:

```json
{
  "format": "dgx-ge-sprites", "formatVersion": 1, "name": "mygame",
  "masks": [{"index": 1, "name": "body", "color": "#e04040"}],
  "constants": {"STEP": 2, "STRIDE": 1},
  "sets": [
    {"name": "HERO", "defaultMask": 1, "frames": [
      {"image": "stand.png", "width": 10, "height": 10, "origin": {"x": 5, "y": 9}},
      {"image": "step.png", "width": 10, "height": 10, "origin": {"x": 5, "y": 9}}]},
    {"name": "WALL", "defaultMask": null, "frames": [
      {"image": "brick.png", "width": 8, "height": 8, "origin": {"x": 0, "y": 7}}]}],
  "tilesets": [{"name": "bricks", "cellWidth": 8, "cellHeight": 8, "tiles": [
    {"name": "brick", "kind": 1, "solid": {"top": true},
     "pieces": [{"set": "WALL", "image": "brick.png", "layer": "back"}]}]}],
  "screen": {"width": 160, "height": 100},
  "scenes": [{"name": "field", "width": 160, "height": 100,
    "layers": [
      {"name": "back", "factor": 256, "order": "added", "objects": [
        {"type": "zone", "name": "exit", "kind": "exit", "x": 140, "y": 60, "width": 20, "height": 28},
        {"type": "entry", "name": "start", "x": 20, "y": 87}]},
      {"name": "actors", "factor": 256, "order": "added", "objects": [
        {"type": "actor", "name": "hero", "set": "HERO", "script": "stand", "x": 20, "y": 87}]}],
    "grids": [{"name": "floor", "tileset": "bricks", "x": 0, "y": 88, "cols": 20, "rows": 2,
               "cells": [[1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1],
                         [1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1]]}]}],
  "game": [{"name": "start_ms", "value": 500}]
}
```

Рядом лежат `HERO/stand.png`, `HERO/step.png`, `WALL/brick.png` и
`HERO.tcl` из раздела 2.1: его кадры называются `HERO_STAND` и `HERO_STEP`, а
длина шага и сигнал — именами из `constants` (`dx $STEP`, `signal $STRIDE`).
Из этого получается заголовок с
`MYGAME_SCENE_FIELD_ACTOR_HERO`, `MYGAME_SCENE_FIELD_ZONE_EXIT`,
`MYGAME_SCENE_FIELD_GRID_FLOOR`, `MYGAME_BRICKS_TILE_BRICK`,
`MYGAME_GAME_START_MS`, `MYGAME_STRIDE` и всем остальным.

Документ, который не написан редактором, лучше всего сверять с тестами
упаковщика в репозитории движка: `test/host/test_sprites.py` пишет
документ с наборами, масками, точками, плитками, стилями, диалогом и
переводом, а `test/host/test_scenes.py` — со сценами, связями, графом и
игрой целиком; оба проверяют, что из этого получилось, байт за байтом.
Полное описание формата лежит рядом с редактором,
[sprite-format-ru.md](https://github.com/jef-sure/dgx-ge-editor/blob/main/sprite-format-ru.md); движок же
руководствуется самим упаковщиком: он читает только известные ему поля,
остальные он не замечает.

### 2.3. Документ и скрипт вместе

Третий вход — скрипт, который читает документ и добавляет то, чего в
документе нет: звуки, которых документ не называет или которым нужны свои
параметры, байты своего формата, цвета без картинок, второй язык. После `add_sprites` пакет — это тот же `Pack`, и можно
продолжать обычными вызовами:

```python
pack = Pack("MYGAME")
pack.add_sprites(os.path.join(ROOT, "game_data", "mygame.json"))
# чего в документе нет: звук, который он не называет, цвет неба, свои байты
pack.add_sound("wind", wav=os.path.join(ROOT, "sounds", "wind.wav"), loop=True)
pack.add_set("SKY", [(150, 205, 250)])
pack.add_blob("LEVELS", open(os.path.join(ROOT, "levels.bin"), "rb").read())
pack.write(...)
```

Со звуками так. Документ называет звуки только по именам
(`"sounds": ["step"]`), и номер звука — его место в списке. Отсчёты звук
берёт из файла `sounds/<имя>.wav` рядом с документом, если такой файл есть:
`add_sprites` читает его так же, как `add_sound(имя, wav=…)` без других
параметров, — моно, IMA ADPCM, один раз, с громкостью записи. Звук без
файла остаётся только именем и ничего не играет, пока скрипт не даст ему
отсчёты тем же `add_sound` с тем же именем; номер при этом остаётся тем, что
дал документ: скрипты актёров называют звук именно номером (`sound 0`).
Звуку, чей файл уже взят из `sounds/`, скрипт отсчёты не даёт — это отказ
(`sound STEP: its samples are taken from …/sounds/STEP.wav beside the document
already`): у одного звука было бы два источника, и неясно, какой из них
звучит. Звук, который должен идти по кругу или звучать тише, держит свой
файл в другом месте, и скрипт даёт его с этими параметрами. Звук, которого
документ не называл, получает следующий номер. Отсчёты одному звуку даются
один раз; второй раз — отказ, `sound STEP twice`.

### 2.4. Почему не писать пакет самому

Пакет — обычный двоичный файл, и написать его можно и без упаковщика:
каждый его формат версионирован и описан в заголовках движка (пакет — в
`include/dgx_ge_pack.h`, сцена — в `include/dgx_ge_layout.h` и так далее),
на плате пакет открывается проверкой магии, версии и размеров. Но тогда
теряется всё, ради чего упаковщик существует: проверка имён и ссылок, цветов
наборов, скриптов и диалогов, правил переходов, графа и связей;
перевод строк; номера в заголовке, который сходится с пакетом; отпечаток
пакета, по которому сохранения узнают свои данные. Ошибку, которую упаковщик
назвал бы файлом и строкой, на плате пришлось бы искать по поведению.

Поэтому я советую упаковщик как единственную дверь. Своя программа на
другом языке может писать документ `dgx-ge-sprites` (вход 2.2) или вызывать
упаковщик как скрипт (вход 2.1) — и то и другое дешевле, чем повторять его
проверки.

### 2.5. Что упаковщик не пропустит

Упаковщик останавливается на первой ошибке и называет файл, строку и имя.
Диалог или скрипт на `.anim`, переданные с `path=`, он называет файлом; без
него — именем. Примеры настоящих отказов:

| Что не так | Что он говорит |
| --- | --- |
| опечатка в имени картинки в скрипте | `ValueError: HERO.tcl:13: bad image "HERO_STPE": must be HERO_STAND, HERO_STEP, GROUND, or none` |
| два ответа на одно событие в одном скрипте | `ValueError: HERO.tcl:26: walk on halt is given otherwise at HERO.tcl:25` |
| у кадра документа нет PNG | `ValueError: .../mygame.json: no picture jump.png of set HERO` |
| персонаж сцены начинает со скрипта, которого у вида нет | `ValueError: .../mygame.json: scene field: actor hero: no script run in HERO` |
| реплика роли, которой нет в диалоге | `DialogError: dialogs/hi.dlg: line 3: no role 'guard'` |
| перевод показывает число, которого в строке нет | `DialogError: dialogs/hello.dlg: hello: 'Привет, {hero}!' shows {hero}, a number the line 'Hello! I am going for a walk.' has not` |
| приставка не заглавными | `ValueError: the prefix of a pack 'mygame': capitals, digits and _, from a capital (MYGAME: MYGAME_SET_HERO)` |
| блоб с именем того, что упаковщик пишет сам | `ValueError: a blob named GAME: the packer's own blob GAME has that name (an animation, a dialog, a blob)` |
| PNG не с палитрой | `ValueError: .../rgb.png: not a picture of a palette (RGB)` |
| отсчёты одному звуку дважды | `ValueError: sound STEP twice` |
| скрипт даёт отсчёты звуку, чей файл `add_sprites` уже взяла из `sounds/` | `ValueError: sound STEP: its samples are taken from …/sounds/STEP.wav beside the document already (add_sprites); …` |
| имя числа выходит в заголовке именем другого | `ValueError: constant SET_COUNT: its name in the header, MYGAME_SET_COUNT, is another thing's: '#define MYGAME_SET_COUNT 3'; give the constant another name` |
| переменная названа как константа | `ValueError: variable board_pad: BOARD_PAD is a constant (add_constants): give the variable another name` |
| скрипт меняет переменную, которой пакет не объявил | `ValueError: HERO.tcl:18: bad field "lives" of game: must be score` |
| то же, а в пакете переменных нет вовсе | `ValueError: HERO.tcl:18: bad field "lives" of game: the pack declares no variables of the game: add_variable("lives", <its first value>), or "variables" of a document, before the scripts that name it` |

Одна ошибка в скриптах всё же проходит: опечатка в `$имя` находится, только
когда скрипт до неё дойдёт. Тогда строку назовёт лог игры
([animation-ru.md, 16](animation-ru.md#16-если-что-то-не-так)).

Цвет картинки, которого нет в её наборе, — не ошибка, а предупреждение: он
заменяется ближайшим, и упаковщик это говорит
(`.../red.png: color 1 (255, 0, 0) is not in set A, taken as (250, 0, 0)`).
Так же и набор готовой палитры: цвета его картинок не из палитры приводятся
к ближайшим, а упаковщик один раз на набор говорит, сколько их и какой
самый далёкий (`set SHIP: 3 colors of its pictures not in palette nes, each
taken as the nearest; the farthest (200, 0, 0) of …/one.png as (163, 24, 0),
distance 16.7 (CIE76)`).
Два имени, которые в заголовке выходят одинаковыми (`stand-1` и `stand_1`),
— тоже отказ: иначе один макрос назвал бы две вещи.

Строгость здесь на пользу: каждый такой отказ на плате был бы невидимой
ошибкой — актёр, который стоит, диалог без реплики, номер чужой картинки.

## 3. Что выходит из упаковщика

| Файл | Чем пишется | Что это | Кто его берёт |
| --- | --- | --- | --- |
| `mygame.pack` | `write` | все данные игры в одном файле, вместе со скриптами | прошивка и компьютер (`dgx_ge_embed_pack`) или свой раздел flash (раздел 6.4) |
| `mygame_pack.h` | `write` | номера всего по именам | код C; сборка — число параметров актёра |
| `mygame.fonts` | `write_fonts` | запросы шрифтов DGX | `dgx_ge_fonts` |
| `mygame.letters` | `write_letters` | буквы, которые пакет может напечатать | запросы шрифтов ссылаются на него |
| `mygame.typed` | `write_fonts` | что можно набрать в полях игры | шрифт с `typed=True` |
| `mygame.pot` | `write_pot` | шаблон перевода: все строки диалогов в их контекстах | переводчик |
| `mygame.sounds` | `write(..., sounds_path=)` | отсчёты звуков отдельно от пакета | игра, если встраивает их сама |
| `mygame.lines` | `write(..., lines_path=)` | таблицы строк скриптов отдельно от пакета | вы, чтобы найти строку ошибки ([animation-ru.md, 16](animation-ru.md#16-если-что-то-не-так)) |

**Пакет.** Заголовок в 56 байт (магия `DGPK`, версия, размер, таблицы, два
отпечатка), затем таблицы наборов, картинок, блобов, масок и точек и данные,
каждое с границы в 4 байта. Картинки лежат распакованными, 1, 4 или 8 бит на
точку, строка с нового байта: так их можно рисовать прямо из flash. Поэтому
пакет не копируется в RAM: `dgx_ge_pack_open` только проверяет его и
запоминает, где таблицы, а `dgx_ge_pack_image` и `dgx_ge_pack_blob` отдают
указатели внутрь; скрипты тоже выполняются там, где лежат
([2.2](overview-ru.md#22-пакет-ресурсов)). На ESP32 встроенный файл идёт в
раздел данных flash, и RAM он не занимает вовсе.

**Отпечатки.** Упаковщик записывает в пакет два числа.

- `dgx_ge_pack_id` — отпечаток содержимого, CRC-32 (какие байты в него входят,
  сказано в `include/dgx_ge_pack.h`). Его помнит сохранение, и после прошивки с
  другими данными, будь то картинка или скрипт, старый сейв не откроется: его
  номера могут теперь значить другое
  (обзор, [2.15](overview-ru.md#215-сохранение-игры)). Те же данные,
  упакованные заново, даже более новым упаковщиком, дают то же число, если
  содержимое вышло тем же.
- `dgx_ge_pack_names` — отпечаток имён и номеров заголовка, в самом заголовке
  он `<P>_PACK_NAMES`. Перерисованная картинка его не меняет, а новая картинка,
  новый скрипт или другой номер меняет. По нему видно, от одной ли сборки пакет
  и программа. Это важно, когда их прошивают по отдельности (раздел 6.4).

**Заголовок.** Код игры обращается к данным только по его именам, и любое
переименование в данных — ошибка компиляции, а не тихий промах на плате.
Вот его начало и середина для `mygame` из раздела 2.1:

```c
/* Made by dgx_ge_pack.py: the numbers of mygame.pack. Do not edit. */
#pragma once
#define MYGAME_PACK_NAMES 0x4b0be1bfu

#define MYGAME_SET_HERO 0
#define MYGAME_SET_GROUND 1
#define MYGAME_SET_UI 2
#define MYGAME_SET_COUNT 3
#define MYGAME_SET_COLOR_COUNT 22

#define MYGAME_IMG_HERO_STAND 0
#define MYGAME_IMG_HERO_STEP 1
#define MYGAME_IMG_GROUND 2
#define MYGAME_IMG_COUNT 3

#define MYGAME_BLOB_HERO 0
#define MYGAME_BLOB_HELLO 1
#define MYGAME_BLOB_STRINGS 2
#define MYGAME_BLOB_GAME 3
#define MYGAME_BLOB_STYLES 4
#define MYGAME_BLOB_SOUNDS 5
#define MYGAME_BLOB_SCRIPTS 6
#define MYGAME_BLOB_COUNT 7

#define MYGAME_GAME_WALK_MS 0

#define MYGAME_STEP 2
#define MYGAME_STRIDE 1
...
#define MYGAME_ANIM_PARAMS 2
#include "dgx_ge_anim.h"
#if DGX_GE_ANIM_PARAMS < MYGAME_ANIM_PARAMS
#error "the actors of this pack keep 2 params, the build fewer (DGX_GE_ANIM_PARAMS): dgx_ge_params_of_pack(<this header>) in the game's main/CMakeLists.txt"
#endif

#define MYGAME_ACTOR_CELLS 1
#define MYGAME_TCL_COMMANDS "branch,dx,frame,signal,sound"
#if !DGX_GE_TCL
#error "the scripts of this pack are in Tcl, the build runs none: CONFIG_DGX_GE_TCL=y"
...
#endif

#define MYGAME_HERO_SCRIPT_STAND 0
#define MYGAME_HERO_SCRIPT_WALK 1
#define MYGAME_HERO_EVENT_GO 0
#define MYGAME_HERO_EVENT_HALT 1
#define MYGAME_HERO_PARAM_STRIDES 0

#define MYGAME_STYLE_TALK 0
#define MYGAME_FONT_TEXT 0
#define MYGAME_FONTS(X) X(TEXT, text)
#define MYGAME_FONT_COUNT 1
```

Имена получаются из имён данных: буквы и цифры остаются, всё прочее
становится `_`, буквы — заглавными. Виды имён:

| Имена | Что это |
| --- | --- |
| `<P>_SET_*`, `<P>_IMG_*`, `<P>_BLOB_*` и их `_COUNT` | наборы цветов, картинки, блобы (виды, диалоги, сцены, плитки, графы, свои байты и то, что упаковщик пишет сам: `STRINGS`, `GAME`, `TIMERS`, `STYLES`, `CHASE`, `SOUNDS`, `VARIABLES`, `SCRIPTS`) |
| `<P>_PACK_NAMES` | отпечаток имён (выше) |
| `<P>_SET_COLOR_COUNT` | сколько байт нужно под таблицы всех наборов (`dgx_ge_frame_pack_colors`): все их цвета вместе и место под одну целую таблицу, которую читает рисование: 15, а с картинкой в 8 бит в пакете 255 |
| `<P>_<ВИД>_SCRIPT_*`, `_EVENT_*`, `_PARAM_*`, `_GAME_*` | скрипты, события, параметры вида и вопросы его скриптов к игре (`[game <имя>]`) |
| `<P>_EVENT_*` | события пакета: одно имя — один номер для всех видов |
| `<P>_ANIM_PARAMS` | сколько параметров должен хранить каждый актёр (ниже) |
| `<P>_ACTOR_CELLS`, `<P>_TCL_COMMANDS` | сколько локальных переменных хранит скрипт на Tcl и какие команды вызывают скрипты (ниже) |
| `<P>_<НАБОР>_TILE_*`, `_SLOT_*` | плитки набора (с 1; 0 — пусто) и его слоты |
| `<P>_SCENE_<СЦЕНА>_LAYER_*`, `_PICTURE_*`, `_ACTOR_*`, `_ZONE_*`, `_ENTRY_*`, `_GRID_*` | объекты сцены документа |
| `<P>_ZONE_*`, `<P>_SCREEN_WIDTH`, `_HEIGHT` | слова видов зон; экран игры из документа |
| `<P>_<ГРАФ>_EXIT_*`, `_ENTRY_*`, `_MAP_*` | выходы, входы и карты графа |
| `<P>_GAME_*` | места констант игры в блобе `GAME` |
| `<P>_GAME_VAR_*`, `<P>_GAME_VAR_COUNT` | номера переменных игры в её хранилище (`dgx_ge_vars_t`), сколько их |
| `<P>_<ИМЯ>` | имена чисел, которые пишут скрипты (`add_constants`, `constants` документа), с самим числом |
| `<P>_MASK_*`, `<P>_POINT_*` | маски и точки привязки |
| `<P>_SOUND_*`, `<P>_TIMER_*` | звуки и таймеры по номерам |
| `<P>_STYLE_*`, `<P>_FONT_*`, `<P>_FONTS(X)`, `<P>_FONT_COUNT` | стили, шрифты игры и их таблица по именам |
| `<P>_FIELD_*`, `<P>_<ДИАЛОГ>_ROLE_*` | поля ввода и роли диалогов |

**Параметры актёра.** Каждый актёр хранит у себя числа — параметры — в
массиве, размер которого задаётся при сборке движка
(`DGX_GE_ANIM_PARAMS`, по умолчанию 4). Пакет знает, сколько их нужно
самому жадному из его видов, и пишет это в `<P>_ANIM_PARAMS` (не меньше
двух: жизни клеток держат в первых двух модификатор и плитку). Сборка
должна передать это число всей прошивке — и движку, и игре, иначе у них
будут разные `dgx_ge_actor_t`. Это делает `dgx_ge_params_of_pack`, для
платы и для компьютера одинаково (раздел 4). Если
это забыто, а виду нужно больше параметров, чем движок хранит по умолчанию,
компиляцию останавливает `#error` из самого заголовка. Вид, которому
нужно больше параметров, чем хранит сборка, на плате просто не откроется.

О скриптах на Tcl заголовок говорит ещё две вещи, и передаёт их сборке тот же
вызов. `<P>_ACTOR_CELLS` — сколько локальных переменных хранит скрипт, по 5 байт
каждая, в каждом актёре. `<P>_TCL_COMMANDS` — какие команды скрипты вызывают:
только они и попадут в прошивку.

**Шрифты, буквы, шаблон перевода.** Шрифты игра носит в прошивке, но не
готовит их сама и не хранит в исходниках: она говорит, какой шрифт нужен
(`add_font("text", points=10)` — «10 точек кадра»), а DGX делает его при
сборке, для дисплея и масштаба платы, только с теми буквами, которые пакет
может напечатать
([2.12](overview-ru.md#212-текст-надписи-диалоги-шрифты)). Для `mygame`:

```
$ cat main/assets/mygame.fonts
# The fonts of the game, as requests of DGX's fonts: made by dgx_ge_pack.py (Pack.add_font), not to be edited.
need text
size 10pt
text mygame.letters
$ cat main/assets/mygame.letters
 !.HIaefgiklmnorw
$ cat main/assets/mygame.pot
msgid ""
msgstr ""
"Content-Type: text/plain; charset=UTF-8\n"

msgctxt "hello"
msgid "Hero"
msgstr ""

msgctxt "hello"
msgid "Hello! I am going for a walk."
msgstr ""
```

**Звуки отдельно.** `write(pack, header, sounds_path=...)` кладёт отсчёты
звуков не в пакет, а в свой файл: плата без звука не тратит на них flash.
Имена и номера звуков остаются в заголовке, а `<P>_BLOB_SOUNDS` пропадает;
такой файл игра встраивает и открывает сама (`fm_synth_sounds_open`).

## 4. Пакет заново сам

Запускать упаковщик руками после каждой правки рисунка скоро надоедает, да
и легко забыть. Удобнее, когда это делает сама сборка: перед тем как
собирать игру, она смотрит, не новее ли данные пакета, и, если новее,
собирает его заново. Сборка одна и та же для платы и для компьютера: плата
`host` — тоже сборка ESP-IDF.

Упаковщик при этом зовут раньше всего остального, а не обычным правилом
сборки. Сборка читает заголовок пакета ещё до того, как что-то
компилирует: `dgx_ge_params_of_pack` — при настройке CMake. Число
параметров, прочитанное там, уходит в команду компилятора для всех файлов.
Пакет, собранный позже, обычным правилом, пришёл бы к сборке с опозданием:
когда число параметров выросло, она взяла бы его из старого заголовка и
остановилась бы на `#error`. Поэтому пакет собирается при настройке CMake.

В `main/CMakeLists.txt` скрипт пакета запускается при
настройке сборки (`execute_process`), а файлы данных перечисляются в
`CMAKE_CONFIGURE_DEPENDS`: правка любого из них заставляет `idf.py build`
настроить сборку заново, а значит, и пересобрать пакет.

```cmake
# main/CMakeLists.txt
idf_build_get_property(engine GAME_ENGINE)
# касание дисплея как игровое, движка поверх DGX-DI: на любой плате, и без тача тоже
include(${engine}/dgx_ge_di.cmake)

# пакет — при настройке сборки; правка данных настраивает её заново
set(game ${CMAKE_CURRENT_LIST_DIR}/..)
if(NOT CMAKE_BUILD_EARLY_EXPANSION)
	find_program(GAME_PYTHON NAMES python3 PATHS /usr/bin /usr/local/bin /opt/homebrew/bin NO_DEFAULT_PATH)
	if(NOT GAME_PYTHON)
		find_program(GAME_PYTHON NAMES python3 python REQUIRED)
	endif()
	file(GLOB inputs ${game}/art/*.png ${game}/scripts/*.tcl ${game}/dialogs/*.dlg ${game}/po/*.po)
	execute_process(COMMAND ${GAME_PYTHON} ${game}/tools/make_pack.py ${engine} RESULT_VARIABLE packed)
	if(NOT packed EQUAL 0)
		message(FATAL_ERROR "the pack could not be made (${GAME_PYTHON} tools/make_pack.py: see above)")
	endif()
	set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${inputs} ${game}/tools/make_pack.py)
endif()

idf_component_register(
	SRCS "main.c" ${DGX_GE_DI_SRCS}
	INCLUDE_DIRS "."
	REQUIRES jef-sure__dgx-ge jef-sure__dgx
	PRIV_REQUIRES esp_timer nvs_flash
)
dgx_ge_embed_pack(assets/mygame.pack)
dgx_ge_params_of_pack(assets/mygame_pack.h)
dgx_ge_now_events(4)
fm_synth_use(fm)
dgx_ge_fonts(assets/mygame.fonts)
dgx_fonts_board(PIXELS ${BOARD_PIXELS} MM ${BOARD_MM})
dgx_fonts_scale(2)
dgx_fonts_rules(../fonts.rules)
```

Что здесь зачем:

- `CMAKE_BUILD_EARLY_EXPANSION`. ESP-IDF читает `CMakeLists.txt`
  компонентов дважды: сначала отдельным скриптом, только чтобы узнать их
  зависимости, потом по-настоящему. Упаковщик нужен один раз, во втором
  чтении.
- Свойство сборки `GAME_ENGINE` задаёт `CMakeLists.txt` проекта (раздел 6).
  Обычные переменные проекта в первое чтение не доходят, а свойства сборки
  ESP-IDF передаёт и туда.
- `dgx_ge_di.cmake` даёт `DGX_GE_DI_SRCS`: файл каталога сборки `main`,
  который включает модуль касания движка, так что `main` не собирает файл
  чужого каталога (ESP-IDF 6 об этом предупредил бы). На плате без тача —
  те же функции, за которыми ничего нет.
- `python3` — системный, с Pillow, а не тот, что активирует ESP-IDF: в его
  окружении Pillow нет. `find_program` с `NO_DEFAULT_PATH` сначала ищет в
  системных каталогах и только потом где угодно.
- Файлы данных перечисляются явно (`file(GLOB ...)`): новый файл,
  которого не было при прошлой настройке, сборка сама не заметит — после
  него нужна `idf.py reconfigure`.
- `dgx_ge_embed_pack` кладёт пакет в прошивку и следит за ним: изменился —
  встраивается заново. Из `mygame.pack` получаются символы
  `_binary_mygame_pack_start` и `_end`. Скрипты на Tcl выполняются там, где
  лежат, и адрес им нужен кратный 4; этот вызов его даёт. (`EMBED_FILES` у
  `idf_component_register`, как делали игры постарше, такого не обещает.
  Пакету без скриптов на Tcl он по-прежнему подходит.)
- `dgx_ge_params_of_pack` передаёт всей сборке то, что сказано в заголовке:
  сколько у актёра параметров, сколько у скрипта локальных переменных и какие
  команды нужны прошивке. Читает он уже свежий заголовок, раз пакет собран до
  него.
- `dgx_ge_now_events(4)` задаёт всей сборке `DGX_GE_ANIM_NOW_EVENTS`:
  сколько событий `now` игра может послать актёру из его же шага, чтобы
  они взялись по очереди ([animation-ru.md, 7](animation-ru.md#7-события));
  каждое место — 2 байта в каждом актёре. Годится от 1 до 255, без вызова
  будет 4. Число записано явно, чтобы было видно, где оно задаётся.
- `fm_synth_use(fm)`, вызов fm-synthesizer, задаёт всей сборке
  `FM_SYNTH_<ИМЯ>=1`: какие синтезаторы музыки есть в прошивке (`chip`,
  `nes`, `fm` — те, на которых играют мелодии игры; overview-ru.md, 2.16).
  Остальных во флеше нет, а мелодия такого синтезатора не звучит. Без вызова
  — только FM; он записан явно по той же причине.

Пакет может собирать и отдельная команда сборки (`add_custom_command`), а не
настройка. `DGX_DIR` и `FM_SYNTHESIZER_DIR` заданы только для того, что
запускается во время настройки; у команды, выполненной позже, их нет, и
упаковщик найдёт DGX и fm-synthesizer только там, где ищет сам (раздел 2.1).
Если передать ей обе переменные, он возьмёт те, что в сборке, где бы они ни
лежали:

```cmake
COMMAND ${CMAKE_COMMAND} -E env DGX_DIR=$ENV{DGX_DIR} FM_SYNTHESIZER_DIR=$ENV{FM_SYNTHESIZER_DIR}
        ${GAME_PYTHON} ${game}/tools/make_pack.py ${engine}
```

Так это выглядит, когда в `scripts/HERO.tcl` добавлены два параметра (их
стало три) и запущена `idf.py build`:

```
[0/1] Re-running CMake...
...
mygame.pack: 1872 bytes
```

и в той же сборке все команды компиляции прошивки (движок, DGX, ESP-IDF,
игра) получают `DGX_GE_ANIM_PARAMS=3`.

Так же сделан `main/CMakeLists.txt` примера `hello` (его `tools/pack.py`
над `game_data/`).

## 5. Сторона C

Код игры открывает пакет и его скрипты, настраивает плату и кадр, раскладывает
сцену, заводит актёров и крутит цикл. Всё, что игра знает о данных, она берёт
из заголовка по именам. Ниже — сокращённая игра `mygame` из раздела 2.1: герой
говорит реплику, после неё гуляет столько, сколько сказано в числе игры
`walk_ms`. Со скриптами на `.anim` она была собрана и прогнана целиком. Со
скриптами на Tcl этот код собран и прогнан на компьютере, с заглушками вместо
платы и без звука. О строках, которые открывают скрипты, рассказано ниже, в
«Скриптах».

```c
#include "assets/mygame_pack.h"
#include "dgx_fonts.h"          /* шрифты, которые DGX сделал по запросам пакета */
#include "boards.h"             /* плата: jef-sure/boards */
#include "boards_dgx.h"
#include "dgx_ge_anim.h"
#include "dgx_ge_dialog.h"
#include "dgx_ge_frame.h"
#include "dgx_ge_game.h"
#include "dgx_ge_glue.h"
#include "dgx_ge_input.h"
#include "dgx_ge_input_di.h"    /* геймпад на дисплее: dgx_ge_pad_buttons */
#include "dgx_ge_pace.h"        /* шаг цикла: dgx_ge_pace */
#include "dgx_ge_pack.h"
#include "dgx_ge_pockets.h"
#include "dgx_ge_scene.h"
#include "dgx_ge_scripts.h"
#include "dgx_ge_talk_view.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "fm_synth_freertos.h"  /* звук: fm_synth_output_open */

/* пакет, встроенный сборкой: имена символов — от имени файла */
extern const uint8_t mygame_pack_start[] asm("_binary_mygame_pack_start");
extern const uint8_t mygame_pack_end[] asm("_binary_mygame_pack_end");

enum { FRAME_W = 160, FRAME_H = 100, GROUND_Y = FRAME_H - 4 };
enum { LAYER_BACK, LAYER_ACTORS, LAYERS }; /* разговор — не слой сцены: дерево dgx-ui поверх кадра */

static dgx_ge_pack_t pack;
static uint8_t       maps[MYGAME_SET_COLOR_COUNT];   /* цвета всех наборов: номера в кадре, по байту на цвет */
static const uint8_t *map_of[MYGAME_SET_COUNT];      /* где в maps начинается таблица каждого набора */
static dgx_ge_scripts_t scripts;                     /* скрипты пакета */
static dgx_ge_kinds_t kinds;
static dgx_ge_actor_t hero;
...

/* что скрипт говорит игре: звук, сигнал */
static void say(dgx_ge_actor_t *actor, dgx_ge_anim_say_t what, uint8_t value, uint32_t at_ms, void *ctx)
{
    if (what == DGX_GE_ANIM_SOUND) fm_synth_output_play(&sound, value);
    if (what == DGX_GE_ANIM_SIGNAL && value == MYGAME_STRIDE)
        ESP_LOGI("mygame", "a stride, %ld so far", (long)actor->params[MYGAME_HERO_PARAM_STRIDES]);
}

void app_main(void)
{
    board_display_t display;
    if (!board_display_init(&display)) return;                              /* дисплей платы */
    if (!dgx_ge_pack_open(&pack, mygame_pack_start, mygame_pack_end - mygame_pack_start)) return;

    /* кадр игры так крупно, как позволяет дисплей, посередине: x2 на CYD; панели на MIPI-DSI — полосами по 128 КБ */
    const dgx_bus_protocols_t *bus = board_dgx_bus(&display);
    dgx_ge_frame_t *frame = dgx_ge_frame_fit(board_dgx_screen(&display), FRAME_W, FRAME_H, 0, bus && bus->bus_type == DGX_BUS_DSI ? 128 * 1024 : 0);
    dgx_ge_scene_t *scene = frame ? dgx_ge_scene_create(frame, LAYERS, 4, 4) : NULL;
    if (!scene) return;

    /* цвета всех наборов кадру; бумага (номер 0) — небо, первый цвет набора UI */
    dgx_ge_frame_pack_colors(frame, &pack, maps, sizeof maps, map_of);
    const uint8_t (*sky)[3];
    if (dgx_ge_pack_set_colors(&pack, MYGAME_SET_UI, &sky)) dgx_ge_frame_set_color(frame, 0, sky[0][0], sky[0][1], sky[0][2]);
    dgx_ge_scene_reset(scene, 0);
    /* декорации: земля, один раз */
    ...

    /* числа игры, скрипты, виды, герой */
    size_t size;
    dgx_ge_game_t game;
    const uint8_t *blob = dgx_ge_pack_blob(&pack, MYGAME_BLOB_GAME, &size);
    dgx_ge_game_open(&game, blob, size);
    const uint32_t walk_ms = dgx_ge_game_value(&game, MYGAME_GAME_WALK_MS, 1000);
    if (!dgx_ge_scripts_open(&scripts, &pack, MYGAME_BLOB_SCRIPTS, 32 * 1024, NULL)) return; /* почему — скажет лог */
    dgx_ge_kinds_init(&kinds, &pack, 4);
    kinds.scripts = &scripts;
    uint32_t now = esp_timer_get_time() / 1000;
    dgx_ge_actor_start(&hero, dgx_ge_kind(&kinds, MYGAME_BLOB_HERO), MYGAME_HERO_SCRIPT_STAND, 20, GROUND_Y - 1, now);
    blob  = dgx_ge_pack_blob(&pack, MYGAME_BLOB_SOUNDS, &size);
    board_sound_t speaker;                                                  /* звук, где он у платы есть */
    if (board_sound_init(&speaker)) sound = fm_synth_output_open(&mixer, &sounds, blob, size, 2, speaker.rate, 32, board_sound_start);
    ...

    /* диалог: строки, стили, шрифты игры по именам заголовка */
    static const dgx_font_t *fonts[MYGAME_FONT_COUNT];
    static bool              made[MYGAME_FONT_COUNT];
#define FONT_OF(N, n) fonts[MYGAME_FONT_##N] = &dgx_font_##n, made[MYGAME_FONT_##N] = DGX_FONT_##N##_MADE && frame->scale == DGX_FONTS_SCALE;
    MYGAME_FONTS(FONT_OF)
#undef FONT_OF
    blob = dgx_ge_pack_blob(&pack, MYGAME_BLOB_STRINGS, &size);
    dgx_ge_strings_open(&strings, blob, size);
    blob = dgx_ge_pack_blob(&pack, MYGAME_BLOB_HELLO, &size);
    dgx_ge_dialog_open(&hello, blob, size);
    blob = dgx_ge_pack_blob(&pack, MYGAME_BLOB_STYLES, &size);
    dgx_ge_talk_view_init(&view, blob, blob ? size : 0, frame, fonts, MYGAME_FONT_COUNT);
    dgx_ge_talk_view_fonts(&view, made);                                 /* сделанные под масштаб платы — как есть */
    dgx_ge_actor_t *const cast[1] = {&hero};
    /* время разговора и время мира здесь одно: мир ничто не останавливает */
    dgx_ge_talk_start(&talk, &hello, &(dgx_ge_cast_t){.roles = cast}, MYGAME_STYLE_TALK, now, now, say, NULL);

    dgx_ge_input_t input = {0};
    uint32_t walk_to = 0;
    for (;;) {
        const int64_t t0 = esp_timer_get_time();
        now = t0 / 1000;
        dgx_ge_input_update(&input, dgx_ge_pad_buttons());                 /* ввод: геймпад на дисплее */

        dgx_ge_actor_advance(&hero, now, say, NULL);                        /* шаги, чьё время пришло */
        if (talk.state != DGX_GE_TALK_OVER) {                               /* события: кнопки — разговору */
            if (input.pressed & (DGX_GE_KEY_A | DGX_GE_KEY_B)) dgx_ge_talk_view_event(&view, &talk, DGX_GE_UI_ACTIVATE, now, now);
            dgx_ge_talk_view_play(&view, &talk, &strings, now, now);
            if (talk.state == DGX_GE_TALK_OVER) walk_to = now + walk_ms;
        } else if (walk_to) {                                               /* или герою */
            dgx_ge_actor_event(&hero, (int32_t)(now - walk_to) < 0 ? MYGAME_HERO_EVENT_GO : MYGAME_HERO_EVENT_HALT, now, say, NULL);
        }

        dgx_ge_scene_actors_begin(scene);                                   /* что видно в этом кадре */
        static dgx_image_t picture;                                         /* герой: его картинка сейчас */
        dgx_ge_scene_show_actor(scene, &hero, LAYER_ACTORS, &pack, map_of, &picture);
        dgx_ge_talk_view_show(&view, &talk, scene);                         /* дерево разговора поверх кадра, пока он идёт */
        dgx_ge_scene_render(scene);                                         /* нарисовать изменённое и отправить */

        dgx_ge_pace(t0, 20000);                                             /* шаг цикла не чаще 20 мс, и хотя бы тик другим задачам */
    }
}
```

По частям, что здесь происходит и где об этом подробнее:

| Шаг | Что делает | Где подробнее |
| --- | --- | --- |
| пакет | `dgx_ge_pack_open` по символам, которые дала сборка; ничего не копирует | обзор, [2.2](overview-ru.md#22-пакет-ресурсов) |
| плата | `board_display_init` и `board_dgx_screen` из `boards.h`, `boards_dgx.h` (jef-sure/boards): дисплей; там же касание (`board_touch_start`, `board_dgx_di_pointer`), кнопка (`board_button`), звук (`board_sound_init`, `board_sound_start`), всё по роду, не по имени платы; что игра делает поверх них — движок: касание, геймпад и клавиатура на дисплее (`dgx_ge_di_start`, `dgx_ge_pad_*`, `dgx_ge_keyboard_*`); звук — fm-synthesizer (`fm_synth_output_open`) | [2.17](overview-ru.md#217-плата), [host-ru.md](host-ru.md#1-как-это-устроено) |
| кадр | `dgx_ge_frame_fit` (или `dgx_ge_frame_create` и `dgx_ge_frame_scale`); цвета наборов — `dgx_ge_frame_pack_colors` | [2.3](overview-ru.md#23-картинки-и-цвета), [2.4](overview-ru.md#24-кадр) |
| сцена | `dgx_ge_scene_create` (слои, декорации, актёры), декорации между `dgx_ge_scene_set_begin` и `_end` | [2.5](overview-ru.md#25-сцена) |
| скрипты | `dgx_ge_scripts_open` — один раз, скрипты всех видов пакета; `kinds.scripts = &scripts` | [ниже](#скрипты) |
| виды и актёры | `dgx_ge_kinds_init` и `dgx_ge_kind(&kinds, <P>_BLOB_<ВИД>)` — вид, на каком бы языке он ни был; `dgx_ge_actor_start` со скриптом из заголовка | [2.7](overview-ru.md#27-актёры-и-скрипты) |
| цикл | ввод (`dgx_ge_input_update`), `dgx_ge_actor_advance`, решения и события (`dgx_ge_actor_event`), что видно (`dgx_ge_scene_actors_begin`, `dgx_ge_scene_show_actor`), `dgx_ge_scene_render`, `dgx_ge_pace` | [2.18](overview-ru.md#218-цикл-игры-целиком) |
| `say` | что скрипт говорит игре: `signal`, `sound`, таймеры, клетки, появление | [animation-ru.md](animation-ru.md#13-что-слышит-игра) |
| числа игры | `dgx_ge_game_open` на блобе `GAME`, `dgx_ge_game_value(&game, <P>_GAME_<ИМЯ>, иначе)` | `include/dgx_ge_game.h` |
| переменные игры | `dgx_ge_vars_open` на блобе `VARIABLES`, `dgx_ge_game_vars = &vars`; `vars.values[<P>_GAME_VAR_<ИМЯ>]` | `include/dgx_ge_game.h` |
| диалоги | `dgx_ge_strings_open`, `dgx_ge_dialog_open`, `dgx_ge_talk_start`; показ — `dgx_ge_talk_view_*` | [2.12](overview-ru.md#212-текст-надписи-диалоги-шрифты) |

### Скрипты

<!-- same -->
```c
#include "dgx_ge_scripts.h"

static dgx_ge_vars_t    vars;    /* переменные игры, если они в пакете есть */
static dgx_ge_scripts_t scripts; /* стоят на месте, пока идёт игра */
static dgx_ge_kinds_t   kinds;

size_t         size;
const uint8_t *blob = dgx_ge_pack_blob(&pack, MYGAME_BLOB_VARIABLES, &size);
dgx_ge_vars_open(&vars, blob, size);
dgx_ge_game_vars = &vars;
if (!dgx_ge_scripts_open(&scripts, &pack, MYGAME_BLOB_SCRIPTS, 48 * 1024, &vars)) return;
dgx_ge_kinds_init(&kinds, &pack, 16);
kinds.scripts = &scripts; /* до того, как понадобится первый вид */
```

- Если переменных в пакете нет, вместо `&vars` пишут `NULL`, а строки о них не
  нужны.
- `48 * 1024` — сколько кучи скрипты могут занять самое большее, а не сколько
  они займут сразу; 0 — без предела. Скрипты `hello` занимают около 6 КБ, если
  считать на компьютере.
- Если вызов ответил `false`, причина в логе, в строке, которая начинается с
  `scripts:`.
- `kinds.scripts` задают до того, как понадобится первый вид. Если вид один раз
  не открылся, движок это запомнит и второй раз открывать не станет.
- Игра с одним актёром обойдётся без хранилища видов:
  `dgx_ge_scripts_kind(&scripts, &anim, MYGAME_BLOB_HERO)`.

**Свои команды.** Скрипт может вызывать код игры на C. Команду описывают в
файле `.tcmd`, как команды движка описаны в `src/tcl/`, и отдают этот файл
упаковщику (`add_kinds(…, commands=[…])`, `add_sprites(…, commands=[…])`).
Такая игра сама создаёт интерпретатор, добавляет в него свои команды и
открывает скрипты через `dgx_ge_scripts_load` (`include/dgx_ge_scripts.h`), а
как команда пишется на C, рассказано у DGX, в [C API для
Tcl](https://github.com/jef-sure/esp32-component-dgx/blob/main/docs/tcl-c-api-ru.md).
Большинству игр это не нужно: сигнала и вопроса (`[game near]`) хватает
надолго.

### Остальные части

Остальное подключается так же — блоб из пакета по имени заголовка и
открытие:

- **Сцена из документа** (вход 2.2): `dgx_ge_layout_open` на блобе
  `<P>_BLOB_SCENE_<СЦЕНА>`; слои и картинки — `dgx_ge_layout_scene`, сетка —
  `dgx_ge_layout_grid`, `dgx_ge_tileset_open` и `dgx_ge_layout_grid_set`,
  потом `dgx_ge_grid_add`; персонаж — `dgx_ge_layout_actor_start(&layout,
  <P>_SCENE_<СЦЕНА>_ACTOR_<ИМЯ>, &actor, &kinds, now)`; зона —
  `dgx_ge_layout_zone` ([«Сцена из редактора»](overview-ru.md#сцена-из-редактора)):

  ```c
  dgx_ge_layout_grid_t lg;
  dgx_ge_layout_grid(&layout, MYGAME_SCENE_FIELD_GRID_FLOOR, &lg);
  const uint8_t *ts = dgx_ge_pack_blob(&pack, lg.tiles, &size);
  dgx_ge_tileset_open(&tiles, &pack, ts, size);
  for (int i = 0; i < lg.cols * lg.rows; ++i) cells[i] = lg.cells[i];   /* клетки — копия игры */
  dgx_ge_layout_grid_set(&lg, &grid, &tiles, cells);
  grid.maps = map_of;
  dgx_ge_scene_set_begin(scene);
  dgx_ge_layout_scene(&layout, scene, &pack, map_of, pictures);
  dgx_ge_grid_add(&grid, scene);
  dgx_ge_scene_set_end(scene);
  dgx_ge_layout_actor_start(&layout, MYGAME_SCENE_FIELD_ACTOR_HERO, &hero, &kinds, now);
  dgx_ge_layout_zone(&layout, MYGAME_SCENE_FIELD_ZONE_EXIT, &exit_zone, &kind);
  ```

- **Мир, которого не видно**: что лежит в сценах, на которые никто не
  смотрит, хранится записями, а не актёрами (`dgx_ge_world.h`). Уходя из
  сцены, игра делает из актёра запись (`dgx_ge_object_of`,
  `dgx_ge_world_add`); показывая сцену снова, перебирает её записи
  (`dgx_ge_world_next`, `dgx_ge_world_get`) и делает из них актёров
  (`dgx_ge_object_actor`), которых `dgx_ge_actor_advance` догоняет до
  настоящего момента ([2.10](overview-ru.md#210-живой-мир)).
- **Таймеры**: `dgx_ge_timers_init`, `dgx_ge_timers_define` на блобе
  `TIMERS`; граф сцен — `dgx_ge_graph_open`; заставки — `dgx_ge_show.h`.
- **Сохранение**: `dgx_ge_save_begin` с `dgx_ge_pack_id(&pack)`, куски
  частей движка (`dgx_ge_world_save` и другие) и свои, `dgx_ge_save_end`;
  куда положить байты (NVS, файл), решает игра
  ([2.15](overview-ru.md#215-сохранение-игры)). `examples/hello` хранит
  свой счёт в NVS.

**Что остаётся на C, а что нет.** Если что-то можно сказать данными, это
стоит сказать данными: тогда правка не требует перекомпиляции, упаковщик
проверяет её до платы, а движок исполняет одинаково везде.

| Данными | На C |
| --- | --- |
| что делает персонаж, сколько длится каждый кадр, куда он движется, какие звуки и сигналы — скрипт `<ВИД>.tcl` | какие кнопки становятся какими событиями |
| что из чего следует (матрица переходов, строки `on`), что делают кнопки (`keys`) | решения, которым нужно знание всей игры: куда целиться, за кем гнаться, что считать собранным рядом; ответы на вопросы скриптов (`[game <имя>]`, `dgx_ge_expr_ask`) |
| числа игры: скорости, жизни, размеры — `add_game`; имена чисел для скриптов — `add_constants`; счёт, настройки, состояние правил — переменные игры (`add_variable`), их меняют скрипты и диалоги | настройка платы и кадра, масштаб |
| уровень: сцена, сетка, плитки с правилами | где хранить сохранение |
| таймеры, заставки, погони, толпы, диалоги, стили | главный цикл |

Хороший признак того, что код взял на себя лишнее: в C появились числа,
которые хочется подбирать (скорость, задержка, сколько очков за что). Их
место — в данных, а C читает их по имени из заголовка.

## 6. Сборка

### 6.1. Для платы

То, что этот раздел пишет руками, для новой игры сразу пишет
`tools/dgx_ge_new.py`: из `examples/hello` или из игры редактора, в каталог
где угодно, для всех плат примера и для компьютера
(`python3 tools/dgx_ge_new.py ../mygame [--from <каталог игры>]`; Getting
started в README). Дальше — что делают его файлы.

Проект ESP-IDF игры, которая собирается и для платы, и для компьютера:

```
mygame/
├── CMakeLists.txt            проект ESP-IDF: настройки платы, где движок
├── CMakePresets.json         по пресету на плату, сборка в build/<плата> (board_select.py)
├── sdkconfig.defaults.cyd_s028r   настройки платы: чип, память, флеш, выбор платы (board_select.py)
├── sdkconfig.defaults.host_cyd_s028r   компьютер, показывающий дисплей CYD (board_select.py)
├── sdkconfig.defaults        своя часть настроек игры
├── sdkconfig.defaults.linux  то, что у компьютера в ней иначе
├── fonts.rules               правила выбора шрифтов (если игра их заказывает)
├── tools/make_pack.py        скрипт пакета
├── art/  scripts/  dialogs/  po/   данные (или game_data/ с документом редактора)
└── main/
    ├── CMakeLists.txt        пакет и его скрипты, касание, шрифты (раздел 4)
    ├── idf_component.yml     движок и платы
    ├── main.c
    └── assets/               mygame.pack, mygame_pack.h и остальное, что пишет упаковщик
```

Шаги:

1. **Движок и платы в зависимости.** Движок приходит с DGX и
   fm-synthesizer, платы —
   [jef-sure/boards](https://github.com/jef-sure/esp32-component-boards):
   он приносит то, что нужно выбранной плате, и больше ничего (DGX-DI для
   тача, драйверы её звука):

   ```sh
   idf.py add-dependency "jef-sure/dgx-ge"
   idf.py add-dependency "jef-sure/boards^0.2.3"
   ```

   Без версии движок берётся новейший, а `dependencies.lock.<плата>` держит
   взятые версии до `idf.py update-dependencies`.

   Чтобы взять движок из клона репозитория, в проекте заводят каталог
   `components/jef-sure__dgx-ge` со ссылками на всё, что лежит в клоне:

   ```sh
   mkdir -p components && mkdir components/jef-sure__dgx-ge &&
       (cd components/jef-sure__dgx-ge && ln -s ../../../esp32-component-dgx-ge/* .)   # путь — от этого каталога
   idf.py reconfigure
   ```

   Компонент проекта ESP-IDF берёт вместо скачанного, а `GAME_ENGINE` (шаг 3)
   находит его там; если каталог удалить, вернётся движок из реестра. Клон
   fm-synthesizer кладут так же, в `components/jef-sure__fm-synthesizer`. В
   новой игре оба каталога делает `tools/dgx_ge_new.py`.

   Если в клоне потом появится новый файл или каталог, ссылки на него ещё не
   будет. Тогда вторую строку выполняют ещё раз: ругается она только на те
   ссылки, которые уже есть.

   Одной ссылкой на весь клон обойтись нельзя: менеджер компонентов добавит
   рядом с ней каталог, на который она ведёт, и движок попадёт в сборку
   дважды. Такую ссылку `tools/dgx_ge_new.py` делал до версии 0.7
   включительно, и `mkdir` на ней остановится. Сначала её убирают: `rm
   components/jef-sure__dgx-ge`, без косой черты на конце.

   `override_path` тоже не годится: такой компонент ESP-IDF называет
   по имени каталога (`esp32-component-dgx-ge`), и менеджер компонентов не
   находит `jef-sure__dgx-ge`.

2. **Платы.** Их выбирает один раз `tools/board_select.py` из
   jef-sure/boards (клон или `managed_components/jef-sure__boards/tools/`
   после первой сборки):

   ```sh
   python3 <boards>/tools/board_select.py cyd_s028r jc8012p4a1c .
   python3 <boards>/tools/board_select.py host --as cyd_s028r .
   ```

   На каждую плату он пишет `sdkconfig.defaults.<плата>`: чип и его
   ревизию, память, флеш и строку, которая выбирает плату; шину и драйвер
   дисплея и PSRAM включает уже сам jef-sure/boards, а виртуальные экраны
   DGX — движок ([2.17](overview-ru.md#217-плата)). И пресет в
   `CMakePresets.json`, который собирает плату в `build/<плата>` со своим
   `sdkconfig`, `sdkconfig.<плата>` рядом с её умолчаниями. Компьютер,
   показывающий CYD, — плата `host_cyd_s028r`. Первая названная плата —
   текущая (`host --as` делает текущим компьютер); `board_select.py
   --current <плата> .` делает текущей другую.
3. **`CMakeLists.txt` проекта** берёт настройки платы и говорит, где
   движок. Движок — свойство сборки, а не переменная: так его видит и
   первое чтение `main/CMakeLists.txt` (раздел 4).

   ```cmake
   cmake_minimum_required(VERSION 3.22)

   # BOARD=<плата> ставит пресет платы: сначала её настройки, потом свои
   set(BOARD "" CACHE STRING "a board of this project: its file sdkconfig.defaults.<board>")
   if(NOT SDKCONFIG_DEFAULTS AND BOARD)
   	set(SDKCONFIG_DEFAULTS "sdkconfig.defaults.${BOARD};sdkconfig.defaults")
   endif()
   # где движок: клон, ссылками в components/, иначе там, куда его кладёт менеджер компонентов
   set(GAME_ENGINE ${CMAKE_CURRENT_LIST_DIR}/components/jef-sure__dgx-ge)
   if(NOT EXISTS ${GAME_ENGINE}/dgx_ge_di.cmake)
   	set(GAME_ENGINE ${CMAKE_CURRENT_LIST_DIR}/managed_components/jef-sure__dgx-ge)
   endif()
   # компьютер: только main и то, что он требует (не всё в ESP-IDF собирается для linux); компоновщик компьютера
   if(BOARD MATCHES "^host_")
   	set(COMPONENTS main)
   	set(CMAKE_EXE_LINKER_FLAGS "-B/usr/bin/")
   endif()

   include($ENV{IDF_PATH}/tools/cmake/project.cmake)
   # замок компонентов на каждую плату
   if(BOARD)
   	idf_build_set_property(DEPENDENCIES_LOCK ${CMAKE_CURRENT_LIST_DIR}/dependencies.lock.${BOARD})
   endif()
   idf_build_set_property(GAME_ENGINE ${GAME_ENGINE})
   project(mygame)
   ```

   Свой `sdkconfig.defaults` игры идёт последним и пересиливает файл
   платы. У `hello` в нём `CONFIG_FREERTOS_HZ=1000` (цикл спит
   миллисекундами) и `CONFIG_COMPILER_OPTIMIZATION_PERF=y`. Там же
   включают скрипты на Tcl (раздел 6.3):

   ```
   CONFIG_DGX_GE_TCL=y
   CONFIG_DGX_GE_ANIM=n
   CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192
   ```

   Последняя строка — стек `app_main`, где выполняются скрипты. Компьютеру
   нужен другой, и для него есть `sdkconfig.defaults.linux`: этот файл ESP-IDF
   читает сразу после `sdkconfig.defaults`.

   ```
   CONFIG_ESP_MAIN_TASK_STACK_SIZE=16384
   ```
4. **`main/CMakeLists.txt`** — как в разделе 4: `dgx_ge_di.cmake` даёт
   касание дисплея как игровое; пакет кладёт в прошивку `dgx_ge_embed_pack`;
   `dgx_ge_params_of_pack` передаёт всей сборке то, что нужно актёрам пакета,
   `dgx_ge_now_events` — сколько событий `now` из шага актёра ждут в очереди;
   `fm_synth_use` — какие синтезаторы музыки есть в прошивке;
   `dgx_ge_fonts` отдаёт запросы шрифтов DGX, а `dgx_fonts_board`,
   `dgx_fonts_scale` и `dgx_fonts_rules` говорят ему, для какого дисплея,
   масштаба и по каким правилам их делать (`BOARD_PIXELS` и `BOARD_MM`
   выбранной платы даёт jef-sure/boards). Масштаб шрифтов должен совпадать
   с тем, во сколько раз игра увеличит кадр на этой плате: тогда шрифт
   нарисуется как сделан (`DGX_FONT_<ИМЯ>_MADE`), а не увеличенным.
   `main/idf_component.yml` (строка про DGX нужна ради скриптов на Tcl):

   ```yaml
   dependencies:
     jef-sure/dgx-ge: "*"
     jef-sure/dgx: "^0.12.24"
     jef-sure/boards: "^0.2.3"
   ```
5. **Сборка и прошивка** (ESP-IDF 6 читает пресеты):

   ```sh
   idf.py build flash monitor                          # текущая плата, CYD
   idf.py --preset jc8012p4a1c build flash monitor     # 10″
   ```

   ESP-IDF 5 пресетов не читает: `idf.py -B build/<плата> -D
   SDKCONFIG=build/<плата>/sdkconfig -D BOARD=<плата> build`. Каждая плата
   собирается в свой каталог со своим `sdkconfig`, поэтому переход между
   ними ничего не пересобирает. Для 10″ нужна ещё прошивка его тач-панели,
   которую нельзя раздавать: игра встраивает свой файл
   `main/jc8012p4a1c_touch.fw` и отдаёт его `board_touch_firmware_set` до
   `board_touch_start`, как `examples/hello`, а как его сделать, сказано в
   [README примера](../examples/hello/README.md).

Сборка `mygame` для CYD, ещё на собственных платах движка, до jef-sure/boards,
и со скриптами на `.anim`, кончалась так:

```
mygame.bin binary size 0x44140 bytes. Smallest app partition is 0x100000 bytes. 0xbbec0 bytes (73%) free.
```

`examples/hello` со скриптом на Tcl, вместе с тачем и звуком CYD:

```
hello.bin binary size 0x97080 bytes. Smallest app partition is 0x100000 bytes. 0x68f80 bytes (41%) free.
```

### 6.2. Для компьютера

Всё о сборке на компьютере — что поставить, как компьютер изображает
плату, чего у него пока нет — в [host-ru.md](host-ru.md). Главное:
компьютер — плата `host_<плата>` из jef-sure/boards, и собирает его та же сборка
ESP-IDF, для цели `linux`, в той же оболочке с активированным ESP-IDF. Ему
нужны выбор платы (`board_select.py host --as <плата> .`, шаг 2) и две
строки в `CMakeLists.txt` проекта (шаг 3). Дальше:

```sh
idf.py --preset host_cyd_s028r build
./build/host_cyd_s028r/mygame.elf
```

Окно DGX показывает дисплей названной платы, мышь в нём — палец. Шрифты
делает тот же `dgx_fonts.py` DGX, что и при сборке для платы, под
показанный дисплей. Нужен SDL2 (`libsdl2-dev`).

### 6.3. Скрипты в прошивке

Скрипты на каждом из двух языков выполняет своя машина. Какие из них есть в
прошивке, говорят две настройки (`idf.py menuconfig` или `sdkconfig.defaults`):

| Настройка | По умолчанию | Что это |
| --- | --- | --- |
| `CONFIG_DGX_GE_TCL` | нет | скрипты на Tcl. Включает интерпретатор DGX |
| `CONFIG_DGX_GE_ANIM` | да | скрипты на прежнем языке, `.anim`. Выключить можно, только когда включён Tcl; в 0.9.0 этой настройки не будет |

Вот размер `hello.bin` примера `examples/hello` для CYD:

| | Байт |
| --- | --- |
| робот на `.anim`, Tcl выключен | 462 496 |
| робот на Tcl, `.anim` выключен | 618 624 |
| робот на Tcl, включены оба | 635 808 |

Выходит, первый скрипт на Tcl стоит около 156 КБ flash: это интерпретатор и те
команды, которые скрипты вызывают. Каждый следующий стоит лишь столько, сколько
занимает сам. Команд, которых скрипты пакета не вызывают, в прошивке нет. Со
всеми командами Tcl и движка `hello` занял бы 865 104 байт.

Если в игре есть виды на обоих языках, включены обе машины. Когда все виды уже
на Tcl, `.anim` выключают. Исключение — карты графа сцен с правилами: их пока
пишут на прежнем языке. Настройка, которая не подходит пакету, останавливает
сборку:

```text
#error "the scripts of this pack are in Tcl, the build runs none: CONFIG_DGX_GE_TCL=y"
```

**Как ускорить шаг.** Актёры делают шаг раз в тик. Между тиками рисуется кадр, и
рисование вытесняет их код из кэша. Поэтому каждый тик этот код снова читается из
flash, и на чтение уходит большая часть времени шага. Две настройки держат его в
IRAM, где кэш не нужен:

```text
CONFIG_DGX_GE_TCL_IN_IRAM=y
CONFIG_DGX_TCL_IN_IRAM=y
```

Первая — для кода движка, вторая — для интерпретатора, если она есть в вашей
версии DGX. Интерпретатор больше, поэтому включать стоит обе: одна первая даёт
мало. Вот медианы для ESP32 на 240 МГц, flash на 80 МГц и четырёх линиях, `-O2`:

| | Обе выключены | Только движка | Обе |
| --- | --- | --- | --- |
| `hello`, шаг робота | 202 мкс | 175 мкс | 33 мкс |
| `hello`, кадр | 932 мкс | 868 мкс | 574 мкс |
| `hello`, код в IRAM, байт | 54 655 | 63 159 | 106 331 |
| игра побольше, шаг клеток комнаты | 640 мкс | 440 мкс | 110 мкс |
| игра побольше, кадр | 4602 мкс | 4079 мкс | 3540 мкс |
| игра побольше, код в IRAM, байт | 52 695 | 65 279 | 110 159 |

У ESP32 IRAM — отдельные 128 КБ, поэтому куча остаётся прежней. Если места не
хватит, сборка остановится с сообщением `IRAM0 segment data does not fit`. На
ESP32-S3, S31 и P4 эта память берётся из кучи. Код движка занимает до 18 КБ, когда
скрипты вызывают все команды. Скриптам на `.anim` настройки ничего не дают.

Вместе с Wi-Fi обе настройки на ESP32 не помещаются: `hello`, который подключается к
точке доступа, не хватает 17 КБ. Дело в том, что Wi-Fi и сам держит часть кода в
IRAM, чтобы сеть работала быстрее. Если это отключить, `hello` помещается и остаётся
ещё 8 КБ, но сеть станет медленнее:

```text
CONFIG_ESP_WIFI_IRAM_OPT=n
CONFIG_ESP_WIFI_RX_IRAM_OPT=n
```

Игра побольше может не поместиться и так. Тогда придётся выбирать между Wi-Fi и
быстрым шагом. На ESP32-S3 `hello` с Wi-Fi и обеими настройками помещается сразу.

Но сначала проверьте скорость flash. Для ESP32 в ESP-IDF по умолчанию стоят 40 МГц
и две линии данных, медленнее почти некуда. Большинство плат работает на 80 МГц и
четырёх линиях, и тогда быстрее становится всё, что выполняется из flash,
рисование тоже:

```text
CONFIG_ESPTOOLPY_FLASHMODE_QIO=y
CONFIG_ESPTOOLPY_FLASHFREQ_80M=y
```

**Стек.** Скрипты выполняет та задача, которая двигает актёров, и на своём
стеке; если цикл игры в `app_main`, то это её стек. Часть его занимает
интерпретатор, ещё часть — движок, а потом скрипт вызывает `say` игры, которая
может писать в лог или в NVS. ESP-IDF даёт `app_main` 3584 байта, и этого мало.
Нужно 8192: `CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192`. Если цикл живёт в отдельной
задаче, столько же дают ей в `xTaskCreate`. Сколько уходит на самом деле, игра
может сказать сама:

```c
ESP_LOGI(TAG, "stack never used: %u bytes", (unsigned)uxTaskGetStackHighWaterMark(NULL));
```

Если вызвать это из цикла, когда игра уже поработала, получится наименьший
остаток стека этой задачи за всё время. Когда остаётся меньше килобайта, стек
лучше увеличить. Компьютеру нужно своё число, 16384 (слов по 8 байт), — это для
SDL. `board_select.py` пишет его в файл платы, но `sdkconfig.defaults` игры
читается позже и поставил бы вместо него 8192. Поэтому оно повторено в
`sdkconfig.defaults.linux`, который ESP-IDF читает последним. В
`sdkconfig.<плата>`, сделанном раньше, останется старое число: удалите этот файл.

**DGX.** Скриптам на Tcl нужен DGX 0.12.24 или новее. С более старым сборка
остановится и скажет `scripts in Tcl need DGX 0.12.24 or newer`. То же скажет и
упаковщик и назовёт каталог DGX, а если в том DGX и компилятора Tcl ещё нет, то
`the DGX in … has no compiler of Tcl (tools/dgx_tclc_build.py): the scripts of
kinds in Tcl need DGX 0.12.24 or newer`. Сам движок согласен и на более старый,
поэтому игра с такими скриптами называет версию в своём
`main/idf_component.yml`. Игра, у которой все скрипты на `.anim`, собирается с
тем DGX, какой у неё был.

### 6.4. Пакет в своём разделе flash

Пакет внутри прошивки прошивается вместе с ней, каждый раз целиком. Большой
пакет можно положить в отдельный раздел flash. Тогда новую картинку прошивают
без программы, а новую строку на C — без пакета. Для такого раздела у DGX есть
файловая система
[romfs](https://github.com/jef-sure/esp32-component-dgx/blob/main/docs/romfs-ru.md):
её файлы читаются там, где лежат. Этот способ проверен на `hello`: для
компьютера собран и запущен, для CYD собран.

`partitions.csv`, а в `sdkconfig.defaults` — `CONFIG_PARTITION_TABLE_CUSTOM=y`:

```
# Name,   Type, SubType,   Offset, Size
nvs,      data, nvs,       ,       0x6000
phy_init, data, phy,       ,       0x1000
factory,  app,  factory,   ,       1536K
res,      data, undefined, ,       1M
```

`main/CMakeLists.txt`, после `idf_component_register`, вместо
`dgx_ge_embed_pack`:

```cmake
# каталог, где лежит один пакет: в main/assets рядом с ним ещё и заголовок
configure_file(assets/hello.pack ${CMAKE_BINARY_DIR}/res/hello.pack COPYONLY)
dgx_romfs_create_partition_image(res ${CMAKE_BINARY_DIR}/res FLASH_IN_PROJECT)
dgx_ge_params_of_pack(assets/hello_pack.h)
```

`main.c`:

```c
#include "dgx_romfs.h"

static dgx_romfs_t res; /* открыта, пока идёт игра */

dgx_romfs_file_t file;
if (dgx_romfs_open_partition("res", &res) != ESP_OK || dgx_romfs_find(&res, "hello.pack", &file) != ESP_OK) {
    ESP_LOGE(TAG, "no pack in the partition res: idf.py res-flash writes it");
    return;
}
const uint8_t *data = dgx_romfs_data(&res, &file); /* NULL, если раздел не отображён в память */
if (!data || !dgx_ge_pack_open(&pack, data, file.size)) {
    ESP_LOGE(TAG, "the pack does not hold together");
    return;
}
if (!dgx_ge_pack_fits(&pack, HELLO_PACK_NAMES)) return; /* почему — скажет лог */
```

`idf.py flash` прошивает и программу, и пакет, `idf.py res-flash` — один пакет,
`idf.py app-flash` — одну программу. На компьютере вместо раздела каталог
сборки:

```sh
DGX_ROMFS_DIR=build/host_jc8012p4a1c/dgx_romfs ./build/host_jc8012p4a1c/hello.elf
```

**Зачем `dgx_ge_pack_fits`.** Программа знает картинки и скрипты по номерам из
того заголовка, с которым её собрали. Прошейте пакет, где на одну картинку
больше, а программу оставьте старой, и все номера после этой картинки будут
значить другое. Поэтому программа спрашивает, те ли в пакете имена, с которыми
она собрана. Если не те, ответ — `false`, а в логе будет

```text
the pack is of another build of the game: its names are 2c8d0276, the program's 2c8d0275
```

Продолжать игре тогда нельзя: можно сказать об этом на дисплее и остановиться.
Прошить надо и то и другое. Если же картинку только перерисовали или поправили
число в скрипте, имена остались прежними, и достаточно одного пакета.

## 7. Цикл работы

Работа над игрой идёт по кругу, и большая его часть обходится без платы.

1. **Правка данных.** Рисунок, скрипт, диалог, число игры, документ
   редактора — что угодно из раздела 1.
2. **Пакет.** Сборки делают его сами (раздел 4). Ошибка упаковщика видна
   сразу, с файлом и строкой (раздел 2.5).
3. **Компьютер.** `idf.py --preset host_cyd_s028r build` и `./build/host_cyd_s028r/mygame.elf`
   — посмотреть и поиграть: клавиши — кнопки, мышь — палец. Без человека —
   для проверки перед коммитом или для картинки — игру прогоняют
   драйверами SDL `dummy`, по сценарию клавиш и мыши, с концом через
   столько-то миллисекунд и снимком дисплея
   ([host-ru.md, раздел 7](host-ru.md#7-без-человека-проверка-и-картинка)).
   `examples/hello`, который секунду идёт вправо и дважды прыгает по A
   (пробелу), по сценарию `hops.script` из того раздела:

   ```
   $ SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy DGX_HOST_SCRIPT=hops.script DGX_HOST_QUIT_MS=3500 \
     DGX_HOST_SHOT=hello.ppm ./build/host_jc8012p4a1c/hello.elf
   I (…) hello: hops 0
   I (…) hello: a frame of 320x200, x4, on a display of 1280x800 of host; sound, a pointer, buttons
   I (…) hello: hops 1
   I (…) hello: hops 2
   ```

   Запущенный снова, он начинает с `hops 2`: NVS хранится в
   `build/host_jc8012p4a1c/flash.bin`. На собственной плате компьютера в движке, до
   jef-sure/boards, `mygame` со сценарием «A в 1200 мс, A в 1500 мс»
   писала:

   ```
   I mygame: a frame of 160x100, x2; walk_ms 3000; the font made for this scale
   I mygame: the talk is over: a walk
   I mygame: a stride, 1 so far, x 24
   I mygame: a stride, 2 so far, x 28
   I mygame: a stride, 3 so far, x 32
   I mygame: a stride, 4 so far, x 36
   I mygame: a stride, 5 so far, x 40
   ```

   Первое нажатие A показывает реплику целиком (она появлялась по буквам),
   второе закрывает разговор, и герой идёт. Время в игре настоящее, поэтому
   надёжнее проверять состояние (лог, NVS), чем сравнивать снимки бит в бит.
4. **Скрипты словами.** Скрипты на прежнем языке, `.anim`, пересказывает
   `tools/dgx_ge_explain.py` ([«Скрипты человеческим
   языком»](overview-ru.md#скрипты-человеческим-языком)). Tcl он не читает.
   Вот что он говорил о герое `mygame`, пока его скрипты были на `.anim`:

   ```
   $ python3 tools/dgx_ge_explain.py --lang ru anim/hero.anim
   ## HERO
   **Параметры:** `strides` — в начале 0

   ### Состояния

   - **stand**: 1 кадр HERO_STAND, 1000 мс; по кругу.
   - **walk**: «stride»: звук 0; 2 кадра HERO_STEP, HERO_STAND по 120 мс, шаг 2 вперёд; шаг 2 вперёд; strides += 1; сигнал игре 1; здесь можно прервать; повторяет с «stride».

   ### Переходы

   - `walk`: stand → walk, сразу
   - `stop`: walk → stand, в точке ветвления
   ```

   Несколько файлов сразу — и он скажет ещё, кто какое событие шлёт и кто на
   него отвечает. Как его звать, печатает `--help`.
5. **Плата.** `idf.py build flash monitor`. То, чего компьютер не покажет
   ([host-ru.md, раздел 8](host-ru.md#8-чего-компьютер-не-покажет-и-чего-у-него-пока-нет)),
   смотрят здесь: сколько RAM свободно (`idf.py size` — статическая память;
   кадр, сцена и актёры берутся из кучи при старте, поэтому полезно
   печатать `heap_caps_get_free_size` после настройки игры) и сколько
   стоит кадр (`esp_timer_get_time` вокруг `dgx_ge_scene_render`).

**Перевод.** `write_pot` даёт шаблон со всеми строками диалогов в их
контекстах (`msgctxt` — имя диалога). Он начинается заголовком с
кодировкой UTF-8, поэтому `msginit -i main/assets/mygame.pot -l ru -o
po/ru.po` сразу делает перевод в UTF-8; можно и любым другим инструментом
gettext или руками. Перевод может переставлять числа строки (`{volume}`),
но не может показать имя, которого в строке нет: такой перевод упаковщик
не пропустит (раздел 2.5). Скрипт пакета говорит
`pack.translate("po/ru.po")` до `add_dialog` (документ — `pack.language =
"ru"` до `add_sprites`), и строки пакета становятся русскими. Вместе со
строками меняются буквы, которые пакет печатает, а за ними — шрифты:
сборка делает их заново сама.

```
$ cat po/ru.po
msgctxt "hello"
msgid "Hello! I am going for a walk."
msgstr "Привет! Я иду гулять."
...
$ MYGAME_LANG=ru idf.py reconfigure build
mygame.pack: 1868 bytes
...
text: DejaVu Sans Book 20 px (10 pt x 2), 19 glyphs
$ cat main/assets/mygame.letters
 !.ГПЯвгдеийлортуья
```

Пакет получается на одном языке. Игра на двух языках — это два пакета или две
сборки. Два пакета в одной прошивке сделаны из одних и тех же скриптов и
диалогов и отличаются только текстами, поэтому заголовок у них одинаковый:
`main/CMakeLists.txt` встраивает оба, а `dgx_ge_params_of_pack` вызывает один
раз, с любым из заголовков. Два пакета с разными скриптами на Tcl в одной сборке
быть не могут, и второй вызов об этом скажет.

**Шрифты.** Игра заказывает шрифт размером в точках кадра
(`add_font("text", points=10)`); при масштабе 2 это 20 пикселей дисплея.
Начертание DGX выбирает из шрифтов компьютера по файлу правил игры:

```
source system
allow "DejaVu Sans" 8..
```

Правила, их язык и инструменты `pick` и `list` описаны в начале
`font2c/dgx_fonts.py` DGX. Каждая сборка пишет `fonts-used.txt`: какие
шрифты взяты и что их файлы говорят о лицензии. Можно ли их брать, решает
автор игры.

## 8. Если что-то пошло не так

**Пакет**

| Что видно | Почему | Что делать |
| --- | --- | --- |
| `ModuleNotFoundError: No module named 'dgx_ge_pack'` | скрипт пакета не нашёл инструменты движка | проверить путь к движку, который сборка передаёт скрипту (`GAME_ENGINE`) |
| `No module named 'PIL'` | `python3` без Pillow — часто это Python, который активировал ESP-IDF | `python3-pil` или `pip install Pillow` для системного `python3`; в CMake искать системный (раздел 4) |
| `ValueError: HERO.tcl:13: …` | ошибка в скрипте, в этой строке | [animation-ru.md, 16](animation-ru.md#16-если-что-то-не-так) |
| `ValueError: the scripts in Tcl need DGX 0.12.24 or newer, and … is older: …` или `ValueError: the DGX in … has no compiler of Tcl (tools/dgx_tclc_build.py): the scripts of kinds in Tcl need DGX 0.12.24 or newer` | DGX в этом каталоге старее, чем нужно движку для Tcl | взять DGX поновее (раздел 6.3) |
| `ValueError: the compiler of the scripts in Tcl cannot be kept in … (Permission denied): …` | упаковщик один раз собирает компилятор из DGX и хранит его в `~/.cache/dgx-ge`, а писать туда нельзя | назвать другой каталог: `XDG_CACHE_HOME=<каталог>` |
| `ValueError`, в котором назван `DGX_DIR` | упаковщик запущен вручную и не знает, где DGX | `DGX_DIR=<dgx> python3 tools/make_pack.py` |
| `ValueError: no fm-synthesizer beside the engine (…): FM_SYNTHESIZER_DIR says where it is; …` | в пакете есть звуки или музыка, а упаковщик запущен вручную или командой сборки и не знает, где fm-synthesizer | `FM_SYNTHESIZER_DIR=<fm-synthesizer> python3 tools/make_pack.py` (раздел 2.1; для команды сборки — раздел 4) |
| `AnimError`, `DialogError`, `ValueError` с файлом и строкой | ошибка в данных | раздел 2.5; обычно опечатка или ссылка на то, чего нет (или ещё нет: порядок вызовов, раздел 2.1) |
| `the pack could not be made (... tools/make_pack.py: see above)` | так `main/CMakeLists.txt` из раздела 4 передаёт отказ упаковщика | читать сообщение выше |
| `warning: ... is not in set ..., taken as ...` | цвет картинки не из её набора | поправить палитру картинки или набор |
| `warning: set SHIP: 3 colors of its pictures not in palette nes, each taken as the nearest; the farthest ...` | набор готовой палитры, а картинки нарисованы не только её цветами | расстояние меньше 5 глазу почти не видно, 20 и больше — уже другой цвет: его стоит перерисовать цветом палитры |
| `ValueError: set SHIP: no palette 'c64'; there are gameboy, nes, pico8` | палитры с таким именем нет ни в проекте, ни в движке | взять одну из названных или добавить её в `palettes` документа |

**Настройка и компиляция**

| Что видно | Почему | Что делать |
| --- | --- | --- |
| `#error "the actors of this pack keep N params, the build fewer (DGX_GE_ANIM_PARAMS): dgx_ge_params_of_pack(<this header>) in the game's main/CMakeLists.txt"` | сборка хранит меньше параметров, чем нужно пакету | `dgx_ge_params_of_pack` после `idf_component_register`; пакет — до чтения заголовка (раздел 4: `execute_process`), а не обычным правилом |
| `#error "the scripts of this pack are in Tcl, the build runs none: CONFIG_DGX_GE_TCL=y"` или такой же, где назван `CONFIG_DGX_GE_ANIM=y` | в пакете есть скрипты на языке, чья машина выключена | включить её (раздел 6.3) |
| `dgx_ge_params_of_pack(…): the pack has scripts in Tcl, and the configuration … is not read before project()` | вызов стоит в `CMakeLists.txt` проекта | перенести его в `main/CMakeLists.txt`, после `idf_component_register` |
| `dgx_ge_params_of_pack(…): … is told already, and a build has one pack with scripts in Tcl` | в одной сборке два пакета со скриптами на Tcl | один пакет на все скрипты; пакетам с одними скриптами на разных языках хватает одного вызова (раздел 7) |
| `<header>: no _ANIM_PARAMS (made by dgx_ge_pack.py with animations?)` | `dgx_ge_params_of_pack` на пакете без видов | игре без видов этот вызов не нужен |
| `'MYGAME_..._...' undeclared` | имя поменялось в данных | поправить код: заголовок следует за данными |
| `__component_get_property Function invoked with incorrect arguments` из `main/CMakeLists.txt` | в первом чтении компонентов ESP-IDF их свойства недоступны (например, `idf_component_get_property` ради каталога движка) | передавать каталог движка свойством сборки, как в разделе 6 |
| `dgx_ge_fonts(...): DGX 0.7.2 or later is needed` | DGX старее нужного | обновить DGX |
| `include could not find requested file: …/dgx_ge_di.cmake` | движка нет там, куда указывает `GAME_ENGINE`: ни каталога в `components/`, ни скачанного, или движок старее этого текста, когда платы были его собственные | `idf.py reconfigure`, чтобы менеджер компонентов скачал движок, или клон в `components/` (раздел 6.1) |
| `no sdkconfig.defaults.<плата> here: run board_select.py <плата> . of jef-sure/boards` | названной платы нет среди плат проекта | `board_select.py <плата> .` |
| `the board <плата> was asked for, but the configuration chose …` | `sdkconfig` в `build/<плата>` — другой платы, или сборка запущена не пресетом платы | удалить этот `sdkconfig`, собирать `idf.py --preset <плата> build` |

**Связывание**

| Что видно | Почему | Что делать |
| --- | --- | --- |
| ``undefined reference to `_binary_mygame_pack_start'`` | имя символа не то: оно делается из имени встроенного файла (`mygame.pack` → `_binary_mygame_pack_start`, `_end`), или файл не встроен | сверить `asm("...")` в коде с `dgx_ge_embed_pack` |
| нет функций DGX (`dgx_vscreen...`, драйвер дисплея) | DGX собирает только то, что включено в `sdkconfig`: сборка шла без файла платы | собирать пресетом платы (раздел 6.1), с `sdkconfig.defaults.<плата>`; после смены — удалить `sdkconfig` сборки |

**На плате или в окне**

| Что видно | Почему | Что делать |
| --- | --- | --- |
| `dgx_ge_scripts_open` возвращает `false`, в логе `scripts: …` | причина в той же строке: адрес пакета не кратен 4; переменные игры не открыты раньше скриптов; не хватило памяти | `dgx_ge_embed_pack` вместо `EMBED_FILES`; порядок вызовов («Скрипты», раздел 5); больший предел |
| `dgx_ge_kind` возвращает `NULL` | причина в логе: вид на Tcl, а у `kinds` нет скриптов (`kinds.scripts`); блоб — не вид или вид другой версии; виду нужно больше параметров, чем хранит сборка; или кончились места видов (`kinds: no place for the kind of blob N, the game said M kinds`) | номер `<P>_BLOB_<ВИД>`; параметры (выше); ёмкость `dgx_ge_kinds_init` — из констант игры |
| `dgx_ge_layout_actor_start` возвращает `false` | нет такого персонажа или вид не открывается | номер `<P>_SCENE_<СЦЕНА>_ACTOR_*`; как выше |
| актёр не виден | цвета его набора не отданы кадру; не тот слой или закрыт более поздним; элемент не добавлен между `dgx_ge_scene_actors_begin` и `dgx_ge_scene_render`; кадр `none` | обзор, часть 3, [«Если что-то пошло не так»](overview-ru.md#если-что-то-пошло-не-так) |
| актёр замер, в логе строка вроде `HERO.tcl:14: can't read "stesp": no such variable` | ошибка в его скрипте, в этой строке | [animation-ru.md, 16](animation-ru.md#16-если-что-то-не-так) |
| актёр стоит | событие, на которое у его текущего скрипта нет правила `on`, он не замечает; `dgx_ge_actor_advance` не зовётся; время не в миллисекундах; скрипт стоит в `hold` | посмотреть строки `on` этого скрипта (у `.anim` их покажет `tools/dgx_ge_explain.py`) |
| движение зависит от платы | решение принимается «в момент вызова», а не по событию | обзор, [«Время настоящее»](overview-ru.md#время-настоящее) |
| реплика обрезана `...` | текст не влез в место стиля | больше `place` у стиля, или `important` (длинное прокручивается) |
| памяти не хватает | кадр — ширина × высота байт и около 1,5 КБ сверх; декорация — 32 байта; актёр — около двухсот байт; запись мира — 28 байт | меньше кадр или ёмкости сцены (`dgx_ge_scene_create`), записи мира вместо актёров для того, чего не видно; на P4 — PSRAM |
| `A stack overflow in task main has been detected` или перезапуск, когда идёт скрипт | стека `app_main` не хватает скриптам на Tcl | `CONFIG_ESP_MAIN_TASK_STACK_SIZE=8192` (раздел 6.3) |
| прошивка падает при старте, на компьютере всё хорошо | стек задачи `app_main` на плате мал, на компьютере слово стека 8 байт и стек больше | большие массивы — `static` или из кучи ([host-ru.md, раздел 8](host-ru.md#8-чего-компьютер-не-покажет-и-чего-у-него-пока-нет)) |
| дисплей чёрный или прошивка не стартует на ESP32-P4 | прошивка собрана для другой ревизии чипа, чем у платы | `board_select.py --revision` ([2.17](overview-ru.md#217-плата)) |

Что может пойти не так на компьютере, перечислено отдельно:
[host-ru.md, раздел 10](host-ru.md#10-если-что-то-пошло-не-так).

## 9. Как проверен этот текст

По этому тексту с нуля, в пустом каталоге, собраны две маленькие игры на
движке из репозитория, DGX 0.8.0 и DGX-DI 0.1.2. Тогда платы были
собственные у движка, а компьютер собирался `make` через его `host.mk`;
вывод `mygame` в разделах 6 и 7 — оттуда. Скрипты в них были ещё на `.anim`.
Те же скрипты на Tcl собраны потом упаковщиком: размеры пакета, заголовок и
отказы скриптов в этом тексте — уже с ними. Сборка на jef-sure/boards
(разделы 4, 6, 7) проверена на `examples/hello` и на игре, которую из него
сделал `tools/dgx_ge_new.py`: для компьютера и CYD ESP-IDF 6.0.1 и 5.5.5,
для 4.3″, 7″ и 10″ — 6.0.1, на jef-sure/boards 0.0.4, `examples/hello` —
ещё раз на 0.0.5 (сценарий и NVS компьютера из раздела 7 — оттуда). На
jef-sure/boards 0.1.4 с DGX 0.11.0 и DGX-DI 0.1.6 (ESP-IDF 6.0.1)
`examples/hello` снова собран для четырёх плат и компьютера, а игра из
`tools/dgx_ge_new.py` — для компьютера и CYD; сценарий раздела 7 дал те же
прыжки. На самих платах они не запускались. Пример с
переводом (`MYGAME_LANG=ru idf.py reconfigure build`) после этого не
прогонялся. На jef-sure/boards 0.2.3 с DGX 0.12.8, dgx-ui 0.1.1 и DGX-DI
0.2.0 (ESP-IDF 6.0.1) `examples/hello` собран для четырёх плат и
компьютера; на платах не запускался, игра из `tools/dgx_ge_new.py` не
собиралась.

- Первая — по входу 2.1: скрипт пакета из раздела 2.1 (три картинки,
  вид с параметром, диалог со стилем и запрошенным шрифтом, звук,
  число игры), `main.c` из раздела 5, `Makefile` и CMake из разделов 4 и 6.
  Она собрана для компьютера и прогнана без окна (вывод — в разделе 7), с
  переводом на русский и без него, и собрана ESP-IDF 6.0.1 для CYD
  (раздел 6.1). Рост числа параметров с двух до трёх в обеих сборках
  проходит за один запуск: и `idf.py build`, и `make` с `GAME_PACK_MAKE`
  сами собирают пакет заново и всё с новым числом. `make clean` пакета не
  делает; упаковщик, который не нашёл движок, останавливает `make` с
  сообщением `the pack was not made`. Сборка для CYD — без предупреждений
  CMake.
- Вторая — по входам 2.2 и 2.3: документ из раздела 2.2 и скрипт, который
  даёт отсчёты звуку, названному документом, и добавляет цвет неба; сцена
  разложена через `dgx_ge_layout_*`, герой начинает там, где его поставил
  документ, и доходит до зоны выхода. Собрана для компьютера и прогнана без окна, и
  собрана для CYD.
- Отказы раздела 2.5 и сообщения раздела 8 о пути к движку, о `#error`
  параметров, о `__component_get_property` и о символе пакета получены на
  этих же играх; остальные строки раздела 8 взяты из кода движка и DGX.

На самой плате эти две игры не запускались: время кадра и свободная RAM
на CYD для них не измерены.
