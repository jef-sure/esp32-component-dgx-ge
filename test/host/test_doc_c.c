/*
 * The C of docs/overview-en.md that answers the scripts ("What the game does for its scripts"), as the document shows it:
 * the blocks marked <!-- c --> are taken out of its text into build/doc_c.h, compiled here and played with the kinds of
 * docs/animation-en.md: a question answered, actors that appear with params and go, a floor touched, a neighbour found.
 */
#include "test_tcl.h"

#include "dgx_ge_anim.h"
#include "dgx_ge_game.h"
#include "dgx_ge_mask.h"
#include "dgx_ge_pack.h"
#include "dgx_ge_pockets.h"
#include "dgx_ge_scripts.h"
#include "dgx_ge_tiles.h"

/* The numbers of the pack, read from the header the packer wrote, by the names of a game MYGAME. */
static char *header;

static int number(const char *name)
{
    char        line[96];
    snprintf(line, sizeof line, "#define K_%s ", name);
    const char *at = strstr(header, line);
    CHECK(at != NULL);
    if (!at) fprintf(stderr, "no K_%s in the header\n", name);
    return at ? atoi(at + strlen(line)) : 0;
}

#define MYGAME_BLOB_COIN        number("BLOB_COIN")
#define MYGAME_COIN_GAME_DANGER number("COIN_GAME_DANGER")

#include "doc_c.h"

enum { COLS = 20, ROWS = 8, CELL = 8, FLOOR = 6 };

static dgx_ge_actor_t *put(int place, const char *kind, const char *script, int x, int y)
{
    char name[64];
    snprintf(name, sizeof name, "BLOB_%s", kind);
    const dgx_ge_anim_t *anim = dgx_ge_kind(&kinds, number(name));
    snprintf(name, sizeof name, "%s_SCRIPT_%s", kind, script);
    CHECK(anim != NULL);
    if (!anim) exit(EXIT_FAILURE);
    dgx_ge_actor_start(&actors[place], anim, number(name), x, y, 0);
    actors[place].terrain = &ground;
    return &actors[place];
}

static void clear(void)
{
    for (int i = 0; i < ACTORS; i++) actors[i].anim = NULL, gone[i] = false, dgx_ge_collisions_remove(bodies, i);
}

/* [game danger]: a coin gives 10, and 40 more when more than two guards are about */
static void question(dgx_ge_vars_t *vars)
{
    for (int g = 2; g <= 3; g++) {
        vars->values[0] = 0;
        guards          = g;
        put(0, "COIN", "GOES", 50, 20);
        play(0);
        CHECK(vars->values[0] == (g > 2 ? 50 : 10));
        clear();
    }
    /* another kind numbers its questions itself: the same number of one that is no coin is not answered as a coin's */
    dgx_ge_actor_t *stone = put(0, "STONE", "FLIES", 50, 20);
    CHECK(answer(MYGAME_COIN_GAME_DANGER, stone, dgx_ge_expr_ask_ctx) == 0);
    clear();
}

/* a bomb throws three sparks, each with its own rise, and goes */
static void appearing(void)
{
    put(0, "BOMB", "BURSTS", 70, 30);
    play(60);
    int sparks = 0, rises = 0;
    for (int i = 1; i < ACTORS; i++) {
        if (!actors[i].anim) continue;
        sparks++, rises += actors[i].params[number("SPARK_PARAM_RISE")];
        CHECK(actors[i].script == number("SPARK_SCRIPT_FLIGHT") && actors[i].terrain == &ground);
        CHECK(dgx_ge_actor_x(&actors[i]) == 70 && dgx_ge_actor_y(&actors[i]) == 26);
    }
    CHECK(sparks == 3 && rises == 0 + 20 + 40);
    CHECK(actors[0].anim != NULL);
    play(300);
    CHECK(actors[0].anim == NULL);
    play(700);
    for (int i = 0; i < ACTORS; i++) CHECK(actors[i].anim == NULL);
}

/* a stone lands on the floor of tiles; a walker feels it under its feet, and its end */
static void touching(void)
{
    dgx_ge_actor_t *stone = put(0, "STONE", "FLIES", 10, 30);
    for (uint32_t t = 0; t <= 1000; t += 10) play(t);
    CHECK(stone->script == number("STONE_SCRIPT_LIES"));
    CHECK(dgx_ge_actor_y(stone) >= FLOOR * CELL - 1 && dgx_ge_actor_y(stone) <= FLOOR * CELL);
    clear();
    dgx_ge_actor_t *walker = put(0, "WALKER", "WALKS", 10, FLOOR * CELL - 1);
    for (uint32_t t = 0; t <= 300; t += 10) play(t);
    CHECK(walker->script == number("WALKER_SCRIPT_WALKS"));
    dgx_ge_actor_t *high = put(1, "WALKER", "FALLS", 10, 10);
    for (uint32_t t = 0; t <= 600; t += 10) play(t);
    CHECK(high->script != number("WALKER_SCRIPT_FALLS"));
    clear();
}

/* a wolf sees a weak sheep, not itself, not a strong one, not one too far */
static void sensing(void)
{
    const int far = number("WOLF_PARAM_FAR"), hp = number("SHEEP_PARAM_HP");
    for (int k = 0; k < 3; k++) {
        dgx_ge_actor_t *wolf  = put(0, "WOLF", "PROWLS", 10, 20);
        dgx_ge_actor_t *sheep = put(1, "SHEEP", "GRAZE", k == 2 ? 140 : 60, 20);
        sheep->params[hp]     = k == 1 ? 3 : 1;
        for (uint32_t t = 0; t <= 400; t += 10) play(t);
        CHECK((wolf->script == number("WOLF_SCRIPT_CHASES")) == (k == 0));
        CHECK((wolf->params[far] >= 0) == (k == 0));
        clear();
    }
}

int main(int argc, char **argv)
{
    char                    path[512];
    size_t                  size;
    static dgx_tcl_t        tcl;
    static dgx_tcl_memory_t memory;
    static uint16_t         cells[ROWS * COLS];
    dgx_ge_scripts_t        scripts;
    dgx_ge_tileset_t        tiles;
    dgx_ge_vars_t           vars;

    if (argc < 2) return fprintf(stderr, "usage: %s <directory of the packs of the documents>\n", argv[0]), EXIT_FAILURE;
    snprintf(path, sizeof path, "%s/animation_en_pack.h", argv[1]);
    uint8_t *text = read_file(path, &size);
    header        = calloc(1, size + 1);
    if (!text || !header) return EXIT_FAILURE;
    memcpy(header, text, size);
    free(text);
    snprintf(path, sizeof path, "%s/animation_en.pack", argv[1]);
    uint8_t *data = read_file(path, &size);
    CHECK(data && dgx_ge_pack_open(&pack, data, size));

    const uint8_t *blob = dgx_ge_pack_blob(&pack, number("BLOB_VARIABLES"), &size);
    CHECK(dgx_ge_vars_open(&vars, blob, size));
    dgx_ge_game_vars = &vars;
    memory           = (dgx_tcl_memory_t)DGX_TCL_MEMORY_HEAP(256 * 1024);
    CHECK(dgx_tcl_init(&tcl, &(dgx_tcl_config_t){.memory = &memory, .error = on_error}) == DGX_TCL_OK);
    CHECK(dgx_ge_scripts_load(&scripts, &tcl, &pack, number("BLOB_SCRIPTS"), &vars));
    CHECK(dgx_ge_kinds_init(&kinds, &pack, 64));
    kinds.scripts = &scripts;

    blob = dgx_ge_pack_blob(&pack, number("BLOB_GROUND"), &size);
    CHECK(dgx_ge_tileset_open(&tiles, &pack, blob, size));
    for (int i = FLOOR * COLS; i < ROWS * COLS; i++) cells[i] = 1;
    grid   = (dgx_ge_grid_t){.tileset = &tiles, .cells = cells, .cols = COLS, .rows = ROWS};
    bodies = dgx_ge_collisions_create(ACTORS, 4);
    CHECK(bodies != NULL);

    begin();
    question(&vars);
    appearing();
    touching();
    sensing();
    CHECK(errors == 0);

    dgx_ge_collisions_destroy(&bodies);
    dgx_ge_tileset_close(&tiles);
    dgx_ge_kinds_free(&kinds);
    dgx_ge_scripts_close(&scripts);
    dgx_tcl_deinit(&tcl);
    dgx_ge_vars_free(&vars);
    free(header);
    free(data);
    CHECK_DONE();
}
