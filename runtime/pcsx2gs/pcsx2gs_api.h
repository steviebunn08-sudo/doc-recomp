// Ours (doc-recomp): copied from PS2Recomp-Fixer (She39, GPL-3.0), see README.md. "dod" / "DoD" / DOD_* here mean
// Fixer's reference game, Shin Onimusha: Dawn of Dreams, not Dirge of Cerberus; comments about "DoD" describe that game.
// C interface of pcsx2gs.dll: PCSX2's GS (hardware renderer) as the port's GS back end (docs/GS_PCSX2.md, phase 2).
// urban.exe loads the DLL at run time (LoadLibrary + pcsx2gs_get_api), so it starts without it and its own ImGui
// never meets the copy inside the DLL. Every call except pcsx2gs_get_api must come from one thread (the GS thread).
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PCSX2GS_API_VERSION 4u

typedef struct Pcsx2GsOpenParams
{
    void *hwnd;             // window to render into (a child of the game window)
    uint32_t width;         // its client size
    uint32_t height;
    float scale;            // internal resolution multiplier (1 = native)
    const char *resources;  // folder holding PCSX2's "shaders/" (UTF-8)
    const char *cache;      // shader cache folder (UTF-8)
    uint32_t vsync;         // 0 = present without waiting, 1 = wait for the monitor (FIFO), 2 = mailbox
    uint32_t stretch;       // 1 = fill the window, 0 = keep the 4:3 aspect (black bars)
    // Image options, "key=value" separated by ';' (unknown keys are ignored; missing ones keep PCSX2's defaults):
    //   fxaa=0/1, texture_filtering=0 nearest / 1 forced bilinear / 2 as the PS2 / 3 forced except sprites,
    //   trilinear=-1 auto / 0 off / 1 as the PS2 / 2 forced, anisotropy=0/2/4/8/16,
    //   cas=0 off / 1 sharpen / 2 sharpen and resize, cas_sharpness=0..100,
    //   shadeboost=0/1, brightness/contrast/saturation/gamma=0..100 (50 = unchanged),
    //   tv_shader=0 none / 1 scanlines / 2 diagonal / 3 triangular / 4 wave / 5 Lottes CRT / 6 4xRGSS / 7 NxAGSS,
    //   present_filter=0 off / 1 smooth / 2 sharp, dithering=0 off / 1 scaled / 2 unscaled / 3 force 32 bit,
    //   blending=0..5 (minimum ... maximum),
    //   texture_dir=<folder holding replacements/> (HD textures, PCSX2's names and formats: PNG, DDS),
    //   texture_precache=0/1 (load all of them at start instead of as the game uses them)
    //   game_id=<id>, game_revision=<revision>, particle_edges_profile=<reviewed id|off>
    //   Particle edges default off; all three identities must match. HPO alone never selects a profile.
    const char *options;
} Pcsx2GsOpenParams;

// Privileged registers at a vsync, in the order of the PS2 map (0x12000000 + 0x10 * i): PMODE, SMODE1, SMODE2, SRFSH,
// SYNCH1, SYNCH2, SYNCV, DISPFB1, DISPLAY1, DISPFB2, DISPLAY2, EXTBUF, EXTDATA, EXTWRITE, BGCOLOR; then CSR, IMR,
// BUSDIR, SIGLBLID (0x12001000, 1010, 1040, 1080).
typedef struct Pcsx2GsPrivRegs
{
    uint64_t regset1[15];
    uint64_t csr;
    uint64_t imr;
    uint64_t busdir;
    uint64_t siglblid;
} Pcsx2GsPrivRegs;

// In-game menu (version 7): a small immediate-mode UI on top of the image, drawn with the DLL's own ImGui. The draw
// callback set with set_menu runs on the GS thread at every present and builds the menu with these calls (UTF-8
// strings; the bool results say "clicked" / "changed" / "open"). Mods will draw their panels with the same table.
typedef struct Pcsx2GsUi
{
    uint32_t version;
    int (*begin_window)(const char *title, int *open, float width, float height); // centered the first time
    void (*end_window)(void);
    int (*begin_tab_bar)(const char *id);
    void (*end_tab_bar)(void);
    int (*begin_tab)(const char *label);
    void (*end_tab)(void);
    void (*text)(const char *text);
    void (*text_wrapped)(const char *text);
    void (*text_disabled)(const char *text);
    void (*text_colored)(uint32_t rgba, const char *text); // R in the low byte
    void (*heading)(const char *text);                     // larger text for titles
    int (*checkbox)(const char *label, int *value);
    int (*button)(const char *label);
    void (*same_line)(void);
    void (*separator)(void);
    void (*spacing)(void);
    int (*begin_child)(const char *id, float width, float height); // scrolling area (0 = fill)
    void (*end_child)(void);
    void (*push_id)(int id);
    void (*pop_id)(void);
    // version 2
    int (*combo)(const char *label, int *current, const char *const *items, int count); // "##id" hides the label
    int (*radio)(const char *label, int active);
    int (*small_button)(const char *label);
    void (*separator_text)(const char *text);
    void (*indent)(void);
    void (*unindent)(void);
    void (*set_next_width)(float width); // width of the next item (0 = default)
    void (*begin_disabled)(int disabled);
    void (*end_disabled)(void);
    // version 3
    // A panel at the left (flags PCSX2GS_PANEL_LEFT) or right edge, vertically centered; sized like begin_window
    // (scaled with the image height, never larger than the image); PCSX2GS_PANEL_FOCUS gives it the keyboard /
    // controller focus when it appears, so it can be used without the mouse. end_window closes it.
    int (*begin_panel)(const char *title, int *open, float width, float height, uint32_t flags);
    // Hover help for the item just drawn (wrapped, ~30 characters per line).
    void (*tooltip)(const char *text);
    // version 4 (doc-recomp patch 0005, Dirge of Cerberus's in-game menu): the look of its settings window (maroon,
    // coral, a gold frame on the item under the cursor or the keyboard focus, Windows' Segoe UI).
    // The whole picture (no title bar, not movable), the content in a centred column; end_window closes it.
    int (*begin_screen)(const char *title, int *open);
    // A tab; select != 0 makes it the open one (switching tabs with keys or buttons the port reads itself).
    int (*begin_tab_selected)(const char *label, int select);
    // A row "label    <  value  >": Left / Right (keys, D-pad) while it has the focus, Enter / A, or a click on
    // either half change it (wrapping round). Returns 1 when it changed.
    int (*selector)(const char *label, int *current, const char *const *items, int count);
    // A button as wide as the column (width 0) or width units wide.
    int (*wide_button)(const char *label, float width);
    // Small, dim, wrapped text (notes under a row).
    void (*note)(const char *text);
    // Gives the keyboard focus to the next item drawn (call once, e.g. when the menu opens).
    void (*focus_next)(void);
    // 1 when the item just drawn has the keyboard focus or the mouse over it (the option "in hand").
    int (*item_in_hand)(void);
    // Help for the item just drawn, as a tooltip beside the window while it is in hand (keyboard or mouse).
    void (*help_tooltip)(const char *text);
    // Two columns: options at the left (fraction of the width), then help_column closes them and draws a bordered
    // box at the right with title and text. reserve_rows = rows of buttons kept free under them.
    void (*begin_columns)(float fraction, int reserve_rows);
    void (*help_column)(const char *title, const char *text);
    // A row "label  [====|----]" for a whole number from min to max in steps (drag with the mouse; Left / Right while
    // it has the focus). format as printf, e.g. "%d%%". Returns 1 when it changed.
    int (*slider)(const char *label, int *value, int min, int max, int step, const char *format);
    // How solid the menu's backgrounds are, 0.2 (mostly see-through) to 1 (solid); text and frames stay solid.
    void (*set_opacity)(float opacity);
    // version 5 (doc-recomp patch 0007): pictures. begin_canvas reserves a width x height area in canvas units, scaled
    // to fit the column's width (never above 1.6 x the text scale), and returns the pixels per unit; the draw_* calls
    // that follow take canvas units (origin top left); end_canvas ends it. fill / line colours are RGBA with R in the
    // low byte; alpha 0 = not drawn. corners: 0 = all rounded, else bits 1 top left, 2 top right, 4 bottom left,
    // 8 bottom right.
    float (*begin_canvas)(float width, float height);
    void (*end_canvas)(void);
    void (*draw_rect)(float x, float y, float w, float h, float rounding, uint32_t fill, uint32_t line, float thickness,
                      uint32_t corners);
    void (*draw_line)(float x1, float y1, float x2, float y2, uint32_t rgba, float thickness);
    void (*draw_ellipse)(float cx, float cy, float rx, float ry, uint32_t fill, uint32_t line, float thickness);
    void (*draw_triangle)(float x1, float y1, float x2, float y2, float x3, float y3, uint32_t fill, uint32_t line,
                          float thickness);
    // Text at (x, y), size in units; flags PCSX2GS_TEXT_*.
    void (*draw_text)(float x, float y, float size, uint32_t rgba, uint32_t flags, const char *text);
    // A key cap with its label centred and shrunk to fit ("\n" splits lines); flags PCSX2GS_KEY_*. Returns 1 while
    // the mouse is over it.
    int (*draw_key)(float x, float y, float w, float h, const char *label, uint32_t flags);
    // A PNG image (path in UTF-8) stretched over x, y, w, h, tinted (0 = as it is); loaded once and kept. Returns 0
    // when it could not be loaded (draw something else instead).
    int (*draw_image)(const char *path, float x, float y, float w, float h, uint32_t tint);
    // A closed polygon (count points, x and y pairs in canvas units; may be concave, must not cross itself).
    void (*draw_polygon)(const float *xy, int count, uint32_t fill, uint32_t line, float thickness);
    // version 6 (doc-recomp patch 0008): picking parts of a picture. canvas_hotspot puts an invisible button over a
    // canvas rectangle (in a canvas; id unique in it): the mouse, arrow keys and D-pad move between hotspots, a click /
    // Enter / accept picks it; a gold frame (rounding in units) shows the one in hand. Returns bit 0 in hand, bit 1
    // picked. open_popup opens the drop-down id; popup_list draws it (call every frame): the items with current
    // marked; returns the index picked (it closes), -1 while open, -2 when not open (Esc / back / a click outside).
    int (*canvas_hotspot)(const char *id, float x, float y, float w, float h, float rounding);
    void (*open_popup)(const char *id);
    int (*popup_list)(const char *id, const char *title, const char *const *items, int count, int current);
    // version 7 (doc-recomp patch 0018): typing. text_box draws a box rows lines high, as wide as the column, that
    // edits buf (UTF-8, size bytes with the closing 0; long lines wrap at words) with the characters sent through
    // pcsx2gs_doc_menu_chars and the menu input's editing keys (arrows, Backspace, Delete, Home, End, Enter = a new
    // line, Ctrl+A / C / V / X / Z / Y). Enter, a click or the accept button starts typing; Esc, the back button or a
    // click outside stops it (the text stays as typed, unlike ImGui's own Esc). hint = greyed text shown while it is
    // empty. flags: PCSX2GS_TEXT_BOX_STOP stops typing now, PCSX2GS_TEXT_BOX_FOCUS gives it the focus. Returns bit 0 changed, bit 1 typing (keys are the box's).
    int (*text_box)(const char *id, char *buf, int size, float rows, const char *hint, uint32_t flags);
} Pcsx2GsUi;

enum
{
    PCSX2GS_TEXT_CENTER = 1u << 0, PCSX2GS_TEXT_RIGHT = 1u << 1, PCSX2GS_TEXT_MIDDLE = 1u << 2, PCSX2GS_TEXT_BOLD = 1u << 3,
    PCSX2GS_KEY_PORT = 1u << 0, // the port's own key (coral)
    PCSX2GS_KEY_LIT = 1u << 1,  // picked out (gold rim)
    PCSX2GS_TEXT_BOX_STOP = 1u << 0, // text_box: stop typing
    PCSX2GS_TEXT_BOX_FOCUS = 1u << 1, // text_box: take the keyboard / controller focus, without typing (not focus_next)
};

enum
{
    PCSX2GS_PANEL_LEFT = 1u << 0,
    PCSX2GS_PANEL_FOCUS = 1u << 1,
};

typedef void (*Pcsx2GsMenuFn)(const Pcsx2GsUi *ui, void *user);

// Input for the menu, sent by the game window while it is open (any thread; the latest one is used at the next
// frame). Mouse in client pixels; keys and buttons are "held" bits.
typedef struct Pcsx2GsMenuInput
{
    float mouse_x;
    float mouse_y;
    uint32_t mouse_buttons; // bit 0 left, 1 right, 2 middle
    float wheel;            // notches since the last input (positive = up)
    uint32_t keys;          // PCSX2GS_KEY_* bits held
    uint32_t pad;           // PCSX2GS_PAD_* bits held (any controller)
} Pcsx2GsMenuInput;

enum
{
    PCSX2GS_KEY_UP = 1u << 0, PCSX2GS_KEY_DOWN = 1u << 1, PCSX2GS_KEY_LEFT = 1u << 2, PCSX2GS_KEY_RIGHT = 1u << 3,
    PCSX2GS_KEY_ENTER = 1u << 4, PCSX2GS_KEY_SPACE = 1u << 5, PCSX2GS_KEY_ESCAPE = 1u << 6, PCSX2GS_KEY_TAB = 1u << 7,
    PCSX2GS_KEY_SHIFT = 1u << 8, PCSX2GS_KEY_CTRL = 1u << 9,
    // [doc-recomp] patch 0018: editing keys for text_box (Ctrl + A / C / V / X / Z / Y).
    PCSX2GS_KEY_BACKSPACE = 1u << 10, PCSX2GS_KEY_DELETE = 1u << 11, PCSX2GS_KEY_HOME = 1u << 12, PCSX2GS_KEY_END = 1u << 13,
    PCSX2GS_KEY_A = 1u << 14, PCSX2GS_KEY_C = 1u << 15, PCSX2GS_KEY_V = 1u << 16, PCSX2GS_KEY_X = 1u << 17,
    PCSX2GS_KEY_Z = 1u << 18, PCSX2GS_KEY_Y = 1u << 19,
    PCSX2GS_PAD_UP = 1u << 0, PCSX2GS_PAD_DOWN = 1u << 1, PCSX2GS_PAD_LEFT = 1u << 2, PCSX2GS_PAD_RIGHT = 1u << 3,
    PCSX2GS_PAD_ACCEPT = 1u << 4, PCSX2GS_PAD_BACK = 1u << 5, PCSX2GS_PAD_L1 = 1u << 6, PCSX2GS_PAD_R1 = 1u << 7,
};

typedef struct Pcsx2GsApi
{
    uint32_t version;
    // Creates the device and the renderer (DX11). Returns 0 on failure.
    int (*open)(const Pcsx2GsOpenParams *params);
    void (*close)(void);
    // GIF data in stream order (all paths merged), whole qwords; a tag may continue in the next call.
    void (*gif)(const uint8_t *data, uint32_t qwc);
    // End of a field: copies the registers into the GS's register block, composes the output and presents.
    void (*vsync)(const Pcsx2GsPrivRegs *regs);
    // GS reset (CSR.RESET).
    void (*reset)(void);
    // Local -> host transfer started by TRXDIR = 1 (already sent through gif): reads the next qwc qwords.
    void (*read_fifo)(uint8_t *dst, uint32_t qwc);
    // The window's client size changed.
    void (*resize)(uint32_t width, uint32_t height);
    // Internal resolution multiplier.
    void (*set_scale)(float scale);
    // Replaces the GS local memory (4 MB, the GS's own layout) and drops what the renderer derived from it (a save
    // state was loaded). The GS registers are reset too; games send them again with their next draws.
    void (*load_vram)(const uint8_t *data, uint32_t size);
    // Copies the GS local memory (4 MB) into dst, after writing back what only the GPU has (render targets): for a
    // save state. Returns the bytes copied.
    uint32_t (*save_vram)(uint8_t *dst, uint32_t size);
    // Reads a local -> host transfer's area as it is now (draws flushed, render targets written back), without the
    // GS's own transfer state: for reads the port serves from a cache. Returns the bytes written to dst.
    uint32_t (*read_local)(uint8_t *dst, uint32_t size, uint64_t bitbltbuf, uint64_t trxpos, uint64_t trxreg);
    // On-screen text drawn over the image at each present (UTF-8; NULL or "" = none): top = a message box at the top
    // left (top_rgba = its background color, R in the low byte; top_alpha fades it), bottom = a line at the bottom left
    // (the FPS counter). Unlike the other calls, any thread may call it.
    void (*set_osd)(const char *top, uint32_t top_rgba, float top_alpha, const char *bottom);
    // Debug: writes the image the GS shows now (internal resolution, before window scaling) as a 24-bit .bmp, or
    // an opaque PNG when path ends in .png (a DLL with pcsx2gs_dod_capture).
    int (*snapshot)(const char *path);
    // In-game menu: draw = NULL hides it. Any thread.
    void (*set_menu)(Pcsx2GsMenuFn draw, void *user);
    void (*menu_input)(const Pcsx2GsMenuInput *input);
} Pcsx2GsApi;

typedef const Pcsx2GsApi *(*Pcsx2GsGetApiFn)(uint32_t version);

// [doc-recomp] Separate export pcsx2gs_doc_menu_chars (patch 0018): characters typed while the menu is open (Unicode
// code points, as the window's WM_CHAR gives them), for the text_box being typed in. Any thread; queued for the next
// frame.
typedef void (*Pcsx2GsMenuCharsFn)(const uint32_t *codepoints, uint32_t count);

// [DoD] Separate export (diagnostics, the F8 capture; the table above stays the same): into dir, the draw table
// (dod_draws.tsv + dod_draws_summary.txt), each frame's output and, without PCSX2GS_DOD_CAPTURE_LIGHT, PCSX2's
// per-draw info of the next `frames` frames (1-8), started at the next vsync; images as PNG. Any thread.
#define PCSX2GS_DOD_CAPTURE_LIGHT 1u
// A/B (frames = 2): baseline then forced-off frame. A disabled/unqualified profile stays off in both.
// Adjacent frames can differ in animation/RT contents; this is not frozen-state replay.
#define PCSX2GS_DOD_CAPTURE_AB 2u
typedef void (*Pcsx2GsDodCaptureFn)(const char *dir, uint32_t frames, uint32_t flags);

#ifdef __cplusplus
}
#endif
