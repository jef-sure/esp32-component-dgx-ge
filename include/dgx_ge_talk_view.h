#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "dgx_font.h"
#include "dgx_ge_dialog.h"
#include "dgx_ge_frame.h"
#include "dgx_ge_pack.h"
#include "dgx_ge_scene.h"
#include "dgx_ge_text.h"
#include "dgx_ui.h"
#include "dgx_ui_paint.h"
#include "dgx_ui_text.h"

/*
 * How a talk is shown: by a style, data of the pack (the blob "STYLES":
 * "DGST", version u16, count u16, then the styles; made by the packer from
 * the styles the editor makes; a style a dialog names and nobody made is the
 * default one). A style is a place on the screen, a
 * frame (a fill with a border, or a picture of nine pieces: its corners as
 * they are, its edges and middle laid again and again over the fill; the
 * packer cut them, nine pictures of the pack from picture on, row after row;
 * drawn so only with the pictures given, else as a fill), the field of text in
 * it, a font of the game's (by its number in the game's table of fonts), its
 * scales, the colors, the bar under the answer chosen, how long a line waits
 * when the dialog gives it no time, and whether lines are important unless
 * the dialog says.
 *
 * The view is a tree of dgx-ui (jef-sure/dgx-ui) over the frame
 * (dgx_ge_frame_ui), in pixels of the display, a point of the style the
 * frame's scale of pixels: the frame of the style, the portrait, the name, the
 * line said (word by word in its lines; letter by letter, scrolled when it is
 * important and long) or the answers in a box that scrolls. The view gives the
 * talk its time: a line is seen whole once its letters all came and an
 * important one scrolled to its end. An answer is a row of its own: its text,
 * wrapped into as many lines as it takes, on the bar of the style when it is
 * the one chosen, and at its right its control (the picture of its value) or
 * its field; a tap on the text chooses and takes it, on the control works it,
 * on the field edits it. The box scrolls by the keys (the chosen answer
 * brought into view), by a finger dragging the answers or its bar (the chosen
 * answer goes along, to the edge the answers came from, so it is always seen).
 *
 * Fonts are not made larger: the line and the answers are in the game's font
 * at the size it was made at (a font the build made for the board's scale,
 * dgx_ge_fonts, is right on its display). A font the game took as it is, made
 * for a frame of points (a pixel font of the game's years), is drawn a point a
 * pixel of it: unit x unit pixels a pixel, crisp (dgx_ge_talk_view_fonts). A
 * handwritten font is written at a height the style says in points, scale max
 * down to scale min, point by point, the first the text goes into; the name
 * and the answers at scale min.
 *
 * A style, 48 bytes: frame u8 (0 none, 1 fill, 2 picture), appear u8 (0 at
 * once, 1 letter by letter; bit 7: a soft pen — with a handwritten font the
 * line and the answers written by a soft pen into a canvas of amounts of ink;
 * a font of pixels as it is),
 * picture u16,
 * insets l t r b (u8 each), x y w h (i16 each; x, y below 0: from the right,
 * the bottom), padding l t r b, font u8, scale max u8, scale min u8,
 * important u8, scroll ms u16, wait ms u16, fill rgb, border width u8,
 * border rgb, letter ms u8, text rgb, portrait u8 (0 none, 1 left, 2 right),
 * bar rgb, portrait width u8, name rgb, show name u8 (bit 0: the name of
 * the one speaking above the line, in its color; bits 1-2: each line of the
 * text in its field: 0 at the left, 1 in the middle, 2 at the right). A portrait (the one speaking or
 * choosing: its role's) stands in the top corner of its side inside the
 * padding; the fields of text are narrower by its width and the left padding.
 */
#define DGX_GE_STYLE_BYTES    48
#define DGX_GE_STYLES_MAGIC   0x54534744u /* "DGST" */
#define DGX_GE_STYLES_VERSION 1u

#ifndef DGX_GE_FIELD_BYTES
#define DGX_GE_FIELD_BYTES 32 /* a field edited holds so many bytes at most, its 0 too (of a larger one, so much is typed) */
#endif

/* Widgets of a view in its own array: the frame, the portrait, the name, the line, the box of answers; the rows of the answers go in blocks of dgx-ui past it. */
#define DGX_GE_TALK_VIEW_NODES 8

typedef struct {
    uint8_t  frame;
    uint16_t picture;
    uint8_t  inset[4]; /* l t r b */
    int16_t  x, y, w, h;
    uint8_t  pad[4];
    uint8_t  font, scale_max, scale_min;
    bool     important;
    uint16_t scroll_ms, wait_ms;
    uint8_t  fill[3], border_width, border[3], text[3], bar[3], name[3];
    uint8_t  appear, letter_ms; /* 1: letter by letter, a letter every letter_ms */
    bool     soft;              /* a soft pen: the text in 8 bits a point */
    bool     show_name;
    uint8_t  align;                /* DGX_GE_ALIGN_*: each line of the text in its field */
    uint8_t  portrait, portrait_w; /* 0 none, 1 left, 2 right; the room for it */
} dgx_ge_style_t;

/* The default style: a dark box with a light border along the bottom of the screen, the first font of the game. */
void dgx_ge_style_default(dgx_ge_style_t *style);

/*
 * A style by its number (the packer's: <PREFIX>_STYLE_<name>) in the blob of
 * styles of a pack (<PREFIX>_BLOB_STYLES); the default one when there is none
 * such, or the blob is not one of styles (NULL: none at all).
 */
void dgx_ge_style_of(const uint8_t *styles, size_t size, int number, dgx_ge_style_t *style);

/* An answer shown: its row, its text, its control or field, the widgets of them and their numbers in the tree. */
struct dgx_ge_talk_answer {
    dgx_ui_widget_t  row, indent, text, control, tail; /* indent: from the frame's border to the text, under the bar; tail: the
                                                          bar's reach past the control, toward the scroll bar */
    dgx_ui_textbox_t box, field_box;
    char             field[DGX_GE_FIELD_BYTES];     /* a field's text as it is shown and typed, its 0 too */
    dgx_ui_picture_t picture;                       /* a control's picture, as its value is */
    dgx_image_t      image;
    int              image_id;                      /* the picture of the pack shown, -1 none */
    int32_t          value;                         /* a control's value as the talk has it */
    int16_t          w_row, w_text, w_control;      /* the widgets' numbers, -1 none */
    uint16_t         string;                        /* its text among the strings of the pack */
    bool             is_field;
};

typedef struct {
    const uint8_t           *styles; /* the blob of styles of the pack, NULL none: the default */
    size_t                   styles_size;
    dgx_ge_frame_t          *frame;      /* its colors: those of a style are added to it; the tree lies over it */
    const dgx_font_t *const *fonts;      /* the game's fonts, by number */
    int                      font_count;
    const bool              *fonts_made; /* by font: made for the display (drawn as it is); NULL or false: a pixel a point */
    const dgx_ge_pack_t     *pack;       /* the pictures: the frame's nine, the portraits, the controls; NULL none */
    const uint8_t *const    *maps;       /* by set of the pack, its colors as indices of the frame */
    dgx_ge_style_t           style;
    int                      style_number; /* -1 none yet */
    uint8_t                  colors[6];    /* fill, border, text, bar, name, the track of the scroll bar: indices of the frame */
    /* the tree and how it is drawn: its paint's table is the frame's palette, set by the frame */
    dgx_ui_t                 ui;
    dgx_ui_node_t            nodes[DGX_GE_TALK_VIEW_NODES];
    dgx_ui_paint_t           paint;
    bool                     shown;   /* the tree given to the frame */
    int16_t                  w_name, w_line, w_answers; /* the widgets' numbers, -1 none */
    int16_t                  indent;                    /* points from the frame's border to the text of the answers */
    /* the style as widgets: their looks and the parameters of the looks */
    dgx_ui_widget_t          root, face, name, line, answers;
    dgx_ui_look_t            root_look, face_look, name_look, line_look, answers_look, row_look, chosen_look, text_look, control_look, field_look;
    dgx_ui_frame_look_t      frame_params, bar_params; /* the border; the bar under the answer chosen, no border */
    dgx_ui_nine_look_t       nine_params;
    dgx_ui_picture_t         pieces[9];
    dgx_image_t              piece_images[9];
    dgx_ui_text_look_t       name_params, text_params;
    dgx_ui_picture_look_t    picture_params;
    dgx_ui_scroll_look_t     scroll_params;
    dgx_ui_input_look_t      field_params;
    dgx_ui_font_variant_t   *variants; /* the style's font: its sizes, the largest first (a handwritten one by points) */
    int                      variant_count;
    dgx_ui_text_style_t      line_style, small_style; /* the line: every size; the name and the answers: the least */
    dgx_ui_textbox_t         name_box, line_box;
    dgx_ui_picture_t         face_picture;
    dgx_image_t              face_image;
    int16_t                  face_id;        /* the portrait shown, -1 none */
    int                      name_string;    /* the name shown, -1 none */
    int32_t                  scroll;         /* the box of answers: its offset, pixels */
    char                    *said;           /* a line of numbers as it is shown, as long as it is, NULL none */
    uint32_t                 said_number;    /* its numbers: another (the same line said again) is laid anew */
    /* the answers shown: a row each, as many as the choice has */
    struct dgx_ge_talk_answer *rows;
    int                      row_count;
    /* the talk as shown: its dialog, state, step, how many answers, the one chosen, its changes and choices */
    const dgx_ge_dialog_t   *dialog;
    uint8_t                  state;
    uint16_t                 at;
    uint8_t                  shown_answers;
    uint8_t                  pick;
    uint8_t                  changes, choices;
    bool                     editing;   /* a field edited */
    dgx_ge_talk_t           *talk;      /* while the tree tells what a finger did: the talk, and its moments */
    uint32_t                 now_ms, world_ms;
} dgx_ge_talk_view_t;

/* A view of the styles of a pack (its blob STYLES, NULL none) drawn over a frame, with the game's fonts. */
void dgx_ge_talk_view_init(dgx_ge_talk_view_t *view, const uint8_t *styles, size_t styles_size, dgx_ge_frame_t *frame,
                           const dgx_font_t *const *fonts, int font_count);
void dgx_ge_talk_view_free(dgx_ge_talk_view_t *view);

/* The pictures of controls, portraits and frames: the pack and, by set of the pack, the maps of its colors into the frame (as a grid has them); none: they are not drawn. */
void dgx_ge_talk_view_pictures(dgx_ge_talk_view_t *view, const dgx_ge_pack_t *pack, const uint8_t *const *maps);

/*
 * Which fonts of the game's table were made for the display (a flag a font: DGX made it at points x scale from the
 * game's requests, dgx_ge_fonts, and the frame's scale is that one): drawn as they are; the others a pixel of them a
 * point, unit x unit pixels. NULL: none made, every font a pixel a point.
 */
void dgx_ge_talk_view_fonts(dgx_ge_talk_view_t *view, const bool *fonts_made);

/*
 * The talk moved on to now as it is shown: its line or answers laid anew
 * when they change (strings in the language of the pack), the talk given its
 * time, its tree given to the frame while it is on and the tree's changes
 * marked for it (dgx_ge_frame_ui_changes), so that a line is seen in the
 * frame that draws it whole.
 * Two moments, as every call that moves a talk on takes (dgx_ge_dialog.h):
 * now_ms the talk's own time (real time: its letters, scrolling, lines with
 * a time go on by it), world_ms the world's (what the talk does to the world
 * lands there; a dialog that pauses the game: where the world stands). A
 * game that never stops its world gives the same moment twice. False when
 * the view could not lay it (no memory).
 */
bool dgx_ge_talk_view_play(dgx_ge_talk_view_t *view, dgx_ge_talk_t *talk, const dgx_ge_strings_t *strings, uint32_t now_ms, uint32_t world_ms);

/*
 * An event of the interface for the talk as it is shown: a button pressed
 * while a line appears letter by letter shows all of it (the next one goes
 * on); else the talk's. Nothing while the view has not played the step the
 * talk is at (it has just begun, or gone on since): no line or choice is
 * passed unseen.
 */
void dgx_ge_talk_view_event(dgx_ge_talk_view_t *view, dgx_ge_talk_t *talk, dgx_ge_ui_t event, uint32_t now_ms, uint32_t world_ms);

/* The pointer as it is now (pixels of the display): a tap on the line goes on, on an answer picks and takes it, on a control works it, a drag scrolls the answers; true when taken. */
bool dgx_ge_talk_view_pointer(dgx_ge_talk_view_t *view, dgx_ge_talk_t *talk, const dgx_ge_pointer_t *pointer, uint32_t now_ms, uint32_t world_ms);

/*
 * The field of the answer chosen edited (activate on it began it): what is typed into it, a code point at a time, as a
 * keyboard gives them (DGX-DI's on the display, or one of wires): a character goes at the end, as long as the field
 * holds it (whole, UTF-8); U+0008 erases the last character; U+000A (or activate) is done: the text into the game's
 * field, then on as the answer leads (dgx_ge_talk_field_done); U+001B (or back) leaves the field as it was. A tap on the
 * display away from the field is done too. Nothing while nothing is edited.
 */
void dgx_ge_talk_view_type(dgx_ge_talk_view_t *view, dgx_ge_talk_t *talk, uint32_t code, uint32_t now_ms, uint32_t world_ms);

/*
 * A field edited now, and where it is, in pixels of the display: for a keyboard on the display to stand away from it
 * (and the game to open one, and close it when this is false again).
 */
bool dgx_ge_talk_view_editing(const dgx_ge_talk_view_t *view, const dgx_ge_talk_t *talk, dgx_ge_rect_t *field);

/*
 * The font the fields of the style played last are written in (a handwritten one: its smallest size), for a keyboard on
 * the display to write in it too; NULL before the view has played a talk.
 */
const dgx_font_t *dgx_ge_talk_view_field_font(const dgx_ge_talk_view_t *view);

/*
 * The talk over the scene: its tree given to the scene's frame while the talk is on (taken away when it is over), the
 * band of a keyboard on the display left to it (the frame's cover). Called every frame of the game before the scene is
 * drawn, as the actors are given.
 */
void dgx_ge_talk_view_show(dgx_ge_talk_view_t *view, const dgx_ge_talk_t *talk, dgx_ge_scene_t *scene);

#ifdef __cplusplus
}
#endif
