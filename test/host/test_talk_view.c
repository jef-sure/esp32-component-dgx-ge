/*
 * A talk shown by a tree of dgx-ui over the frame: its style from the pack (or the default one), its place, frame,
 * name and line, the answers in rows on the bar of the chosen one, the box of them scrolling; the line's time from its
 * style, seen once its letters came; what a finger does told back to the talk; the tree on the display, composed over
 * the frame by its bands; a field edited by the keyboard on the display (dgx_ge_talk_keyboard, when DGX-DI is found).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "check.h"
#include "pack_scripts.h"
#include "dgx_ge_pockets.h"
#include "dgx_ge_talk_view.h"
#include "dgx_vscreen.h"
#include "fonts/TerminusTTFMedium12.h"
#include "fonts/font0ss.h"
#include "test_pack.h"
#if TEST_DI
#include "dgx_di_keyboard.h"
#include "dgx_ge_input_di.h"
#endif

static uint8_t *read_file(const char *path, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    *size = (size_t)ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *data = malloc(*size);
    if (data && fread(data, 1, *size, f) != *size) free(data), data = NULL;
    fclose(f);
    return data;
}

/* What the view's widgets are, by their tags (as dgx_ge_talk_view.c tags them): the line, an answer's text, control, field, the box. */
enum { ROLE_NONE, ROLE_LINE, ROLE_TEXT, ROLE_CONTROL, ROLE_FIELD, ROLE_BOX }; /* 0: a widget of no role (the frame, the portrait, the name) */

/* The node of a widget of the view by its role and answer; NULL when there is none. */
static const dgx_ui_node_t *node_of(const dgx_ge_talk_view_t *v, int role, int answer)
{
    const int i = dgx_ui_find(&v->ui, 0, answer << 3 | role);
    return i >= 0 ? dgx_ui_node(&v->ui, i) : NULL;
}

static dgx_ge_rect_t rect_of(const dgx_ui_node_t *n)
{
    return n ? dgx_ge_rect(n->x, n->y, n->w, n->h) : dgx_ge_rect(0, 0, 0, 0);
}

/* A frame of the game: the talk played, shown over the scene, the frame sent to the display. */
static void tick(dgx_ge_talk_view_t *v, dgx_ge_talk_t *t, const dgx_ge_strings_t *strings, dgx_ge_scene_t *scene, uint32_t now_ms)
{
    dgx_ge_talk_view_play(v, t, strings, now_ms, now_ms);
    dgx_ge_talk_view_show(v, t, scene);
    dgx_ge_frame_present(v->frame);
}

/* A finger down and up at a pixel of the display, given to the view. */
static void tap(dgx_ge_talk_view_t *v, dgx_ge_talk_t *t, int x, int y, uint32_t now_ms)
{
    dgx_ge_talk_view_pointer(v, t, &(dgx_ge_pointer_t){.x = (int16_t)x, .y = (int16_t)y, .down = true, .pressed = true}, now_ms, now_ms);
    dgx_ge_talk_view_pointer(v, t, &(dgx_ge_pointer_t){.x = (int16_t)x, .y = (int16_t)y, .released = true}, now_ms + 50, now_ms + 50);
}

/* The color of a pixel of the display as the frame's palette gives an index of it. */
static bool pixel_is(const dgx_screen_t *display, int x, int y, const dgx_ge_frame_t *frame, int index)
{
    return dgx_get_pixel((dgx_screen_t *)display, x, y) == frame->lut[index];
}

/* Pixels of a rectangle of the display of a color of the palette. */
static int pixels_of(const dgx_screen_t *display, dgx_ge_rect_t r, const dgx_ge_frame_t *frame, int index)
{
    int n = 0;
    for (int y = r.y; y < r.y + r.h; ++y)
        for (int x = r.x; x < r.x + r.w; ++x) n += pixel_is(display, x, y, frame, index);
    return n;
}

int main(int argc, char **argv)
{
    size_t   size = 0;
    uint8_t *data = read_file(argc > 1 ? argv[1] : "build/test.pack", &size);
    dgx_ge_pack_t pack;
    CHECK(data && dgx_ge_pack_open(&pack, data, size));
    open_pack_scripts(&pack, TEST_BLOB_SCRIPTS, TEST_BLOB_VARIABLES);
    size_t           n, styles_size;
    dgx_ge_strings_t strings;
    dgx_ge_dialog_t  post;
    const uint8_t   *styles = dgx_ge_pack_blob(&pack, TEST_BLOB_STYLES, &styles_size);
    const uint8_t   *texts  = dgx_ge_pack_blob(&pack, TEST_BLOB_STRINGS, &n);
    CHECK(styles && dgx_ge_strings_open(&strings, texts, n));
    const uint8_t *blob = dgx_ge_pack_blob(&pack, TEST_BLOB_POST, &n);
    CHECK(open_dialog(&post, blob, n));

    /* the styles: talk as made, alert named and never made (the default) */
    dgx_ge_style_t s, d;
    dgx_ge_style_of(styles, styles_size, TEST_STYLE_TALK, &s);
    dgx_ge_style_default(&d);
    CHECK(s.frame == 1 && s.x == 10 && s.y == -10 && s.w == 200 && s.h == 43 && s.scale_max == 2 && s.wait_ms == 4000 && s.border_width == 2);
    CHECK(s.show_name && s.appear == 1 && s.letter_ms == 20 && s.name[0] == 255 && s.align == DGX_GE_ALIGN_MIDDLE); /* one byte, both */
    CHECK(s.font == TEST_FONT_TERMINUSTTFMEDIUM12 && s.fill[2] == 80 && s.border[0] == 255 && s.bar[1] == 128 && s.pad[0] == 2);
    dgx_ge_style_of(styles, styles_size, TEST_STYLE_ALERT, &s);
    CHECK(!memcmp(&s, &d, sizeof s));
    dgx_ge_style_of(NULL, 0, 0, &s);
    CHECK(!memcmp(&s, &d, sizeof s));
    /* not a blob of styles (no "DGST", another version): the default */
    uint8_t wrong[8 + DGX_GE_STYLE_BYTES];
    memcpy(wrong, styles, sizeof wrong);
    wrong[0] = 'X';
    dgx_ge_style_of(wrong, sizeof wrong, TEST_STYLE_TALK, &s);
    CHECK(!memcmp(&s, &d, sizeof s));
    memcpy(wrong, styles, sizeof wrong);
    wrong[4] = 2;
    dgx_ge_style_of(wrong, sizeof wrong, TEST_STYLE_TALK, &s);
    CHECK(!memcmp(&s, &d, sizeof s));

    dgx_screen_t     *display = dgx_vscreen_init(320, 200, 16, DgxScreenRGB);
    dgx_ge_frame_t   *frame   = dgx_ge_frame_create(display, 0, 0, 320, 200);
    dgx_ge_scene_t   *scene   = dgx_ge_scene_create(frame, 2, 8, 16);
    const dgx_font_t *fonts[] = {&TerminusTTFMedium12, &font0ss};
    const bool        made[]  = {true, true};
    dgx_ge_talk_view_t v;
    dgx_ge_talk_view_init(&v, styles, styles_size, frame, fonts, 2);
    CHECK(dgx_ge_talk_view_field_font(&v) == NULL); /* no style played yet */
    dgx_ge_talk_view_fonts(&v, made);

    /* the kid has knives: two answers to choose from */
    dgx_ge_kinds_t kinds;
    CHECK(dgx_ge_kinds_init(&kinds, &pack, 16));
    kinds.scripts = &pack_scripts;
    dgx_ge_actor_t kid;
    dgx_ge_actor_start(&kid, dgx_ge_kind(&kinds, TEST_BLOB_CARRIER), 0, 0, 0, 0);
    kid.pockets = dgx_ge_pockets_create(&kinds, 3, 0);
    dgx_ge_pockets_put(kid.pockets, &(dgx_ge_pocket_t){.kind = TEST_BLOB_KNIFE}, 3);
    dgx_ge_actor_t *const cast[3] = {NULL, &kid, NULL};

    /*
     * The first line of post in the style talk: the tree over the frame, its root where the style says (10 from the left,
     * 10 from the bottom, 200 x 43), the border, the fill inside it; the name in its color above the line.
     */
    dgx_ge_talk_t t;
    dgx_ge_talk_start(&t, &post, &(dgx_ge_cast_t){.roles = cast}, TEST_STYLE_TALK, 0, 0, NULL, NULL);
    tick(&v, &t, &strings, scene, 0);
    CHECK(frame->ui == &v.ui && v.shown);
    const dgx_ui_node_t *root = dgx_ui_node(&v.ui, 0);
    CHECK(dgx_ge_rect_equal(rect_of(root), dgx_ge_rect(10, 200 - 10 - 43, 200, 43)));
    CHECK(pixel_is(display, 10, 147, frame, v.colors[1]) && pixel_is(display, 11, 189, frame, v.colors[1]));      /* the border, 2 wide */
    CHECK(pixel_is(display, 12, 149, frame, v.colors[0]) && pixel_is(display, 207, 187, frame, v.colors[0]));     /* the fill in it */
    CHECK(pixel_is(display, 9, 147, frame, 0) && pixel_is(display, 210, 190, frame, 0));                           /* the frame around it */
    const dgx_ui_node_t *name = dgx_ui_node(&v.ui, v.w_name), *line = node_of(&v, ROLE_LINE, 0);
    CHECK(name && !(name->state.bits & DGX_UI_HIDDEN) && name->y == 149 && !strcmp(v.name_box.buf, "Guard"));
    CHECK(line && line->y == 149 + 13 && line->x == 12 && line->w == 196 && !strcmp(v.line_box.buf, "Halt! Who goes there?"));
    CHECK(pixels_of(display, rect_of(name), frame, v.colors[4]) > 10); /* the name written in its color */
    /* letter by letter: still coming; a button shows all of it, and does not go on */
    CHECK(dgx_ui_text_state(&v.ui, v.w_line) & DGX_UI_TEXT_COMING);
    tick(&v, &t, &strings, scene, 20);
    const uint16_t first = t.at;
    dgx_ge_talk_view_event(&v, &t, DGX_GE_UI_ACTIVATE, 30, 30);
    tick(&v, &t, &strings, scene, 30);
    CHECK(t.at == first && !(dgx_ui_text_state(&v.ui, v.w_line) & DGX_UI_TEXT_COMING) && (dgx_ui_text_state(&v.ui, v.w_line) & DGX_UI_TEXT_SEEN));
    CHECK(pixels_of(display, rect_of(line), frame, v.colors[2]) > 50); /* written, in the text's color */
    CHECK(t.wait_ms == 4000);                                          /* no time of its own: the style's */
    /* its time from the style: on by itself 4 s after it is seen, counted from the frame that drew it whole (30) */
    tick(&v, &t, &strings, scene, 40);
    tick(&v, &t, &strings, scene, 4029);
    CHECK(t.at == first);
    tick(&v, &t, &strings, scene, 4030);
    CHECK(t.at != first);
    tick(&v, &t, &strings, scene, 4040); /* the next line laid */
    CHECK(t.at != first && t.state == DGX_GE_TALK_SAYING && !strcmp(v.line_box.buf, "Read this."));
    /* a tap on the line (shown whole first: an important line scrolls, and fits here): on */
    dgx_ge_talk_view_event(&v, &t, DGX_GE_UI_ACTIVATE, 4130, 4130);
    tick(&v, &t, &strings, scene, 4140);
    const uint16_t second = t.at;
    line = node_of(&v, ROLE_LINE, 0);
    tap(&v, &t, line->x + 5, line->y + 3, 4150);
    tick(&v, &t, &strings, scene, 4200);
    CHECK(t.at != second && t.state == DGX_GE_TALK_CHOOSING);

    /*
     * The answers: a row each in the box that scrolls, the chosen one on the bar; the line hidden. Two shown (the kid
     * has three knives, not six). The keys move the bar; a tap on an answer's text chooses and takes it.
     */
    CHECK(v.row_count == 2 && (node_of(&v, ROLE_LINE, 0)->state.bits & DGX_UI_HIDDEN));
    const dgx_ui_node_t *box = dgx_ui_node(&v.ui, v.w_answers), *a0 = node_of(&v, ROLE_TEXT, 0), *a1 = node_of(&v, ROLE_TEXT, 1);
    CHECK(box && !(box->state.bits & DGX_UI_HIDDEN) && a0 && a1 && a1->y > a0->y && a0->y == box->y);
    CHECK(v.rows[0].row.look == &v.chosen_look && v.rows[1].row.look == &v.row_look);
    const dgx_ge_rect_t r0 = rect_of(dgx_ui_node(&v.ui, v.rows[0].w_row)), r1 = rect_of(dgx_ui_node(&v.ui, v.rows[1].w_row));
    CHECK(pixels_of(display, r0, frame, v.colors[3]) > r0.w * r0.h / 2 && pixels_of(display, r1, frame, v.colors[3]) == 0); /* the bar under the first */
    /* the bar from the frame's border (inside it), the answer's text where the line's stands, the indent under the bar */
    {
        const dgx_ui_node_t *root = dgx_ui_node(&v.ui, 0), *line0 = dgx_ui_node(&v.ui, v.w_line);
        const int            bw   = v.style.frame ? v.style.border_width : 0;
        CHECK(root && line0 && r0.x == root->x + bw * v.ui.unit && a0->x == line0->x); /* this style: its text at its border */
        CHECK(pixels_of(display, dgx_ge_rect(r0.x, r0.y, a0->x - r0.x, r0.h), frame, v.colors[3]) == (a0->x - r0.x) * r0.h);
    }
    dgx_ge_talk_view_event(&v, &t, DGX_GE_UI_NEXT, 4300, 4300);
    tick(&v, &t, &strings, scene, 4300);
    CHECK(t.pick == 1 && v.rows[1].row.look == &v.chosen_look && v.rows[0].row.look == &v.row_look);
    CHECK(pixels_of(display, r1, frame, v.colors[3]) > r1.w * r1.h / 2 && pixels_of(display, r0, frame, v.colors[3]) == 0); /* the bar moved, its indent too */
    a0 = node_of(&v, ROLE_TEXT, 0);
    tap(&v, &t, a0->x + 3, a0->y + 3, 4400);
    CHECK(t.state == DGX_GE_TALK_SAYING); /* "A friend." taken: on to friend, a line in the default style */
    tick(&v, &t, &strings, scene, 4500);
    CHECK(dgx_ge_rect_equal(rect_of(dgx_ui_node(&v.ui, 0)), dgx_ge_rect(4, 200 - 4 - 44, 312, 44)) && !strcmp(v.line_box.buf, "You may pass."));
    /* over: the tree taken from the frame, the frame's own pixels where it lay */
    t.state = DGX_GE_TALK_OVER;
    tick(&v, &t, &strings, scene, 4600);
    CHECK(frame->ui == NULL && !v.shown && pixel_is(display, 4, 200 - 4 - 44, frame, 0) && pixel_is(display, 100, 180, frame, 0));

    /*
     * Answers longer than a line, more than the box holds: each in as many lines as it takes (the rows as high), the box
     * scrolling; the keys bring the chosen one into view; a finger dragging them up takes the chosen one along to the
     * first seen whole.
     */
    {
        dgx_ge_dialog_t many;
        blob = dgx_ge_pack_blob(&pack, TEST_BLOB_MANY, &n);
        CHECK(blob && open_dialog(&many, blob, n));
        dgx_ge_talk_start(&t, &many, &(dgx_ge_cast_t){.roles = (dgx_ge_actor_t *const[1]){&kid}}, TEST_STYLE_TALK, 0, 0, NULL, NULL);
        tick(&v, &t, &strings, scene, 0);
        tick(&v, &t, &strings, scene, 10);
        box = dgx_ui_node(&v.ui, v.w_answers);
        const int lh = dgx_ui_variant_line(&v.ui, &v.variants[v.variant_count - 1]);
        CHECK(v.row_count == 3 && t.state == DGX_GE_TALK_CHOOSING);
        for (int a = 0; a < 3; ++a) {
            const dgx_ui_node_t *row = dgx_ui_node(&v.ui, v.rows[a].w_row);
            CHECK(v.rows[a].box.lines >= 3 && row->h == v.rows[a].box.lines * lh); /* 40 words: lines of their own, all of them */
        }
        CHECK(v.scroll == 0);
        dgx_ge_talk_view_event(&v, &t, DGX_GE_UI_NEXT, 20, 20);
        tick(&v, &t, &strings, scene, 20);
        const dgx_ui_node_t *row1 = dgx_ui_node(&v.ui, v.rows[1].w_row);
        box = dgx_ui_node(&v.ui, v.w_answers);
        CHECK(t.pick == 1 && v.scroll > 0 && row1->y >= box->y); /* brought into view */
        dgx_ge_talk_view_event(&v, &t, DGX_GE_UI_NEXT, 30, 30);
        tick(&v, &t, &strings, scene, 30);
        const int32_t at_last = v.scroll;
        CHECK(t.pick == 2 && at_last > 0);
        /* a finger drags the answers down (the window up): the chosen one, gone out of view below, moved up to the nearest seen */
        const int x = box->x + 10, y0 = box->y + 2;
        dgx_ge_talk_view_pointer(&v, &t, &(dgx_ge_pointer_t){.x = (int16_t)x, .y = (int16_t)y0, .down = true, .pressed = true}, 40, 40);
        for (int k = 1; k <= 8; ++k)
            dgx_ge_talk_view_pointer(&v, &t, &(dgx_ge_pointer_t){.x = (int16_t)x, .y = (int16_t)(y0 + k * 8), .down = true}, 40 + k * 10, 40 + k * 10);
        dgx_ge_talk_view_pointer(&v, &t, &(dgx_ge_pointer_t){.x = (int16_t)x, .y = (int16_t)(y0 + 64), .released = true}, 140, 140);
        tick(&v, &t, &strings, scene, 150);
        CHECK(v.scroll < at_last && t.pick < 2 && t.state == DGX_GE_TALK_CHOOSING); /* scrolled, nothing taken */
        const dgx_ui_node_t *chosen = dgx_ui_node(&v.ui, v.rows[t.pick].w_row);
        box = dgx_ui_node(&v.ui, v.w_answers);
        CHECK(chosen->y < box->y + box->h && chosen->y + chosen->h > box->y && v.rows[t.pick].row.look == &v.chosen_look); /* seen */
        t.state = DGX_GE_TALK_OVER;
        tick(&v, &t, &strings, scene, 200);
    }


    /*
     * A page of settings in the default style (along the bottom, the frame's width less 8): the pictures of the controls
     * at the right of their answers, by their values, in the colors of their sets; a switch flipped by a tap on it, a
     * slider moved by the finger's way across it (its width the whole range), the talk told more and less until it is
     * there; a control that shows another answer laid anew, as many as there are.
     */
    dgx_ge_talk_view_free(&v);
    dgx_ge_talk_view_init(&v, NULL, 0, frame, fonts, 2);
    dgx_ge_talk_view_fonts(&v, made);
    dgx_ge_dialog_t page;
    blob = dgx_ge_pack_blob(&pack, TEST_BLOB_PAGE, &n);
    CHECK(blob && open_dialog(&page, blob, n));
    dgx_ge_actor_t settings;
    dgx_ge_actor_start(&settings, dgx_ge_kind(&kinds, TEST_BLOB_SETTINGS), 0, 0, 0, 0);
    /* a map of the 15 values of a 4-bit picture (value p its entry p - 1) to colors of the frame of their own, past those the styles take */
    static const uint8_t hero_map[15] = {200, 201, 202, 203, 204, 205, 206, 207, 208, 209, 210, 211, 212, 213, 214}, wide_map[255] = {0};
    for (int i = 0; i < 15; ++i) dgx_ge_frame_set_color(frame, (uint8_t)(200 + i), (uint8_t)(16 * i + 15), (uint8_t)(255 - 16 * i), 128);
    const uint8_t *const maps[2] = {hero_map, wide_map};
    dgx_ge_talk_view_pictures(&v, &pack, maps);
    dgx_ge_talk_start(&t, &page, &(dgx_ge_cast_t){.game = &settings, .kinds = &kinds}, 0, 0, 0, NULL, NULL);
    tick(&v, &t, &strings, scene, 0);
    tick(&v, &t, &strings, scene, 10);
    CHECK(dgx_ge_rect_equal(rect_of(dgx_ui_node(&v.ui, 0)), dgx_ge_rect(4, 200 - 4 - 44, 312, 44)));
    CHECK(v.row_count == 4); /* sound, volume, quiet, back: loud not shown at volume 2 */
    CHECK(v.rows[0].image_id == TEST_IMG_FOUR && v.rows[1].image_id == TEST_IMG_EIGHT && v.rows[2].image_id == TEST_IMG_FOUR && v.rows[3].w_control < 0);
    CHECK(v.rows[0].control.kind == DGX_UI_SWITCH && v.rows[1].control.kind == DGX_UI_SLIDER && (v.rows[1].control.flags & DGX_UI_RELATIVE));
    CHECK(v.rows[0].picture.map == hero_map && v.rows[1].picture.map == wide_map && v.rows[0].picture.scale == 1);
    const dgx_ui_node_t *sw = node_of(&v, ROLE_CONTROL, 0), *sl = node_of(&v, ROLE_CONTROL, 1), *text0 = node_of(&v, ROLE_TEXT, 0);
    const dgx_ui_node_t *row0 = dgx_ui_node(&v.ui, v.rows[0].w_row), *answers = dgx_ui_node(&v.ui, v.w_answers);
    /* at the right of its text, as tall as its row: its picture in the middle, on the text's line */
    CHECK(sw && sw->w == v.rows[0].image.width && sw->h == row0->h && sw->y == row0->y && sw->x > text0->x + text0->w - 1);
    CHECK(pixels_of(display, rect_of(sw), frame, v.colors[3]) > 0); /* the bar under the answer chosen around its picture too */
    /* the rows short of the scroll bar by 2 points (5 of the bar), the box as many whole lines as it holds */
    CHECK(answers->x + answers->w - (row0->x + row0->w) == 5 + 1 && answers->h % row0->h == 0 && answers->h >= 2 * row0->h);
    CHECK(answers->x + answers->w - (sw->x + sw->w) == 5 + 2); /* the bar a point short of the scroll bar, the switch two */
    /* the default style: its text 6 in, its border 1: the row from inside the border, the text 5 further, the bar under it all */
    {
        const dgx_ui_node_t *root = dgx_ui_node(&v.ui, 0), *text0 = node_of(&v, ROLE_TEXT, 0);
        CHECK(v.indent == 5 && row0->x == root->x + 1 && text0 && text0->x == row0->x + 5);
        CHECK(pixels_of(display, dgx_ge_rect(row0->x, row0->y, 5, row0->h), frame, v.colors[3]) == 5 * row0->h);
    }
    CHECK(pixel_is(display, row0->x + row0->w, row0->y, frame, v.colors[0])); /* no bar past the row */
    /* the switch tapped: sound off, its picture the one of 0 */
    tap(&v, &t, sw->x + sw->w / 2, sw->y + sw->h / 2, 100);
    tick(&v, &t, &strings, scene, 200);
    CHECK(pack_vars.values[TEST_GAME_VAR_SOUND] == 0 && t.pick == 0 && v.rows[0].image_id == TEST_IMG_ONE && t.state == DGX_GE_TALK_CHOOSING);
    /* the slider dragged its whole width to the right: volume 3 (its most), and loud shown before it */
    sl = node_of(&v, ROLE_CONTROL, 1);
    CHECK(sl != NULL);
    if (sl) {
        const int x0 = sl->x + 1, y = sl->y + sl->h / 2;
        dgx_ge_talk_view_pointer(&v, &t, &(dgx_ge_pointer_t){.x = (int16_t)x0, .y = (int16_t)y, .down = true, .pressed = true}, 300, 300);
        for (int k = 1; k <= 4; ++k)
            dgx_ge_talk_view_pointer(&v, &t, &(dgx_ge_pointer_t){.x = (int16_t)(x0 + k * sl->w), .y = (int16_t)y, .down = true}, 300 + k * 20, 300 + k * 20);
        dgx_ge_talk_view_pointer(&v, &t, &(dgx_ge_pointer_t){.x = (int16_t)(x0 + 4 * sl->w), .y = (int16_t)y, .released = true}, 400, 400);
    }
    tick(&v, &t, &strings, scene, 410);
    CHECK(pack_vars.values[TEST_GAME_VAR_VOLUME] == 3 && t.pick == 2 && t.state == DGX_GE_TALK_CHOOSING); /* the slider: third now, loud before it */
    CHECK(v.row_count == 5 && v.rows[1].w_control < 0 && v.rows[2].image_id == TEST_IMG_EIGHT && v.rows[2].value == 3); /* loud, then the slider */
    t.state = DGX_GE_TALK_OVER;
    tick(&v, &t, &strings, scene, 500);

    /* the slider dragged slowly, the talk shown at every step of it: its rows stay, so the finger keeps it all the way */
    pack_vars.values[TEST_GAME_VAR_VOLUME] = 0;
    dgx_ge_talk_start(&t, &page, &(dgx_ge_cast_t){.game = &settings, .kinds = &kinds}, 0, 600, 600, NULL, NULL);
    tick(&v, &t, &strings, scene, 600);
    tick(&v, &t, &strings, scene, 610);
    sl = node_of(&v, ROLE_CONTROL, 1);
    CHECK(sl != NULL);
    if (sl) {
        const struct dgx_ge_talk_answer *rows = v.rows;
        const int                        x0 = sl->x + 1, y = sl->y + sl->h / 2, w = sl->w;
        dgx_ge_talk_view_pointer(&v, &t, &(dgx_ge_pointer_t){.x = (int16_t)x0, .y = (int16_t)y, .down = true, .pressed = true}, 620, 620);
        for (int k = 1; k <= 12; ++k) {
            dgx_ge_talk_view_pointer(&v, &t, &(dgx_ge_pointer_t){.x = (int16_t)(x0 + k * w / 4), .y = (int16_t)y, .down = true}, 620 + k * 10, 620 + k * 10);
            tick(&v, &t, &strings, scene, 620 + k * 10);
            if (pack_vars.values[TEST_GAME_VAR_VOLUME] == 2) break;
        }
        CHECK(pack_vars.values[TEST_GAME_VAR_VOLUME] == 2 && t.changes == 2 && v.rows == rows && v.rows[1].value == 2);
        dgx_ge_talk_view_pointer(&v, &t, &(dgx_ge_pointer_t){.x = (int16_t)x0, .y = (int16_t)y, .released = true}, 800, 800);
    }
    /* two events of one frame: both are heard */
    pack_vars.values[TEST_GAME_VAR_VOLUME] = 0;
    dgx_ge_talk_start(&t, &page, &(dgx_ge_cast_t){.game = &settings, .kinds = &kinds}, 0, 900, 900, NULL, NULL);
    tick(&v, &t, &strings, scene, 900);
    dgx_ge_talk_view_event(&v, &t, DGX_GE_UI_NEXT, 910, 910);
    dgx_ge_talk_view_event(&v, &t, DGX_GE_UI_MORE, 910, 910);
    dgx_ge_talk_view_event(&v, &t, DGX_GE_UI_MORE, 910, 910);
    CHECK(pack_vars.values[TEST_GAME_VAR_VOLUME] == 2 && t.pick == 1);
    /* a value that shows another answer for one, as many as before: its text */
    {
        dgx_ge_dialog_t loud;
        blob = dgx_ge_pack_blob(&pack, TEST_BLOB_LOUD, &n);
        CHECK(blob && open_dialog(&loud, blob, n));
        dgx_ge_talk_start(&t, &loud, &(dgx_ge_cast_t){.game = &settings, .kinds = &kinds}, 0, 1000, 1000, NULL, NULL);
        tick(&v, &t, &strings, scene, 1000);
        CHECK(v.row_count == 2 && !strcmp(v.rows[1].box.buf, "Fine."));
        dgx_ge_talk_view_event(&v, &t, DGX_GE_UI_MORE, 1010, 1010);
        tick(&v, &t, &strings, scene, 1010);
        CHECK(pack_vars.values[TEST_GAME_VAR_VOLUME] == 3 && v.row_count == 2 && !strcmp(v.rows[1].box.buf, "Too loud.") && t.pick == 0);
    }
    t.state = DGX_GE_TALK_OVER;
    tick(&v, &t, &strings, scene, 1100);

    /*
     * Text fields of the game: a field at the right of its answer, half the text's width, its text in it; activate edits
     * it, the caret in it: typed at the end while it holds it (whole characters of UTF-8), erased a character at a time;
     * done, the text in the game's field and the talk's changes counted; cancelled, as it was; a tap away from it is
     * done. The talk takes no events meanwhile.
     */
    {
        dgx_ge_dialog_t names;
        blob = dgx_ge_pack_blob(&pack, TEST_BLOB_NAMES, &n);
        CHECK(blob && open_dialog(&names, blob, n));
        char                 name[TEST_FIELD_NAME_SIZE] = "ab", motto[TEST_FIELD_MOTTO_SIZE] = "";
        const dgx_ge_field_t fields[TEST_FIELD_COUNT]   = {[TEST_FIELD_NAME] = {name, sizeof name}, [TEST_FIELD_MOTTO] = {motto, sizeof motto}};
        dgx_ge_talk_t        tn;
        dgx_ge_talk_start(&tn, &names, &(dgx_ge_cast_t){.game = &settings, .kinds = &kinds, .fields = fields, .field_count = TEST_FIELD_COUNT}, 0, 0, 0, NULL, NULL);
        tick(&v, &tn, &strings, scene, 0);
        tick(&v, &tn, &strings, scene, 10);
        CHECK(v.row_count == 3 && v.rows[0].is_field && v.rows[1].is_field && !v.rows[2].is_field && !strcmp(v.rows[0].field, "ab"));
        const dgx_ui_node_t *f0 = node_of(&v, ROLE_FIELD, 0), *tx0 = node_of(&v, ROLE_TEXT, 0);
        CHECK(f0 && f0->x >= tx0->x + tx0->w && pixels_of(display, rect_of(f0), frame, v.colors[5]) > 0); /* its paper the track's color */
        CHECK(!dgx_ge_talk_view_editing(&v, &tn, NULL));
        /* the font of its fields, for a keyboard on the display: the style's smallest */
        CHECK(dgx_ge_talk_view_field_font(&v) && dgx_ge_talk_view_field_font(&v) == v.variants[v.variant_count - 1].font);
        /* activate on the name: edited, the field focused (its caret) */
        dgx_ge_talk_view_event(&v, &tn, DGX_GE_UI_ACTIVATE, 100, 100);
        tick(&v, &tn, &strings, scene, 100);
        dgx_ge_rect_t field;
        CHECK(tn.editing && v.editing && v.ui.focus == v.rows[0].w_control);
        CHECK(dgx_ge_talk_view_editing(&v, &tn, &field) && dgx_ge_rect_equal(field, rect_of(node_of(&v, ROLE_FIELD, 0))));
        /* typed: a, an é of two bytes, d, e: 7 bytes, all the field holds (8, its 0 too); f no more */
        const uint32_t typed[] = {'a', 0xE9, 'd', 'e', 'f'};
        for (int i = 0; i < 5; ++i) dgx_ge_talk_view_type(&v, &tn, typed[i], 110, 110);
        CHECK(!strcmp(v.rows[0].field, "aba\xC3\xA9" "de") && !strcmp(name, "ab"));
        /* the talk's own events: nothing while it is edited */
        dgx_ge_talk_view_event(&v, &tn, DGX_GE_UI_NEXT, 120, 120);
        CHECK(tn.pick == 0 && tn.editing);
        /* erased: e; done: the game's field, the change counted, nothing more edited */
        const uint8_t changes = tn.changes;
        dgx_ge_talk_view_type(&v, &tn, 0x08, 130, 130);
        dgx_ge_talk_view_type(&v, &tn, '\n', 140, 140);
        tick(&v, &tn, &strings, scene, 150);
        CHECK(!strcmp(name, "aba\xC3\xA9" "d") && tn.changes != changes && !tn.editing && !v.editing && tn.state == DGX_GE_TALK_CHOOSING);
        /* cancelled (back): as it was, nothing counted */
        dgx_ge_talk_view_event(&v, &tn, DGX_GE_UI_ACTIVATE, 200, 200);
        tick(&v, &tn, &strings, scene, 200);
        dgx_ge_talk_view_type(&v, &tn, 'x', 210, 210);
        const uint8_t before = tn.changes;
        dgx_ge_talk_view_event(&v, &tn, DGX_GE_UI_BACK, 220, 220);
        tick(&v, &tn, &strings, scene, 230);
        CHECK(!strcmp(name, "aba\xC3\xA9" "d") && !strcmp(v.rows[0].field, name) && tn.changes == before && !tn.editing);
        /* a tap on the field edits it; a tap away from it is done */
        f0 = node_of(&v, ROLE_FIELD, 0);
        tap(&v, &tn, f0->x + 2, f0->y + 2, 300);
        tick(&v, &tn, &strings, scene, 360);
        CHECK(tn.editing && v.editing);
        dgx_ge_talk_view_type(&v, &tn, 'z', 370, 370);
        tap(&v, &tn, 2, 2, 400);
        tick(&v, &tn, &strings, scene, 460);
        CHECK(!tn.editing && !strncmp(name, "aba\xC3\xA9", 5));
#if TEST_DI
        /* the keyboard on the display for a field of the talk (dgx_ge_talk_keyboard): no touch, nothing */
        dgx_ge_talk_view_event(&v, &tn, DGX_GE_UI_ACTIVATE, 470, 470);
        tick(&v, &tn, &strings, scene, 470);
        CHECK(tn.editing && !dgx_ge_talk_keyboard(frame, &v, &tn, dgx_di_keyboard_latin, dgx_di_keyboard_latin_size, 470, 470) && !dgx_ge_keyboard_shown());
        /* touch: opened away from the field, its band covered; what it types into the field; done: closed, the band the frame's */
        static dgx_di_pointer_t board; /* never read here: the fingers are not asked for */
        CHECK(dgx_ge_di_start(&board, 200, 125)); /* a display of 200 x 125 mm: keys of a finger, not half of it */
        CHECK(dgx_ge_talk_keyboard(frame, &v, &tn, dgx_di_keyboard_latin, dgx_di_keyboard_latin_size, 475, 475) && dgx_ge_keyboard_shown());
        dgx_ge_rect_t edited;
        CHECK(dgx_ge_talk_view_editing(&v, &tn, &edited) && frame->cover.w > 0 &&
              (frame->cover.y >= edited.y + edited.h || frame->cover.y + frame->cover.h <= edited.y)); /* not over the field */
        dgx_ge_keyboard_type(0x08), dgx_ge_keyboard_type('q');
        CHECK(dgx_ge_talk_keyboard(frame, &v, &tn, dgx_di_keyboard_latin, dgx_di_keyboard_latin_size, 480, 480) && v.rows[0].field[strlen(v.rows[0].field) - 1] == 'q');
        dgx_ge_keyboard_type('\n');
        CHECK(!dgx_ge_talk_keyboard(frame, &v, &tn, dgx_di_keyboard_latin, dgx_di_keyboard_latin_size, 485, 485) && !dgx_ge_keyboard_shown());
        CHECK(!tn.editing && name[strlen(name) - 1] == 'q' && frame->cover.w == 0);
        /* a layout that is none: the edit cancelled at once, as it was */
        dgx_ge_talk_view_event(&v, &tn, DGX_GE_UI_ACTIVATE, 490, 490);
        tick(&v, &tn, &strings, scene, 490);
        CHECK(tn.editing && !dgx_ge_talk_keyboard(frame, &v, &tn, (const uint8_t *)"none", 4, 495, 495) && !tn.editing && name[strlen(name) - 1] == 'q');
        CHECK(!dgx_ge_pad_shown()); /* hidden (none was shown here): the game's to show again */
        dgx_ge_di_start(NULL, 0, 0);
        tick(&v, &tn, &strings, scene, 497);
#endif
        /* the motto: larger than the engine edits (40 > 32): 31 bytes typed at most */
        dgx_ge_talk_view_event(&v, &tn, DGX_GE_UI_NEXT, 500, 500);
        dgx_ge_talk_view_event(&v, &tn, DGX_GE_UI_ACTIVATE, 510, 510);
        tick(&v, &tn, &strings, scene, 510);
        CHECK(tn.pick == 1 && tn.editing);
        for (int i = 0; i < 40; ++i) dgx_ge_talk_view_type(&v, &tn, 'a' + i % 26, 520, 520);
        CHECK(strlen(v.rows[1].field) == DGX_GE_FIELD_BYTES - 1);
        dgx_ge_talk_view_type(&v, &tn, '\n', 530, 530);
        CHECK(strlen(motto) == DGX_GE_FIELD_BYTES - 1);
        tn.state = DGX_GE_TALK_OVER;
        tick(&v, &tn, &strings, scene, 600);
    }

    /* a frame of nine pictures: its corners as they are, a point of each a point of the style */
    {
        dgx_ge_dialog_t other;
        blob = dgx_ge_pack_blob(&pack, TEST_BLOB_OTHER, &n);
        CHECK(blob && open_dialog(&other, blob, n));
        dgx_ge_talk_view_free(&v);
        dgx_ge_talk_view_init(&v, styles, styles_size, frame, fonts, 2);
        dgx_ge_talk_view_fonts(&v, made);
        dgx_ge_talk_view_pictures(&v, &pack, maps);
        /* a talk started after the view's play this frame: nothing shown until it is played */
        dgx_ge_talk_t fresh;
        dgx_ge_talk_start(&fresh, &other, NULL, TEST_STYLE_BOXED, 1000, 1000, NULL, NULL);
        dgx_ge_talk_view_show(&v, &fresh, scene);
        CHECK(!v.shown && frame->ui == NULL);
        tick(&v, &fresh, &strings, scene, 1000);
        CHECK(v.shown && v.root_look.draw == dgx_ui_draw_nine && v.nine_params.pieces == v.pieces && v.pieces[0].scale == 1);
        CHECK(dgx_ge_rect_equal(rect_of(dgx_ui_node(&v.ui, 0)), dgx_ge_rect(10, 20, 40, 30)));
        CHECK(pixel_is(display, 10, 20, frame, hero_map[1 - 1])); /* the top-left corner: BOX's first point, 1 */
        fresh.state = DGX_GE_TALK_OVER;
        tick(&v, &fresh, &strings, scene, 1100);

        /* a portrait: of the one speaking, in the top-left corner inside the padding; the text beside it; none for one without */
        dgx_ge_dialog_t faces;
        blob = dgx_ge_pack_blob(&pack, TEST_BLOB_FACES, &n);
        CHECK(blob && open_dialog(&faces, blob, n) && dgx_ge_dialog_role_face(&faces, 0) == TEST_IMG_FACE && dgx_ge_dialog_role_face(&faces, 1) < 0);
        dgx_ge_talk_start(&t, &faces, NULL, 0, 2000, 2000, NULL, NULL);
        tick(&v, &t, &strings, scene, 2000);
        const dgx_ui_node_t *face = dgx_ui_node(&v.ui, 1);
        CHECK(v.face_id == TEST_IMG_FACE && !(face->state.bits & DGX_UI_HIDDEN) && face->x == 2 && face->y == 2 && face->w == 6);
        /* as high as its picture, its top on the name's: not in the middle of the room beside the text */
        CHECK(face->h == v.face_image.height && face->h < dgx_ui_node(&v.ui, 0)->h - 4);
        CHECK(pixels_of(display, rect_of(face), frame, v.colors[0]) < face->w * face->h); /* drawn there */
        CHECK(node_of(&v, ROLE_LINE, 0)->x == 2 + 6 + 2);
        dgx_ge_talk_view_event(&v, &t, DGX_GE_UI_ACTIVATE, 2100, 2100); /* all of it */
        tick(&v, &t, &strings, scene, 2110);
        dgx_ge_talk_view_event(&v, &t, DGX_GE_UI_ACTIVATE, 2120, 2120); /* on: the kid chooses, no face */
        tick(&v, &t, &strings, scene, 2130);
        CHECK(t.state == DGX_GE_TALK_CHOOSING && v.face_id == -1 && (dgx_ui_node(&v.ui, 1)->state.bits & DGX_UI_HIDDEN));
        t.state = DGX_GE_TALK_OVER;
        tick(&v, &t, &strings, scene, 2200);

        /* a soft pen: handwriting written into the widget's canvas, a soft pen at every height from 20 to 12 points; a font of pixels as it is */
        dgx_ge_talk_start(&t, &other, NULL, TEST_STYLE_INKED, 3000, 3000, NULL, NULL);
        tick(&v, &t, &strings, scene, 3000);
        CHECK(v.style.soft && v.line_look.draw == dgx_ui_draw_hand_lines && (v.line.flags & DGX_UI_CANVAS) && v.variant_count == 9);
        CHECK(v.variants[0].height == 20 && v.variants[8].height == 12 && (v.variants[0].pen & DGX_PEN_SOFT) && v.variants[0].hand == &dgx_ui_handwriting_canvas);
        dgx_ge_talk_start(&t, &other, NULL, TEST_STYLE_PIXELS_SOFT, 3100, 3100, NULL, NULL);
        tick(&v, &t, &strings, scene, 3100);
        CHECK(v.line_look.draw == dgx_ui_draw_lines && !(v.line.flags & DGX_UI_CANVAS) && v.variant_count == 1);
        t.state = DGX_GE_TALK_OVER;
        tick(&v, &t, &strings, scene, 3200);
    }

    /*
     * A frame twice as large on the display: a point of the style two pixels, the root twice as large; a font made for
     * the display as it is, one taken as it is a pixel of it a point (its line twice as high)
     */
    {
        dgx_screen_t     *big   = dgx_vscreen_init(640, 400, 16, DgxScreenRGB);
        dgx_ge_frame_t   *frame2 = dgx_ge_frame_create(big, 0, 0, 320, 200);
        dgx_ge_scene_t   *scene2 = dgx_ge_scene_create(frame2, 2, 8, 16);
        CHECK(dgx_ge_frame_scale(frame2, 2));
        dgx_ge_talk_view_t v2;
        dgx_ge_talk_view_init(&v2, styles, styles_size, frame2, fonts, 2);
        dgx_ge_talk_view_fonts(&v2, made);
        dgx_ge_talk_start(&t, &post, &(dgx_ge_cast_t){.roles = cast}, TEST_STYLE_TALK, 0, 0, NULL, NULL);
        tick(&v2, &t, &strings, scene2, 0);
        CHECK(v2.ui.unit == 2 && dgx_ge_rect_equal(rect_of(dgx_ui_node(&v2.ui, 0)), dgx_ge_rect(20, 2 * (200 - 10 - 43), 400, 86)));
        CHECK(!v2.variants[0].points && dgx_ui_variant_line(&v2.ui, &v2.variants[0]) == TerminusTTFMedium12.y_advance);
        dgx_ge_talk_view_fonts(&v2, NULL); /* none made: a pixel a point */
        tick(&v2, &t, &strings, scene2, 10);
        CHECK(v2.variants[0].points && dgx_ui_variant_line(&v2.ui, &v2.variants[0]) == 2 * TerminusTTFMedium12.y_advance);
        CHECK(pixel_is(big, 20, 2 * 147, frame2, v2.colors[1]) && pixel_is(big, 23, 2 * 147 + 3, frame2, v2.colors[1])); /* a border of 2 points: 4 pixels */
        t.state = DGX_GE_TALK_OVER;
        tick(&v2, &t, &strings, scene2, 20);
        dgx_ge_talk_view_free(&v2);
        dgx_ge_scene_destroy(&scene2);
        dgx_ge_frame_destroy(&frame2);
        dgx_screen_destroy(&big);
    }

    /*
     * A frame half again as large: a point of the style a pixel and a half, the root from pixel to pixel of the frame
     * under it; a font made for the display as it is; a handwritten one as high as its points, its pen too; the whole
     * talk as large a part of the frame as at a whole scale
     */
    {
        dgx_screen_t     *lcd    = dgx_vscreen_init(480, 320, 16, DgxScreenRGB);
        dgx_ge_frame_t   *frame3 = dgx_ge_frame_fit(lcd, 320, 200, 1.5f, 0);
        CHECK(lcd && frame3);
        dgx_ge_scene_t    *scene3 = dgx_ge_scene_create(frame3, 2, 8, 16);
        dgx_ge_talk_view_t v3;
        dgx_ge_talk_view_init(&v3, styles, styles_size, frame3, fonts, 2);
        dgx_ge_talk_view_fonts(&v3, made);
        dgx_ge_talk_start(&t, &post, &(dgx_ge_cast_t){.roles = cast}, TEST_STYLE_TALK, 0, 0, NULL, NULL);
        tick(&v3, &t, &strings, scene3, 0);
        /* the style: 10, 147, 200 x 43 points; 147 begins in the middle of a pixel, 190 ends at one */
        CHECK(dgx_ui_unit16(&v3.ui) == 24 && dgx_ge_rect_equal(rect_of(dgx_ui_node(&v3.ui, 0)), dgx_ge_rect(15, 10 + 220, 300, 65)));
        CHECK(!v3.variants[0].points && dgx_ui_variant_line(&v3.ui, &v3.variants[0]) == TerminusTTFMedium12.y_advance);
        CHECK(pixel_is(lcd, 15, 10 + 220, frame3, v3.colors[1]) && pixel_is(lcd, 17, 10 + 222, frame3, v3.colors[1])); /* a border of 2 points: 3 pixels */
        const int number = v3.style_number;
        dgx_ge_dialog_t tale;
        blob = dgx_ge_pack_blob(&pack, TEST_BLOB_TALE, &n);
        CHECK(blob && open_dialog(&tale, blob, n));
        dgx_ge_frame_scale(frame3, 1); /* the scale changed: the style laid anew */
        tick(&v3, &t, &strings, scene3, 10);
        CHECK(v3.style_number == number && dgx_ui_unit16(&v3.ui) == 16 && dgx_ui_node(&v3.ui, 0)->w == 200);
        CHECK(dgx_ge_frame_scale(frame3, 1.5f));
        dgx_ge_talk_start(&t, &tale, &(dgx_ge_cast_t){.game = &settings}, TEST_STYLE_INKED, 3000, 3000, NULL, NULL);
        tick(&v3, &t, &strings, scene3, 3000);
        CHECK(dgx_ui_unit16(&v3.ui) == 24 && v3.variant_count == 9 && v3.variants[0].height == 20 && dgx_ui_variant_line(&v3.ui, &v3.variants[0]) == 30);
        CHECK(v3.variants[0].pen == (1u | DGX_PEN_SOFT)); /* 30 pixels high: a pen of 2, the nearest point 1 */
        /*
         * The portrait, the frame of nine pictures and a font of pixels as it is: a pixel of each a pixel and a half. In
         * strips and in one band as large as the frame the same to the pixel, wherever a strip cuts them
         */
        dgx_screen_t *strips = dgx_vscreen_init(480, 320, 16, DgxScreenRGB);
        CHECK(strips);
        dgx_ge_talk_view_fonts(&v3, NULL);
        dgx_ge_talk_view_pictures(&v3, &pack, maps);
        dgx_ge_dialog_t boxed;
        blob = dgx_ge_pack_blob(&pack, TEST_BLOB_OTHER, &n);
        CHECK(blob && open_dialog(&boxed, blob, n));
        dgx_ge_dialog_t faced;
        blob = dgx_ge_pack_blob(&pack, TEST_BLOB_FACES, &n);
        CHECK(blob && open_dialog(&faced, blob, n));
        /* a line, a frame of nine, handwriting, a portrait, a page of controls of pictures */
        const struct {
            const dgx_ge_dialog_t *dialog;
            dgx_ge_cast_t          cast;
            int                    style;
        } plays[] = {{&post, {.roles = cast}, TEST_STYLE_TALK},
                     {&boxed, {.roles = cast}, TEST_STYLE_BOXED},
                     {&boxed, {.roles = cast}, TEST_STYLE_INKED},
                     {&faced, {0}, 0},
                     {&page, {.game = &settings, .kinds = &kinds}, 0}};
        for (int k = 0; k < 5; ++k) {
            const uint32_t at = 4000 + 1000 * (uint32_t)k;
            dgx_ge_talk_start(&t, plays[k].dialog, &plays[k].cast, plays[k].style, at, at, NULL, NULL);
            tick(&v3, &t, &strings, scene3, at);
            CHECK(v3.shown);
            if (k == 0) {
                CHECK(v3.variants[0].points && dgx_ui_variant_line(&v3.ui, &v3.variants[0]) == (3 * TerminusTTFMedium12.y_advance + 1) / 2);
            }
            if (k == 3) {
                CHECK(v3.face_id == TEST_IMG_FACE && dgx_ui_picture_span(&v3.ui, &v3.face_picture, v3.face_image.width) == (3 * v3.face_image.width + 1) / 2);
                CHECK(dgx_ui_node(&v3.ui, 1)->h == (3 * v3.face_image.height + 1) / 2);
            }
            /* as the settings were left above: loud shown, the sound off */
            if (k == 4) CHECK(v3.row_count == 5 && v3.rows[0].image_id == TEST_IMG_ONE && dgx_ui_picture_scale16(&v3.ui, &v3.rows[0].picture) == 24);
            if (k == 1) CHECK(v3.root_look.draw == dgx_ui_draw_nine && dgx_ui_picture_scale16(&v3.ui, &v3.pieces[0]) == 24);
            for (int whole = 0; whole < 2; ++whole) {
                /* the band made anew at the next frame: of the rows a tree asks for, then of all of them */
                CHECK(dgx_ge_frame_band(frame3, whole ? 1u << 20 : 0));
                if (frame3->ui_band) dgx_screen_destroy(&frame3->ui_band);
                CHECK(dgx_ge_frame_scale(frame3, 1.5f));
                frame3->ui_band = dgx_vscreen_init(480, whole ? 300 : 3, 16, DgxScreenRGB);
                dgx_ge_frame_invalidate_all(frame3);
                dgx_ge_frame_present(frame3);
                CHECK(frame3->ui_band->height == (whole ? 300 : 3));
                if (!whole) memcpy(((dgx_vscreen_t *)strips)->v_array, ((dgx_vscreen_t *)lcd)->v_array, 480 * 320 * 2);
            }
            CHECK(memcmp(((dgx_vscreen_t *)strips)->v_array, ((dgx_vscreen_t *)lcd)->v_array, 480 * 320 * 2) == 0);
            CHECK(dgx_ge_frame_band(frame3, 0));
        }
        dgx_screen_destroy(&strips);
        t.state = DGX_GE_TALK_OVER;
        tick(&v3, &t, &strings, scene3, 9500);
        dgx_ge_talk_view_free(&v3);
        dgx_ge_scene_destroy(&scene3);
        dgx_ge_frame_destroy(&frame3);
        dgx_screen_destroy(&lcd);
    }

    /* a line of a number longer than 95 bytes: whole */
    {
        dgx_ge_dialog_t tale;
        blob = dgx_ge_pack_blob(&pack, TEST_BLOB_TALE, &n);
        CHECK(blob && open_dialog(&tale, blob, n));
        settings.params[TEST_SETTINGS_PARAM_VOLUME] = 3;
        dgx_ge_talk_start(&t, &tale, &(dgx_ge_cast_t){.game = &settings}, 0, 0, 0, NULL, NULL);
        tick(&v, &t, &strings, scene, 0);
        CHECK(v.said && strlen(v.line_box.buf) > 95 && strstr(v.line_box.buf, "volume is 3 now") && strstr(v.line_box.buf, "left or right."));
        t.state = DGX_GE_TALK_OVER;
        tick(&v, &t, &strings, scene, 100);
    }

    dgx_ge_talk_view_free(&v);
    dgx_ge_pockets_destroy(&kid.pockets);
    dgx_ge_kinds_free(&kinds);
    dgx_ge_scene_destroy(&scene);
    dgx_ge_frame_destroy(&frame);
    dgx_screen_destroy(&display);
    close_pack_scripts();
    free(data);
    CHECK_DONE();
}

