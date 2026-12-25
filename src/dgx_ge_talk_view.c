/*
 * The talk shown by a tree of dgx-ui over the frame (dgx_ge_talk_view.h): the style made into widgets and their looks
 * when it is taken, the line or the answers laid into them as the talk goes, what a finger does to them told back to
 * the talk as its own events. The keys go to the talk as they always did; the tree shows what it chose.
 */
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"

#include "dgx_ge_talk_view.h"
#include "dgx_draw.h"
#include "dgx_ui_msg.h"

#define SCROLL_W 5   /* points: the bar of the answers that scroll, inside the box's right edge */
#define SCROLL_GAP 1  /* points between the scroll bar and the frame's border */
#define SCROLL_ROOM 2 /* points between the scroll bar and what the rows of the answers hold: their controls, fields */
#define BAR_ROOM    1 /* points between the scroll bar and the bar under the answer chosen: its row reaches past what it holds */
#define BLINK_MS 500 /* the caret of a field edited shows so long and hides so long */
#define BUFFER   4   /* rows of the display the paint's buffer holds: the pictures of 8 bits and the frame of nine drawn through it */

/* What a widget of the view is, in its tag: the line, the text of an answer, its control, its field; the answer's number above. */
enum { ROLE_NONE, ROLE_LINE, ROLE_TEXT, ROLE_CONTROL, ROLE_FIELD, ROLE_BOX }; /* 0: a widget of no role (the frame, the portrait, the name) */
#define TAG(role, answer) ((int16_t)((answer) << 3 | (role)))

static inline uint16_t u16_at(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

static inline uint32_t u32_at(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

void dgx_ge_style_default(dgx_ge_style_t *s)
{
    *s = (dgx_ge_style_t){.frame = 1, .picture = 0xFFFF, .x = 4, .y = -4, .w = -8, .h = 44, .pad = {6, 4, 6, 4}, .font = 0, .scale_max = 1,
                          .scale_min = 1, .scroll_ms = 1200, .fill = {16, 16, 48}, .border_width = 1, .border = {200, 200, 220},
                          .text = {240, 240, 240}, .bar = {64, 64, 140}, .name = {255, 220, 120}};
}

void dgx_ge_style_of(const uint8_t *blob, size_t size, int number, dgx_ge_style_t *s)
{
    dgx_ge_style_default(s);
    if (!blob || size < 8 || u32_at(blob) != DGX_GE_STYLES_MAGIC || u16_at(blob + 4) != DGX_GE_STYLES_VERSION) return;
    if (number < 0 || number >= u16_at(blob + 6) || 8u + (size_t)(number + 1) * DGX_GE_STYLE_BYTES > size) return;
    const uint8_t *p = blob + 8 + number * DGX_GE_STYLE_BYTES;
    if (p[0] == 0xFF) return; /* named, never made: the default */
    s->frame   = p[0];
    s->appear  = p[1] & 0x7F, s->soft = (p[1] & 0x80) != 0;
    s->picture = u16_at(p + 2);
    memcpy(s->inset, p + 4, 4);
    s->x = (int16_t)u16_at(p + 8), s->y = (int16_t)u16_at(p + 10), s->w = (int16_t)u16_at(p + 12), s->h = (int16_t)u16_at(p + 14);
    memcpy(s->pad, p + 16, 4);
    s->font = p[20], s->scale_max = p[21], s->scale_min = p[22], s->important = p[23] != 0;
    s->scroll_ms = u16_at(p + 24), s->wait_ms = u16_at(p + 26);
    memcpy(s->fill, p + 28, 3), s->border_width = p[31];
    memcpy(s->border, p + 32, 3), memcpy(s->text, p + 36, 3), memcpy(s->bar, p + 40, 3), memcpy(s->name, p + 44, 3);
    s->letter_ms = p[35], s->show_name = (p[47] & 1) != 0, s->align = p[47] >> 1 & 3;
    s->portrait = p[39] <= 2 ? p[39] : 0, s->portrait_w = p[43];
}

void dgx_ge_talk_view_init(dgx_ge_talk_view_t *v, const uint8_t *styles, size_t styles_size, dgx_ge_frame_t *frame,
                           const dgx_font_t *const *fonts, int font_count)
{
    memset(v, 0, sizeof(*v));
    v->styles = styles, v->styles_size = styles_size, v->frame = frame, v->fonts = fonts, v->font_count = font_count;
    v->style_number = -1;
    v->state        = DGX_GE_TALK_OVER;
    v->face_id      = -1;
    v->name_string  = -1;
    v->w_name = v->w_line = v->w_answers = -1;
}

/* The rows of the answers out of the tree and given back. */
static void drop_answers(dgx_ge_talk_view_t *v)
{
    for (int i = 0; i < v->row_count; ++i)
        if (v->rows[i].w_row >= 0) dgx_ui_remove(&v->ui, v->rows[i].w_row);
    free(v->rows), v->rows = NULL, v->row_count = 0;
}

void dgx_ge_talk_view_free(dgx_ge_talk_view_t *v)
{
    if (v->shown) dgx_ge_frame_ui(v->frame, NULL, NULL), v->shown = false;
    drop_answers(v);
    dgx_ui_free(&v->ui);
    dgx_ui_paint_free(&v->paint);
    free(v->paint.buffer), v->paint.buffer = NULL;
    free(v->variants), v->variants = NULL, v->variant_count = 0;
    free(v->said), v->said = NULL;
    v->style_number = -1;
}

void dgx_ge_talk_view_pictures(dgx_ge_talk_view_t *v, const dgx_ge_pack_t *pack, const uint8_t *const *maps)
{
    v->pack = pack, v->maps = maps;
    v->style_number = -1; /* the style taken anew: a frame of pictures with them */
}

void dgx_ge_talk_view_fonts(dgx_ge_talk_view_t *v, const bool *fonts_made)
{
    v->fonts_made   = fonts_made;
    v->style_number = -1; /* laid anew */
}

/* A picture of the pack as a picture of the tree, in the colors of its set, a pixel of it a point; false when it has none. */
static bool take_picture(const dgx_ge_talk_view_t *v, int id, dgx_image_t *image, dgx_ui_picture_t *picture)
{
    if (!v->pack || id < 0 || !dgx_ge_pack_image(v->pack, id, image)) return false;
    const int set = dgx_ge_pack_image_set(v->pack, id);
    *picture      = (dgx_ui_picture_t){.image = image, .map = v->maps && set >= 0 ? v->maps[set] : NULL, .scale = 1};
    return true;
}

/* As thick as the line is high, a sixteenth of it (1 below 24 pixels, 2 at least from 24), in points of so many sixteenths of a pixel. */
static uint32_t pen_of(int height_px, int unit16)
{
    const int px = height_px < 24 ? 1 : height_px / 16 > 2 ? height_px / 16 : 2, pts = (px * 16 + unit16 / 2) / unit16;
    return (uint32_t)(pts < 1 ? 1 : pts);
}

/*
 * The font of the style as variants of dgx-ui: a handwritten one at every height of the style's scales, the largest
 * first, written joined by a pen of its height (a soft one into the widget's canvas); a font of pixels at its own size,
 * a pixel of it a point unless it was made for the display. False when there is no memory.
 */
static bool take_font(dgx_ge_talk_view_t *v, const dgx_font_t *font, bool made)
{
    const dgx_ge_style_t *s  = &v->style;
    const bool            hw = font->f_type == DGX_FONT_HW;
    const int             lo = s->scale_min ? s->scale_min : 1, hi = s->scale_max > lo ? s->scale_max : lo;
    const int             n  = hw ? hi - lo + 1 : 1;
    free(v->variants), v->variants = calloc((size_t)n, sizeof *v->variants), v->variant_count = 0;
    if (!v->variants) return false;
    for (int i = 0; i < n; ++i) {
        dgx_ui_font_variant_t *f = &v->variants[i];
        f->font                  = font;
        if (hw) {
            f->height = (int16_t)(hi - i), f->joined = true;
            f->pen  = pen_of(dgx_ui_points(&v->ui, hi - i), dgx_ui_unit16(&v->ui)) | (s->soft ? DGX_PEN_SOFT : 0);
            f->hand = s->soft ? &dgx_ui_handwriting_canvas : &dgx_ui_handwriting;
        } else {
            f->points = !made;
        }
    }
    v->variant_count          = n;
    const dgx_font_align_t al = s->align == DGX_GE_ALIGN_MIDDLE ? DGX_FONT_ALIGN_CENTER : s->align == DGX_GE_ALIGN_RIGHT ? DGX_FONT_ALIGN_RIGHT : DGX_FONT_ALIGN_LEFT;
    v->line_style             = (dgx_ui_text_style_t){.fonts = v->variants, .count = (uint8_t)n, .align = al, .scroll_ms = s->scroll_ms};
    v->small_style            = (dgx_ui_text_style_t){.fonts = &v->variants[n - 1], .count = 1, .align = al};
    return true;
}

/* The height of a line of the least size, in points (the name's, an answer's), rounded up. */
static int small_line_points(const dgx_ge_talk_view_t *v)
{
    const int px = dgx_ui_variant_line(&v->ui, &v->variants[v->variant_count - 1]), u = dgx_ui_unit16(&v->ui);
    return (px * 16 + u - 1) / u;
}

/* A widget of the view told what a finger did: below. */
static void told(dgx_ui_t *ui, int i, const dgx_ui_node_t *node, int what, void *ctx);

/*
 * A style taken: its colors added to the frame, its looks and its widgets made, the tree laid where the style says,
 * a point of it the frame's scale of pixels. False when there is no font or no memory.
 */
static bool take_style(dgx_ge_talk_view_t *v, int number)
{
    if (v->shown) dgx_ge_frame_ui(v->frame, NULL, NULL), v->shown = false;
    drop_answers(v);
    dgx_ui_free(&v->ui);
    dgx_ui_paint_free(&v->paint);
    v->style_number = -1, v->w_name = v->w_line = v->w_answers = -1, v->face_id = -1, v->name_string = -1;
    dgx_ge_style_of(v->styles, v->styles_size, number, &v->style);
    const dgx_ge_style_t *s = &v->style;
    dgx_ui_init16(&v->ui, v->nodes, DGX_GE_TALK_VIEW_NODES, v->frame->scale16);
    if (v->frame->scale16 == 24) dgx_ui_pixels_half(&v->ui); /* the pictures and the fonts of pixels as large as the frame under them */
    /* the colors: those of the style, and the track of the scroll bar (the paper of a field) halfway between the fill and the border */
    const uint8_t rgb[6][3] = {{s->fill[0], s->fill[1], s->fill[2]}, {s->border[0], s->border[1], s->border[2]}, {s->text[0], s->text[1], s->text[2]},
                               {s->bar[0], s->bar[1], s->bar[2]}, {s->name[0], s->name[1], s->name[2]},
                               {(uint8_t)((s->fill[0] + s->border[0]) / 2), (uint8_t)((s->fill[1] + s->border[1]) / 2), (uint8_t)((s->fill[2] + s->border[2]) / 2)}};
    if (!dgx_ge_frame_add_colors(v->frame, rgb, 6, v->colors)) ESP_LOGW("dgx-ge", "talk view: no room for the colors of a style, the nearest taken");
    const int         fi   = s->font < v->font_count ? s->font : 0;
    const dgx_font_t *font = v->font_count > 0 ? v->fonts[fi] : NULL;
    if (!font || !take_font(v, font, v->fonts_made && v->fonts_made[fi])) return false;
    const bool hw = font->f_type == DGX_FONT_HW, soft = hw && s->soft;
    /* the paint: its buffer for the pictures of 8 bits and the frame of nine, rows of the display; the paper where a look cannot lay the game's picture */
    const size_t bytes = (size_t)v->frame->display->width * BUFFER;
    if (!v->paint.buffer && !(v->paint.buffer = malloc(bytes))) return false;
    v->paint.buffer_size = bytes, v->paint.background = v->colors[0];
    /* the place on the screen, in points of the frame; the root in pixels of the display */
    const int fw = dgx_ge_frame_width(v->frame), fh = dgx_ge_frame_height(v->frame);
    const int w = s->w > 0 ? s->w : fw + s->w, h = s->h > 0 ? s->h : fh + s->h;
    const int x = s->x >= 0 ? s->x : fw + s->x - w, y = s->y >= 0 ? s->y : fh + s->y - h;
    /* the looks */
    v->frame_params   = (dgx_ui_frame_look_t){.border = v->colors[1], .width = s->border_width};
    v->bar_params     = (dgx_ui_frame_look_t){.border = v->colors[3], .width = 0};
    v->picture_params = (dgx_ui_picture_look_t){.ink = v->colors[2], .paper = DGX_UI_PAPER};
    v->text_params    = (dgx_ui_text_look_t){.ink = v->colors[2], .paper = DGX_UI_PAPER};
    v->name_params    = (dgx_ui_text_look_t){.ink = v->colors[4], .paper = DGX_UI_PAPER};
    v->scroll_params  = (dgx_ui_scroll_look_t){.track = v->colors[5], .knob = v->colors[2], .focused = DGX_UI_PAPER, .arrows = v->colors[2], .width = SCROLL_W};
    v->field_params   = (dgx_ui_input_look_t){.ink = v->colors[2], .caret = v->colors[2], .paper = v->colors[5], .blink_ms = BLINK_MS};
    bool nine = false;
    if (s->frame == 2 && v->pack) {
        nine = true;
        for (int i = 0; i < 9 && nine; ++i) nine = take_picture(v, s->picture + i, &v->piece_images[i], &v->pieces[i]);
    }
    v->nine_params = (dgx_ui_nine_look_t){.pieces = nine ? v->pieces : NULL, .fill = v->colors[0], .ink = v->colors[1]};
    if (nine) v->root_look = (dgx_ui_look_t){.draw = dgx_ui_draw_nine, .params = &v->nine_params, .fill = v->colors[0]};
    else if (s->frame) v->root_look = (dgx_ui_look_t){.draw = dgx_ui_draw_frame, .params = &v->frame_params, .fill = v->colors[0]};
    else v->root_look = (dgx_ui_look_t){.draw = dgx_ui_draw_box, .fill = DGX_UI_PAPER};
    v->face_look    = (dgx_ui_look_t){.draw = dgx_ui_draw_indexed, .params = &v->picture_params, .fill = DGX_UI_PAPER};
    v->name_look    = (dgx_ui_look_t){.draw = hw ? dgx_ui_draw_hand_lines : dgx_ui_draw_lines, .params = &v->name_params, .fill = DGX_UI_PAPER};
    v->line_look    = (dgx_ui_look_t){.draw = hw ? dgx_ui_draw_hand_lines : dgx_ui_draw_lines, .params = &v->text_params, .fill = DGX_UI_PAPER};
    v->text_look    = v->line_look;
    v->answers_look = (dgx_ui_look_t){.draw = dgx_ui_draw_scroll, .params = &v->scroll_params, .fill = DGX_UI_PAPER, .behavior = &dgx_ui_scroll_behavior};
    v->row_look     = (dgx_ui_look_t){.draw = dgx_ui_draw_box, .fill = DGX_UI_PAPER};
    v->chosen_look  = (dgx_ui_look_t){.draw = dgx_ui_draw_frame, .params = &v->bar_params, .fill = v->colors[3]}; /* the whole row, not only under its children */
    v->control_look = v->face_look;
    v->field_look   = (dgx_ui_look_t){.draw = dgx_ui_draw_input, .params = &v->field_params, .fill = DGX_UI_PAPER};
    /* the widgets: the frame, the portrait in the top corner of its side, the name above the text, the line and the answers in one place */
    const int left = s->portrait == 1 ? s->portrait_w + s->pad[0] : 0, right = s->portrait == 2 ? s->portrait_w + s->pad[0] : 0;
    const int tx = s->pad[0] + left, ty = s->pad[1], tw = w - s->pad[0] - s->pad[2] - left - right;
    const int nl = small_line_points(v), nh = s->show_name ? nl : 0, th = h - s->pad[1] - s->pad[3] - nh;
    if (tw <= 0 || th <= 0) return false;
    v->root = (dgx_ui_widget_t){.kind = s->frame ? DGX_UI_FRAME : DGX_UI_BOX, .look = &v->root_look};
    v->face = (dgx_ui_widget_t){.kind = DGX_UI_PICTURE, .at_x = (int16_t)(s->portrait == 1 ? s->pad[0] : w - s->pad[2] - s->portrait_w), .at_y = (int16_t)ty,
                                .want_w = (int16_t)s->portrait_w, .picture = &v->face_picture, /* as high as its picture: at the top */
                                .look = &v->face_look, .state = {DGX_UI_HIDDEN}};
    dgx_ui_textbox_init(&v->name_box, NULL, 0, 1, &v->small_style);
    v->name = (dgx_ui_widget_t){.kind = DGX_UI_LABEL, .at_x = (int16_t)tx, .at_y = (int16_t)ty, .want_w = (int16_t)tw, .want_h = (int16_t)nh,
                                .text = &v->name_box, .look = &v->name_look, .flags = soft ? DGX_UI_CANVAS : 0, .state = {DGX_UI_HIDDEN}};
    /* the line: as many lines of its largest size as its place holds; a tap on it is activate */
    const int lp = dgx_ui_variant_line(&v->ui, &v->variants[0]), lines = lp > 0 ? dgx_ui_points(&v->ui, th) / lp : 1;
    dgx_ui_textbox_init(&v->line_box, NULL, 0, lines < 1 ? 1 : lines > 255 ? 255 : lines, &v->line_style);
    v->line = (dgx_ui_widget_t){.kind = DGX_UI_BUTTON, .at_x = (int16_t)tx, .at_y = (int16_t)(ty + nh), .want_w = (int16_t)tw, .want_h = (int16_t)th,
                                .text = &v->line_box, .look = &v->line_look, .flags = soft ? DGX_UI_CANVAS : 0, .tag = TAG(ROLE_LINE, 0),
                                .on_event = told, .ctx = v, .state = {DGX_UI_HIDDEN}};
    /* the answers: as many whole lines as the place holds, none cut at the bottom */
    const int ah = th >= nl ? th / nl * nl : th;
    v->scroll   = 0;
    /* from the frame's border (the bar under an answer goes from it, as the rows' text from the text's place) to the scroll bar */
    const int bw = s->frame ? s->border_width : 0;
    v->indent   = (int16_t)(tx - bw);
    v->answers  = (dgx_ui_widget_t){.kind = DGX_UI_BOX, .flags = DGX_UI_COLUMN | DGX_UI_SCROLL, .at_x = (int16_t)bw, .at_y = (int16_t)(ty + nh),
                                    .want_w = (int16_t)(w - 2 * bw - SCROLL_GAP), .want_h = (int16_t)ah,
                                    .value = &v->scroll, .look = &v->answers_look, .tag = TAG(ROLE_BOX, 0), .on_event = told, .ctx = v,
                                    .state = {DGX_UI_HIDDEN}};
    if (dgx_ui_add(&v->ui, -1, &v->root) != 0 || dgx_ui_add(&v->ui, 0, &v->face) < 0 || (v->w_name = (int16_t)dgx_ui_add(&v->ui, 0, &v->name)) < 0 ||
        (v->w_line = (int16_t)dgx_ui_add(&v->ui, 0, &v->line)) < 0 || (v->w_answers = (int16_t)dgx_ui_add(&v->ui, 0, &v->answers)) < 0)
        return false;
    /* from pixel to pixel of the frame: at 1.5 a side of an odd number of points ends where the frame's point does */
    const int px = dgx_ge_frame_pixels(v->frame, x), py = dgx_ge_frame_pixels(v->frame, y);
    dgx_ui_set_root(&v->ui, v->frame->display_x + px, v->frame->display_y + py, dgx_ge_frame_pixels(v->frame, x + w) - px, dgx_ge_frame_pixels(v->frame, y + h) - py);
    v->style_number = number;
    v->state        = 0xFF; /* laid anew whatever is shown */
    return true;
}

/* How many lines a text takes in the view's least size at a width of pixels, as its look lays it: one at least. */
static int lines_of(const dgx_ge_talk_view_t *v, const char *text, int width)
{
    const int n = v->variants[0].font->f_type == DGX_FONT_HW ? dgx_ui_hand_lines_count(&v->ui, &v->small_style, text, width)
                                                             : dgx_ui_lines_count(&v->ui, &v->small_style, text, width);
    return n < 1 ? 1 : n > 255 ? 255 : n;
}

/* A text into a buffer of so many bytes, its 0 too: cut, when it is longer, between whole characters of UTF-8. */
static void copy_field(char *to, const char *from, int size)
{
    if (size <= 0) return;
    int n = (int)strnlen(from, (size_t)size);
    if (n >= size)
        for (n = size - 1; n > 0 && (from[n] & 0xC0) == 0x80; --n) {}
    memcpy(to, from, (size_t)n), to[n] = 0;
}

/* A control's picture and value as the talk has them now; true when the picture is another. */
static bool take_control(dgx_ge_talk_view_t *v, const dgx_ge_talk_t *t, int a)
{
    struct dgx_ge_talk_answer *r = &v->rows[a];
    int                        image = -1, value, least, most, step;
    if (!dgx_ge_talk_control(t, a, &image)) image = -1;
    if (dgx_ge_talk_control_range(t, a, &value, &least, &most, &step)) r->value = value;
    if (image == r->image_id) return false;
    r->image_id = take_picture(v, image, &r->image, &r->picture) ? image : -1;
    return true;
}

/*
 * The answers shown, a row each: its text, wrapped into the lines it takes, and at the right its field or the picture
 * of its control (a slider moved by the finger's way, a switch, a button). Rows of the answers before given back.
 * False when there is no memory.
 */
static bool lay_answers(dgx_ge_talk_view_t *v, const dgx_ge_talk_t *t, const dgx_ge_strings_t *strings)
{
    drop_answers(v);
    int      n = 0;
    uint16_t id;
    while (dgx_ge_talk_answer(t, n, &id)) ++n;
    if (n && !(v->rows = calloc((size_t)n, sizeof *v->rows))) return false;
    v->row_count = n;
    const int lh = small_line_points(v);
    /* a row as wide as the box less the scroll bar and the room beside it; the text as the row less what stands at its right, in points */
    const int inside = v->answers.want_w - SCROLL_W - BAR_ROOM, held = inside - (SCROLL_ROOM - BAR_ROOM); /* the row, what it holds */
    for (int a = 0; a < n; ++a) {
        struct dgx_ge_talk_answer *r = &v->rows[a];
        r->w_row = r->w_text = r->w_control = -1, r->image_id = -1;
        dgx_ge_talk_answer(t, a, &id);
        r->string = id;
        const char           *text = dgx_ge_string(strings, id);
        const dgx_ge_field_t *f    = dgx_ge_talk_field(t, a);
        int                   cw = 0, ch = 0;
        if (f) {
            /* a field: half the text's width, a line high, its text as the game has it */
            const int size = f->size < sizeof r->field ? f->size : (int)sizeof r->field;
            r->is_field    = true;
            dgx_ui_textbox_init(&r->field_box, r->field, size, 1, &v->small_style); /* empty: the game's text after it */
            copy_field(r->field, f->text, size);
            cw = held / 2, ch = lh;
            r->control = (dgx_ui_widget_t){.kind = DGX_UI_INPUT, .want_w = (int16_t)cw, .want_h = (int16_t)ch, .text = &r->field_box, .look = &v->field_look,
                                           .tag = TAG(ROLE_FIELD, a), .on_event = told, .ctx = v};
        } else if (take_control(v, t, a), r->image_id >= 0) {
            int        value, least, most, step;
            const bool ranged = dgx_ge_talk_control_range(t, a, &value, &least, &most, &step);
            const int  kind   = !ranged ? DGX_UI_BUTTON : most - least <= step ? DGX_UI_SWITCH : DGX_UI_SLIDER;
            cw = r->image.width, ch = r->image.height;
            /* as tall as its row, the picture in the middle of it: on the text's line */
            r->control = (dgx_ui_widget_t){.kind = (uint8_t)kind, .flags = DGX_UI_STRETCH | (kind == DGX_UI_SLIDER ? DGX_UI_RELATIVE : 0), .want_w = (int16_t)cw,
                                           .want_h = (int16_t)ch, .min = (int16_t)(ranged ? least : 0), .max = (int16_t)(ranged ? most : 0),
                                           .step = (int16_t)(ranged ? step : 0), .value = ranged ? &r->value : NULL, .picture = &r->picture,
                                           .look = &v->control_look, .tag = TAG(ROLE_CONTROL, a), .on_event = told, .ctx = v};
        }
        const int tw    = held - v->indent - cw;
        const int lines = lines_of(v, text, dgx_ui_points(&v->ui, tw > 1 ? tw : 1));
        r->box          = (dgx_ui_textbox_t)DGX_UI_TEXT_CONST(text, lines, &v->small_style);
        const int rh    = lines * lh > ch ? lines * lh : ch;
        r->row  = (dgx_ui_widget_t){.kind = DGX_UI_BOX, .flags = DGX_UI_ROW, .want_w = (int16_t)inside, .want_h = (int16_t)rh, .look = a == t->pick ? &v->chosen_look : &v->row_look};
        r->text = (dgx_ui_widget_t){.kind = DGX_UI_BUTTON, .flags = DGX_UI_REST | DGX_UI_STRETCH, .text = &r->box, .look = &v->text_look,
                                    .tag = TAG(ROLE_TEXT, a), .on_event = told, .ctx = v};
        /* the indent: the row's own paper (the bar of the one chosen), the text after it where the text stands */
        r->indent = (dgx_ui_widget_t){.kind = DGX_UI_BOX, .flags = DGX_UI_STRETCH, .want_w = v->indent, .look = &v->row_look};
        if ((r->w_row = (int16_t)dgx_ui_add(&v->ui, v->w_answers, &r->row)) < 0 ||
            (v->indent > 0 && dgx_ui_add(&v->ui, r->w_row, &r->indent) < 0) || (r->w_text = (int16_t)dgx_ui_add(&v->ui, r->w_row, &r->text)) < 0)
            return false;
        if (cw && (r->w_control = (int16_t)dgx_ui_add(&v->ui, r->w_row, &r->control)) < 0) return false;
        /* the room before the scroll bar under the bar too: the bar ends a point short of it, what the row holds two */
        r->tail = (dgx_ui_widget_t){.kind = DGX_UI_BOX, .flags = DGX_UI_STRETCH, .want_w = SCROLL_ROOM - BAR_ROOM, .look = &v->row_look};
        if (dgx_ui_add(&v->ui, r->w_row, &r->tail) < 0) return false;
    }
    v->pick = t->pick;
    return true;
}

/* The answer chosen shown on the bar, the one before as the rest; brought into view when the keys moved it. */
static void show_pick(dgx_ge_talk_view_t *v, int pick, bool into_view)
{
    for (int a = 0; a < v->row_count; ++a) {
        struct dgx_ge_talk_answer *r    = &v->rows[a];
        const dgx_ui_look_t       *look = a == pick ? &v->chosen_look : &v->row_look;
        if (r->row.look != look) r->row.look = look, dgx_ui_redraw(&v->ui, r->w_row);
    }
    if (into_view && pick < v->row_count) dgx_ui_scroll_to(&v->ui, v->rows[pick].w_row);
    v->pick = (uint8_t)pick;
}

/* The pictures and values of the controls as the talk has them now. */
static void take_controls(dgx_ge_talk_view_t *v, const dgx_ge_talk_t *t)
{
    for (int a = 0; a < v->row_count; ++a) {
        struct dgx_ge_talk_answer *r = &v->rows[a];
        if (r->is_field || r->w_control < 0) continue;
        if (take_control(v, t, a)) dgx_ui_redraw(&v->ui, r->w_control);
    }
    v->changes = t->changes;
}

/*
 * A line of numbers made into a text of the view as long as it is: so many bytes as its longest form, a {name} 11 more
 * at most (a number of 32 bits); NULL when there is no memory for it. The text before it given back (the line laid
 * from this one at once).
 */
static const char *say_numbers(dgx_ge_talk_view_t *v, const dgx_ge_talk_t *t, const dgx_ge_strings_t *strings)
{
    int32_t numbers[DGX_GE_TALK_NUMBERS] = {t->number};
    for (int i = 1; i < t->count; ++i) numbers[i] = t->more[i - 1];
    size_t need = 1;
    for (int f = 0; f < t->forms; ++f) {
        size_t n = 1;
        for (const char *s = dgx_ge_string(strings, t->string + f); *s; ++s) n += *s == '{' ? 12 : 1;
        need = n > need ? n : need;
    }
    char *said = malloc(need);
    if (!said) return NULL;
    dgx_ge_strings_numbers(strings, t->string, t->forms, numbers, t->count ? t->count : 1, said, need);
    free(v->said), v->said = said;
    return said;
}

/* Choose an answer of the talk: its events, the choice moved one by one until it is there. */
static void choose(dgx_ge_talk_view_t *v, dgx_ge_talk_t *t, int a)
{
    for (int k = 0; k < 256 && t->pick != a; ++k) dgx_ge_talk_event(t, t->pick < a ? DGX_GE_UI_NEXT : DGX_GE_UI_PREV, v->now_ms, v->world_ms);
}

/* The field of the answer chosen given back: done, its text into the game's field (changed, the talk counts it); else as it was. */
static void field_done(dgx_ge_talk_view_t *v, dgx_ge_talk_t *t, bool done)
{
    if (!v->editing) return;
    v->editing                   = false;
    struct dgx_ge_talk_answer *r = t->pick < v->row_count ? &v->rows[t->pick] : NULL;
    const dgx_ge_field_t      *f = dgx_ge_talk_field(t, t->pick);
    bool                       changed = false;
    if (r && f) {
        changed = done && strcmp(f->text, r->field) != 0;
        if (changed) copy_field(f->text, r->field, f->size);
        else copy_field(r->field, f->text, r->field_box.size);
        dgx_ui_text_written(&v->ui, r->w_control);
    }
    dgx_ui_focus(&v->ui, -1);
    dgx_ge_talk_field_done(t, changed, v->now_ms, v->world_ms);
}

/*
 * The finger's work on the tree, as the talk's events: a tap on the line goes on (or shows all of it); on an answer's
 * text chooses and takes it; on its control chooses it and works it (a switch flipped, a slider moved by more and less
 * to where it was put, a button activated); on its field edits it. The answers scrolled: the chosen one, gone out of
 * view, moved to the first seen whole on the side they came from.
 */
static void told(dgx_ui_t *ui, int i, const dgx_ui_node_t *node, int what, void *ctx)
{
    dgx_ge_talk_view_t    *v = ctx;
    dgx_ge_talk_t         *t = v->talk;
    const dgx_ui_widget_t *w = dgx_ui_widget(ui, i);
    if (!t || !w) return;
    const int role = w->tag & 7, a = w->tag >> 3;
    if (role == ROLE_LINE) {
        if (what == DGX_UI_EVENT_ACTIVATED) dgx_ge_talk_view_event(v, t, DGX_GE_UI_ACTIVATE, v->now_ms, v->world_ms);
    } else if (role == ROLE_TEXT) {
        if (what != DGX_UI_EVENT_ACTIVATED) return;
        choose(v, t, a);
        dgx_ge_talk_view_event(v, t, DGX_GE_UI_ACTIVATE, v->now_ms, v->world_ms);
    } else if (role == ROLE_FIELD) {
        if (what == DGX_UI_EVENT_EDIT && !v->editing) {
            choose(v, t, a);
            dgx_ge_talk_view_event(v, t, DGX_GE_UI_ACTIVATE, v->now_ms, v->world_ms); /* the talk begins to edit it */
        } else if (what == DGX_UI_EVENT_ACTIVATED || what == DGX_UI_EVENT_BACK) {
            field_done(v, t, what == DGX_UI_EVENT_ACTIVATED);
        }
    } else if (role == ROLE_CONTROL) {
        int value, least, most, step;
        if (w->kind == DGX_UI_BUTTON && what == DGX_UI_EVENT_ACTIVATED) {
            choose(v, t, a);
            dgx_ge_talk_view_event(v, t, DGX_GE_UI_ACTIVATE, v->now_ms, v->world_ms);
        } else if (w->kind == DGX_UI_SWITCH && what == DGX_UI_EVENT_CHANGED) {
            /* two values: the control's own activate flips it */
            choose(v, t, a);
            dgx_ge_talk_view_event(v, t, DGX_GE_UI_ACTIVATE, v->now_ms, v->world_ms);
        } else if (w->kind == DGX_UI_SLIDER && what == DGX_UI_EVENT_CHANGED) {
            choose(v, t, a);
            const int to = dgx_ui_value_of(node);
            for (int k = 0; k < 256 && dgx_ge_talk_control_range(t, t->pick, &value, &least, &most, &step) && value != to; ++k)
                dgx_ge_talk_event(t, value < to ? DGX_GE_UI_MORE : DGX_GE_UI_LESS, v->now_ms, v->world_ms);
        }
        /* its value as it came out of the talk: a step it could not take shown as it is */
        if (a < v->row_count && dgx_ge_talk_control_range(t, a, &value, &least, &most, &step)) v->rows[a].value = value;
    } else if (role == ROLE_BOX && what == DGX_UI_EVENT_CHANGED && t->pick < v->row_count) {
        /*
         * scrolled: the chosen answer stays while any of it is seen (an answer may be taller than the box); else the
         * nearest seen takes it, on the side the answers came from (the rows laid at the new offset first)
         */
        dgx_ui_layout(ui);
        const dgx_ui_node_t *box = dgx_ui_node(ui, v->w_answers), *p = dgx_ui_node(ui, v->rows[t->pick].w_row);
        if (!box || !p || (p->y < box->y + box->h && p->y + p->h > box->y)) return;
        const bool above = p->y + p->h <= box->y;
        int        to    = t->pick;
        for (int k = 0; k < v->row_count; ++k) {
            const int            r = above ? k : v->row_count - 1 - k;
            const dgx_ui_node_t *n = dgx_ui_node(ui, v->rows[r].w_row);
            if (n && n->y < box->y + box->h && n->y + n->h > box->y) {
                to = r;
                break;
            }
        }
        choose(v, t, to);
        show_pick(v, t->pick, false);
    }
}

/*
 * The tree on the frame while the talk is on, off it when over, and its changes marked: only a talk the view has played
 * (a talk started after the view's play this frame waits: its style and text are not laid yet). Run by play, so that a
 * line is known seen in the frame that draws it whole, and by show.
 */
static void bring(dgx_ge_talk_view_t *v, const dgx_ge_talk_t *t)
{
    const bool on = t->state != DGX_GE_TALK_OVER && v->state != DGX_GE_TALK_OVER && v->dialog == t->dialog && v->style_number >= 0;
    if (on != v->shown) {
        if (on && !dgx_ge_frame_ui(v->frame, &v->ui, &v->paint)) return;
        if (!on) dgx_ge_frame_ui(v->frame, NULL, NULL);
        v->shown = on;
    }
    if (on) dgx_ge_frame_ui_changes(v->frame, v->now_ms);
}

bool dgx_ge_talk_view_play(dgx_ge_talk_view_t *v, dgx_ge_talk_t *t, const dgx_ge_strings_t *strings, uint32_t now_ms, uint32_t world_ms)
{
    v->now_ms = now_ms, v->world_ms = world_ms;
    if (t->state == DGX_GE_TALK_OVER) {
        v->state = DGX_GE_TALK_OVER;
        return true;
    }
    if ((t->style != v->style_number || dgx_ui_unit16(&v->ui) != v->frame->scale16) && !take_style(v, t->style)) return false;
    /* the numbers of a line, as one (the same line said again with others is laid anew) */
    uint32_t said = (uint32_t)t->number;
    for (int i = 1; i < t->count; ++i) said = said * 31 + (uint32_t)t->more[i - 1];
    if (t->state != v->state || t->at != v->at || t->dialog != v->dialog || t->shown != v->shown_answers || t->choices != v->choices ||
        (t->forms && said != v->said_number)) {
        /* a new line or a new choice: laid anew; a line without a time of its own waits as long as its style says */
        v->dialog = t->dialog, v->state = t->state, v->at = t->at, v->shown_answers = t->shown, v->choices = t->choices, v->said_number = said;
        field_done(v, t, false);
        const bool saying = t->state == DGX_GE_TALK_SAYING;
        if (saying) {
            if (!t->wait_ms) t->wait_ms = v->style.wait_ms;
            const char *text = t->forms ? say_numbers(v, t, strings) : dgx_ge_string(strings, t->string);
            if (!text) return false;
            if (!t->forms) free(v->said), v->said = NULL; /* a line of numbers no more */
            const bool important = t->important || v->style.important;
            v->line_style.flags  = (uint8_t)((v->line_style.flags & ~DGX_UI_STYLE_IMPORTANT) | (important ? DGX_UI_STYLE_IMPORTANT : 0));
            v->line_box.buf      = (char *)text;
            dgx_ui_text_written(&v->ui, v->w_line);
            dgx_ui_text_appear(&v->ui, v->w_line, v->style.appear == 1 ? v->style.letter_ms : 0);
            drop_answers(v);
        } else if (t->state == DGX_GE_TALK_CHOOSING) {
            v->scroll = 0;
            if (!lay_answers(v, t, strings)) return false;
            v->changes = t->changes;
            show_pick(v, t->pick, true);
        }
        dgx_ui_show(&v->ui, v->w_line, saying);
        dgx_ui_show(&v->ui, v->w_answers, t->state == DGX_GE_TALK_CHOOSING);
        /* the portrait of the one speaking, or choosing, if the style shows one */
        const int face = v->style.portrait ? dgx_ge_dialog_role_face(t->dialog, t->role) : -1;
        if (face != v->face_id) {
            const int high = v->face_id >= 0 ? v->face_image.height : -1;
            v->face_id     = (int16_t)(take_picture(v, face, &v->face_image, &v->face_picture) ? face : -1);
            dgx_ui_show(&v->ui, 1, v->face_id >= 0);
            if (v->face_id >= 0 && v->face_image.height != high) {
                /* another height: laid again, the frame drawn whole where the last one stood */
                dgx_ui_relayout(&v->ui);
                dgx_ui_redraw(&v->ui, 0);
            } else dgx_ui_redraw(&v->ui, 1);
        }
        /* the name of the one speaking, or choosing */
        const int name = v->style.show_name ? dgx_ge_dialog_role_name(t->dialog, t->role) : -1;
        if (name != v->name_string) {
            v->name_string = name;
            v->name_box.buf = (char *)(name >= 0 ? dgx_ge_string(strings, name) : "");
            dgx_ui_text_written(&v->ui, v->w_name);
            dgx_ui_show(&v->ui, v->w_name, name >= 0);
        }
    }
    if (t->state == DGX_GE_TALK_CHOOSING) {
        /* a control (a field) changed a value: the conditions may show other answers, laid anew; else the pictures as the values are */
        if (t->changes != v->changes) {
            uint16_t id;
            int      n = 0; /* the rows whose answers are there still, in their order */
            while (dgx_ge_talk_answer(t, n, &id) && n < v->row_count && v->rows[n].string == id) ++n;
            if (n != v->row_count || dgx_ge_talk_answer(t, n, &id)) {
                const int32_t scroll = v->scroll;
                if (!lay_answers(v, t, strings)) return false;
                v->scroll = scroll;
            }
            take_controls(v, t);
        }
        if (t->pick != v->pick) show_pick(v, t->pick, true);
    }
    /* a field edited from now on (activate on it): the caret in it, typed into from here */
    if (t->state == DGX_GE_TALK_CHOOSING && t->editing && !v->editing && t->pick < v->row_count && v->rows[t->pick].is_field) {
        v->editing = true;
        dgx_ui_focus(&v->ui, v->rows[t->pick].w_control);
    } else if (v->editing && !t->editing) {
        v->editing = false;
        dgx_ui_focus(&v->ui, -1);
    }
    /* the line seen whole: all its letters came, an important one scrolled to its end, as the tree draws it now */
    bring(v, t);
    const bool seen = t->state != DGX_GE_TALK_SAYING || (dgx_ui_text_state(&v->ui, v->w_line) & DGX_UI_TEXT_SEEN);
    dgx_ge_talk_play(t, now_ms, world_ms, seen);
    return true;
}

bool dgx_ge_talk_view_pointer(dgx_ge_talk_view_t *v, dgx_ge_talk_t *t, const dgx_ge_pointer_t *p, uint32_t now_ms, uint32_t world_ms)
{
    if (t->state == DGX_GE_TALK_OVER || v->style_number < 0 || !v->shown) return false;
    v->now_ms = now_ms, v->world_ms = world_ms;
    dgx_ge_rect_t field;
    if (dgx_ge_talk_view_editing(v, t, &field)) {
        /* a field edited: the pointer is the talk's; a tap away from the field is done (the keyboard's own fingers never come here) */
        if (p->pressed && !(p->x >= field.x && p->x < field.x + field.w && p->y >= field.y && p->y < field.y + field.h))
            dgx_ge_talk_view_type(v, t, '\n', now_ms, world_ms);
        return true;
    }
    const dgx_ui_pointer_t up = {.x = p->x, .y = p->y, .down = p->down, .pressed = p->pressed, .released = p->released, .swipe = p->edge || p->swipe, .ms = now_ms};
    v->talk         = t;
    const bool took = dgx_ui_pointer(&v->ui, &up);
    v->talk         = NULL;
    return took;
}

void dgx_ge_talk_view_type(dgx_ge_talk_view_t *v, dgx_ge_talk_t *t, uint32_t code, uint32_t now_ms, uint32_t world_ms)
{
    if (!v->editing || !t->editing) return;
    v->now_ms = now_ms, v->world_ms = world_ms;
    v->talk   = t;
    dgx_ui_typed(&v->ui, &code, 1); /* a character, erase; done and cancel told back as the field's events (told) */
    v->talk = NULL;
}

bool dgx_ge_talk_view_editing(const dgx_ge_talk_view_t *v, const dgx_ge_talk_t *t, dgx_ge_rect_t *field)
{
    if (!v->editing || !t->editing || t->state != DGX_GE_TALK_CHOOSING || v->style_number < 0 || t->pick >= v->row_count) return false;
    const dgx_ui_node_t *n = dgx_ui_node(&v->ui, v->rows[t->pick].w_control);
    if (!n) return false;
    if (field) *field = dgx_ge_rect(n->x, n->y, n->w, n->h);
    return true;
}

const dgx_font_t *dgx_ge_talk_view_field_font(const dgx_ge_talk_view_t *v)
{
    return v->style_number >= 0 && v->small_style.fonts ? v->small_style.fonts[0].font : NULL;
}

void dgx_ge_talk_view_event(dgx_ge_talk_view_t *v, dgx_ge_talk_t *t, dgx_ge_ui_t event, uint32_t now_ms, uint32_t world_ms)
{
    /* a step not shown yet (the talk begun, or gone on, since the view last played it): nothing, none is passed unseen */
    if (v->style_number < 0 || v->dialog != t->dialog || v->state != t->state || v->at != t->at) return;
    v->now_ms = now_ms, v->world_ms = world_ms;
    if (v->editing && t->editing) {
        /* a field edited: activate is done, back leaves it as it was; the rest nothing */
        if (event == DGX_GE_UI_ACTIVATE || event == DGX_GE_UI_BACK) dgx_ge_talk_view_type(v, t, event == DGX_GE_UI_ACTIVATE ? '\n' : 0x1B, now_ms, world_ms);
        return;
    }
    if (t->state == DGX_GE_TALK_SAYING && (event == DGX_GE_UI_ACTIVATE || event == DGX_GE_UI_NEXT) &&
        (dgx_ui_text_state(&v->ui, v->w_line) & DGX_UI_TEXT_COMING)) {
        dgx_ui_text_whole(&v->ui, v->w_line);
        return;
    }
    dgx_ge_talk_event(t, event, now_ms, world_ms);
}

void dgx_ge_talk_view_show(dgx_ge_talk_view_t *v, const dgx_ge_talk_t *t, dgx_ge_scene_t *scene)
{
    (void)scene;
    bring(v, t);
}
