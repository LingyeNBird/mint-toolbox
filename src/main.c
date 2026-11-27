#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdbool.h>
#include <stdint.h>
#include <ctype.h>
#include <unistd.h>
#include <signal.h>
#include <time.h>
#include <dlfcn.h>
#include <math.h>
#include <errno.h>
#include <sys/stat.h>

#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>

#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>
#include <pango/pangocairo.h>

#include "items.h"

#ifndef APP_VERSION
#define APP_VERSION       "1.4.0"
#endif

/* Runtime IPC paths */
#define PID_FILE          "/tmp/mint-toolbox.pid"
#define RESULT_FILE       "/tmp/mint-toolbox-result.txt"
#define RESULT_TMP_FILE   "/tmp/mint-toolbox-result.txt.tmp"
#define INPUT_MODE_FILE   "/tmp/mint-toolbox.input"
#define INPUT_EVENTS_FILE "/tmp/mint-toolbox.events"

/* Limits */
#define MAX_RECENT        48
#define MAX_PHRASES       256
#define MAX_SEARCH_RES    120

/* Window & restrained floating panel geometry (outer margin holds true ARGB drop shadow) */
#define SHADOW_PAD  14
#define PANEL_W     620
#define PANEL_H     456
#define WIN_W       (PANEL_W + SHADOW_PAD * 2)
#define WIN_H       (PANEL_H + SHADOW_PAD * 2)
#define PX          SHADOW_PAD
#define PY          SHADOW_PAD
#define CORNER_R    14.0

#define SEARCH_H    46
#define TABBAR_H    38
#define SUBBAR_H    34
#define FOOTER_H    34
#define GRID_TOP    (PY + SEARCH_H + TABBAR_H + SUBBAR_H + 4)
#define GRID_BOTTOM (PY + PANEL_H - FOOTER_H - 4)
#define GRID_H      (GRID_BOTTOM - GRID_TOP)
#define PAD_X       16

/* Cross-distro generic font fallback chains */
#define DEFAULT_UI_FONT    "Noto Sans CJK SC, WenQuanYi Micro Hei, Sans"
#define DEFAULT_EMOJI_FONT "Noto Color Emoji"
#define DEFAULT_NERD_FONT  "Symbols Nerd Font Mono, Symbols Nerd Font"

typedef struct { double r, g, b, a; } Color;

typedef struct {
    const char *name;
    bool is_light;
    Color bg_top;
    Color bg_bot;
    Color header_bg;
    Color footer_bg;
    Color border;
    Color divider;
    Color accent;
    Color accent_hi;
    Color accent_lo;
    Color accent_soft;
    Color accent_text;
    Color tile_top;
    Color tile_bot;
    Color tile_hover;
    Color well_bg;
    Color text;
    Color text_sub;
    Color text_muted;
    Color close_hover;
} Theme;

static const Theme THEME_PRESETS[] = {
    {
        .name        = "mint-dark-green", /* 碧月青 · 暗夜翡翠质感 */
        .is_light    = false,
        .bg_top      = {0x1e/255.0, 0x22/255.0, 0x21/255.0, 0.97},
        .bg_bot      = {0x17/255.0, 0x1a/255.0, 0x19/255.0, 0.98},
        .header_bg   = {0x1a/255.0, 0x1e/255.0, 0x1d/255.0, 0.92},
        .footer_bg   = {0x15/255.0, 0x18/255.0, 0x17/255.0, 0.96},
        .border      = {0x39/255.0, 0x45/255.0, 0x40/255.0, 1.0},
        .divider     = {0x2b/255.0, 0x33/255.0, 0x30/255.0, 1.0},
        .accent      = {0x1c/255.0, 0xc8/255.0, 0x83/255.0, 1.0},
        .accent_hi   = {0x2d/255.0, 0xe0/255.0, 0x99/255.0, 1.0},
        .accent_lo   = {0x14/255.0, 0xa8/255.0, 0x6d/255.0, 1.0},
        .accent_soft = {0x1c/255.0, 0xc8/255.0, 0x83/255.0, 0.16},
        .accent_text = {0x08/255.0, 0x22/255.0, 0x18/255.0, 1.0},
        .tile_top    = {0x2a/255.0, 0x30/255.0, 0x2e/255.0, 0.96},
        .tile_bot    = {0x24/255.0, 0x29/255.0, 0x27/255.0, 0.96},
        .tile_hover  = {0x23/255.0, 0x3c/255.0, 0x33/255.0, 1.0},
        .well_bg     = {0x12/255.0, 0x15/255.0, 0x14/255.0, 0.72},
        .text        = {0xed/255.0, 0xf2/255.0, 0xf0/255.0, 1.0},
        .text_sub    = {0x9d/255.0, 0xab/255.0, 0xa5/255.0, 1.0},
        .text_muted  = {0x72/255.0, 0x80/255.0, 0x7a/255.0, 1.0},
        .close_hover = {0xe0/255.0, 0x52/255.0, 0x52/255.0, 1.0},
    },
    {
        .name        = "mint-light-green", /* 碧皓青 · 冰瓷薄荷质感 */
        .is_light    = true,
        .bg_top      = {0xf7/255.0, 0xfa/255.0, 0xf8/255.0, 0.98},
        .bg_bot      = {0xed/255.0, 0xf3/255.0, 0xf0/255.0, 0.99},
        .header_bg   = {0xf2/255.0, 0xf7/255.0, 0xf4/255.0, 0.95},
        .footer_bg   = {0xe9/255.0, 0xf0/255.0, 0xec/255.0, 0.97},
        .border      = {0xc5/255.0, 0xd4/255.0, 0xcc/255.0, 1.0},
        .divider     = {0xd7/255.0, 0xe3/255.0, 0xdc/255.0, 1.0},
        .accent      = {0x1e/255.0, 0xa8/255.0, 0x71/255.0, 1.0},
        .accent_hi   = {0x2b/255.0, 0xbe/255.0, 0x83/255.0, 1.0},
        .accent_lo   = {0x16/255.0, 0x91/255.0, 0x5f/255.0, 1.0},
        .accent_soft = {0x1e/255.0, 0xa8/255.0, 0x71/255.0, 0.14},
        .accent_text = {0xff/255.0, 0xff/255.0, 0xff/255.0, 1.0},
        .tile_top    = {0xff/255.0, 0xff/255.0, 0xff/255.0, 1.0},
        .tile_bot    = {0xf9/255.0, 0xfc/255.0, 0xfa/255.0, 1.0},
        .tile_hover  = {0xe6/255.0, 0xf7/255.0, 0xef/255.0, 1.0},
        .well_bg     = {0xe2/255.0, 0xeb/255.0, 0xe6/255.0, 0.72},
        .text        = {0x1f/255.0, 0x29/255.0, 0x24/255.0, 1.0},
        .text_sub    = {0x53/255.0, 0x64/255.0, 0x5c/255.0, 1.0},
        .text_muted  = {0x7c/255.0, 0x8d/255.0, 0x85/255.0, 1.0},
        .close_hover = {0xe0/255.0, 0x52/255.0, 0x52/255.0, 1.0},
    },
    {
        .name        = "mint-dark-blue", /* 黑水鸭 */
        .is_light    = false,
        .bg_top      = {0x1d/255.0, 0x22/255.0, 0x26/255.0, 0.97},
        .bg_bot      = {0x16/255.0, 0x1a/255.0, 0x1e/255.0, 0.98},
        .header_bg   = {0x19/255.0, 0x1e/255.0, 0x22/255.0, 0.92},
        .footer_bg   = {0x14/255.0, 0x18/255.0, 0x1b/255.0, 0.96},
        .border      = {0x35/255.0, 0x42/255.0, 0x4a/255.0, 1.0},
        .divider     = {0x29/255.0, 0x33/255.0, 0x39/255.0, 1.0},
        .accent      = {0x1a/255.0, 0xc0/255.0, 0xc6/255.0, 1.0},
        .accent_hi   = {0x2e/255.0, 0xd8/255.0, 0xde/255.0, 1.0},
        .accent_lo   = {0x12/255.0, 0x9e/255.0, 0xa3/255.0, 1.0},
        .accent_soft = {0x1a/255.0, 0xc0/255.0, 0xc6/255.0, 0.16},
        .accent_text = {0x07/255.0, 0x20/255.0, 0x22/255.0, 1.0},
        .tile_top    = {0x28/255.0, 0x2f/255.0, 0x35/255.0, 0.96},
        .tile_bot    = {0x22/255.0, 0x28/255.0, 0x2d/255.0, 0.96},
        .tile_hover  = {0x20/255.0, 0x3c/255.0, 0x42/255.0, 1.0},
        .well_bg     = {0x11/255.0, 0x15/255.0, 0x18/255.0, 0.72},
        .text        = {0xec/255.0, 0xf2/255.0, 0xf5/255.0, 1.0},
        .text_sub    = {0x9a/255.0, 0xa9/255.0, 0xb2/255.0, 1.0},
        .text_muted  = {0x6f/255.0, 0x7e/255.0, 0x87/255.0, 1.0},
        .close_hover = {0xe0/255.0, 0x52/255.0, 0x52/255.0, 1.0},
    },
    {
        .name        = "mint-light-blue", /* 蓝水鸭 */
        .is_light    = true,
        .bg_top      = {0xf6/255.0, 0xf8/255.0, 0xfc/255.0, 0.98},
        .bg_bot      = {0xec/255.0, 0xf0/255.0, 0xf7/255.0, 0.99},
        .header_bg   = {0xf0/255.0, 0xf4/255.0, 0xfa/255.0, 0.95},
        .footer_bg   = {0xe8/255.0, 0xed/255.0, 0xf5/255.0, 0.97},
        .border      = {0xc5/255.0, 0xd0/255.0, 0xe0/255.0, 1.0},
        .divider     = {0xd7/255.0, 0xe0/255.0, 0xed/255.0, 1.0},
        .accent      = {0x4a/255.0, 0x82/255.0, 0xe8/255.0, 1.0},
        .accent_hi   = {0x62/255.0, 0x97/255.0, 0xf4/255.0, 1.0},
        .accent_lo   = {0x39/255.0, 0x6f/255.0, 0xd4/255.0, 1.0},
        .accent_soft = {0x4a/255.0, 0x82/255.0, 0xe8/255.0, 0.14},
        .accent_text = {0xff/255.0, 0xff/255.0, 0xff/255.0, 1.0},
        .tile_top    = {0xff/255.0, 0xff/255.0, 0xff/255.0, 1.0},
        .tile_bot    = {0xf8/255.0, 0xfa/255.0, 0xfd/255.0, 1.0},
        .tile_hover  = {0xe8/255.0, 0xf1/255.0, 0xfe/255.0, 1.0},
        .well_bg     = {0xe1/255.0, 0xe8/255.0, 0xf2/255.0, 0.72},
        .text        = {0x1e/255.0, 0x26/255.0, 0x33/255.0, 1.0},
        .text_sub    = {0x52/255.0, 0x60/255.0, 0x75/255.0, 1.0},
        .text_muted  = {0x7c/255.0, 0x89/255.0, 0x9e/255.0, 1.0},
        .close_hover = {0xe0/255.0, 0x52/255.0, 0x52/255.0, 1.0},
    },
    {
        .name        = "nord", /* 远山 */
        .is_light    = true,
        .bg_top      = {0xef/255.0, 0xf2/255.0, 0xf7/255.0, 0.98},
        .bg_bot      = {0xe5/255.0, 0xe9/255.0, 0xf0/255.0, 0.99},
        .header_bg   = {0xe9/255.0, 0xed/255.0, 0xf4/255.0, 0.95},
        .footer_bg   = {0xe2/255.0, 0xe7/255.0, 0xef/255.0, 0.97},
        .border      = {0xc4/255.0, 0xce/255.0, 0xdc/255.0, 1.0},
        .divider     = {0xd6/255.0, 0xdd/255.0, 0xe8/255.0, 1.0},
        .accent      = {0x5e/255.0, 0x81/255.0, 0xac/255.0, 1.0},
        .accent_hi   = {0x70/255.0, 0x95/255.0, 0xc2/255.0, 1.0},
        .accent_lo   = {0x4c/255.0, 0x6e/255.0, 0x96/255.0, 1.0},
        .accent_soft = {0x88/255.0, 0xc0/255.0, 0xd0/255.0, 0.24},
        .accent_text = {0xff/255.0, 0xff/255.0, 0xff/255.0, 1.0},
        .tile_top    = {0xfb/255.0, 0xfc/255.0, 0xfe/255.0, 1.0},
        .tile_bot    = {0xf4/255.0, 0xf6/255.0, 0xfa/255.0, 1.0},
        .tile_hover  = {0xe3/255.0, 0xee/255.0, 0xf3/255.0, 1.0},
        .well_bg     = {0xdc/255.0, 0xe3/255.0, 0xed/255.0, 0.72},
        .text        = {0x2e/255.0, 0x34/255.0, 0x40/255.0, 1.0},
        .text_sub    = {0x4c/255.0, 0x56/255.0, 0x6a/255.0, 1.0},
        .text_muted  = {0x6c/255.0, 0x76/255.0, 0x8a/255.0, 1.0},
        .close_hover = {0xbf/255.0, 0x61/255.0, 0x6a/255.0, 1.0},
    },
    {
        .name        = "mojave-dark", /* 沙漠夜 */
        .is_light    = false,
        .bg_top      = {0x22/255.0, 0x20/255.0, 0x1e/255.0, 0.97},
        .bg_bot      = {0x19/255.0, 0x17/255.0, 0x16/255.0, 0.98},
        .header_bg   = {0x1d/255.0, 0x1b/255.0, 0x19/255.0, 0.92},
        .footer_bg   = {0x17/255.0, 0x16/255.0, 0x14/255.0, 0.96},
        .border      = {0x42/255.0, 0x3e/255.0, 0x39/255.0, 1.0},
        .divider     = {0x31/255.0, 0x2e/255.0, 0x2a/255.0, 1.0},
        .accent      = {0x0a/255.0, 0x84/255.0, 0xff/255.0, 1.0},
        .accent_hi   = {0x2e/255.0, 0x9a/255.0, 0xff/255.0, 1.0},
        .accent_lo   = {0x00/255.0, 0x6b/255.0, 0xd6/255.0, 1.0},
        .accent_soft = {0x0a/255.0, 0x84/255.0, 0xff/255.0, 0.20},
        .accent_text = {0xff/255.0, 0xff/255.0, 0xff/255.0, 1.0},
        .tile_top    = {0x2e/255.0, 0x2b/255.0, 0x28/255.0, 0.96},
        .tile_bot    = {0x27/255.0, 0x24/255.0, 0x22/255.0, 0.96},
        .tile_hover  = {0x22/255.0, 0x36/255.0, 0x4c/255.0, 1.0},
        .well_bg     = {0x13/255.0, 0x12/255.0, 0x10/255.0, 0.72},
        .text        = {0xf2/255.0, 0xf0/255.0, 0xee/255.0, 1.0},
        .text_sub    = {0xaa/255.0, 0xa7/255.0, 0xa3/255.0, 1.0},
        .text_muted  = {0x7e/255.0, 0x7b/255.0, 0x77/255.0, 1.0},
        .close_hover = {0xe0/255.0, 0x52/255.0, 0x52/255.0, 1.0},
    },
};

typedef struct { double x, y, w, h; } Rect;

typedef struct {
    char label[64];
    char value[128];
} TimeEntry;

typedef enum {
    KIND_EMOJI    = 0,
    KIND_KAOMOJI  = 1,
    KIND_SYMBOL   = 2,
    KIND_NERDFONT = 3,
    KIND_TIME     = 4,
    KIND_PHRASE   = 5
} ItemKind;

static const char *KIND_BADGE_NAMES[6] = {
    "Emoji", "颜文字", "符号", "Nerd", "时间", "短语"
};

typedef struct {
    ItemKind kind;
    char text[256];
    char desc[128];
} RecentItem;

typedef struct {
    char text[256];
    char desc[128];
} PhraseItem;

typedef struct {
    ItemKind kind;
    char text[256];
    char desc[128];
} SearchResult;

typedef enum {
    TAB_RECENT   = 0,
    TAB_EMOJI    = 1,
    TAB_KAOMOJI  = 2,
    TAB_SYMBOLS  = 3,
    TAB_NERDFONT = 4,
    TAB_PHRASES  = 5,
    TAB_TIME     = 6,
    TAB_COUNT    = 7
} MainTab;

#define THEME_PRESET_COUNT ((int)(sizeof(THEME_PRESETS) / sizeof(THEME_PRESETS[0])))

static const char *THEME_LABELS[] = {
    "碧月青", "碧皓青", "黑水鸭", "蓝水鸭", "远山", "沙漠夜"
};

static const char *MAIN_TAB_KEYS[TAB_COUNT] = {
    "recent", "emoji", "kaomoji", "symbols", "nerdfont", "phrases", "time"
};

static const char *MAIN_TAB_NAMES[TAB_COUNT] = {
    "最近", "Emoji", "颜文字", "符号", "Nerd", "短语", "时间"
};

typedef enum {
    INPUT_NONE        = 0,
    INPUT_SEARCH      = 1,
    INPUT_PHRASE_TEXT = 2,
    INPUT_PHRASE_DESC = 3
} InputMode;

typedef struct {
    Theme theme;
    char ui_font[160];
    char emoji_font[96];
    char nerd_font[128];

    MainTab tab;
    MainTab default_tab;
    int sub_idx[TAB_COUNT];
    int scroll_y;
    int max_scroll;
    int hover_tab;
    int hover_sub;
    int hover_item;
    int last_footer_item;
    int hover_del_idx;
    int flash_item;
    int flash_ticks;
    bool hover_close;
    bool hover_settings;
    bool hover_clear;
    bool hover_search;
    bool hover_search_clear;
    bool hover_add_phrase;
    bool hover_edit_phrase;

    /* Dedicated Add-Phrase Modal state */
    bool phrase_modal_open;
    int phrase_modal_field; /* 0 = content, 1 = desc */
    char phrase_text_buf[256];
    char phrase_desc_buf[128];
    bool hover_modal_close;
    bool hover_modal_cancel;
    bool hover_modal_save;

    /* Compact Settings Modal state */
    bool settings_modal_open;
    bool hover_set_close;
    int hover_set_theme;
    int hover_set_tab;
    bool hover_set_cfg;
    bool hover_set_done;

    Rect tab_track_rect;
    Rect tab_rects[TAB_COUNT];
    Rect sub_rects[10];
    int sub_count;
    Rect close_rect;
    Rect settings_btn_rect;
    Rect clear_rect;
    Rect search_rect;
    Rect search_clear_rect;
    Rect add_phrase_rect;
    Rect edit_phrase_rect;

    /* Modal layout rects */
    Rect modal_rect;
    Rect modal_close_rect;
    Rect modal_field1_rect;
    Rect modal_field2_rect;
    Rect modal_cancel_rect;
    Rect modal_save_rect;

    /* Settings modal layout rects */
    Rect set_modal_rect;
    Rect set_close_rect;
    Rect set_theme_rects[6];
    Rect set_tab_rects[TAB_COUNT];
    Rect set_cfg_rect;
    Rect set_done_rect;

    /* Rime-proxied search/input state */
    InputMode input_mode;
    char search_buf[256];
    char input_preedit[128];
    SearchResult search_res[MAX_SEARCH_RES];
    int search_count;

    TimeEntry time_entries[12];
    int time_count;

    RecentItem recents[MAX_RECENT];
    int recent_count;

    PhraseItem phrases[MAX_PHRASES];
    int phrase_count;

    /* Dragging */
    bool dragging;
    int drag_start_root_x;
    int drag_start_root_y;
    int win_x;
    int win_y;

    bool has_argb;
} AppState;

static volatile sig_atomic_t g_should_quit = 0;

static void handle_signal(int sig) {
    (void)sig;
    g_should_quit = 1;
}

static bool rect_contains(Rect r, double x, double y) {
    return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
}

static void rounded_rect(cairo_t *cr, double x, double y, double w, double h, double r) {
    if (r > w / 2.0) r = w / 2.0;
    if (r > h / 2.0) r = h / 2.0;
    cairo_new_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2.0, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2.0);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2.0, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 3.0 * M_PI / 2.0);
    cairo_close_path(cr);
}

static void set_color(cairo_t *cr, Color c) {
    cairo_set_source_rgba(cr, c.r, c.g, c.b, c.a);
}

static void set_hover_tint(cairo_t *cr, const Theme *th, double alpha_dark, double alpha_light) {
    if (th->is_light) cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, alpha_light);
    else cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, alpha_dark);
}

static bool parse_hex_color(const char *str, Color *out) {
    if (!str) return false;
    while (*str == ' ' || *str == '\t') str++;
    if (*str == '#') str++;
    size_t len = strlen(str);
    while (len > 0 && isspace((unsigned char)str[len - 1])) len--;
    if (len != 6 && len != 8) return false;
    unsigned int val = 0;
    for (size_t i = 0; i < len; i++) {
        char c = str[i];
        unsigned int d;
        if (c >= '0' && c <= '9') d = (unsigned int)(c - '0');
        else if (c >= 'a' && c <= 'f') d = (unsigned int)(c - 'a' + 10);
        else if (c >= 'A' && c <= 'F') d = (unsigned int)(c - 'A' + 10);
        else return false;
        val = (val << 4) | d;
    }
    if (len == 6) {
        out->r = ((val >> 16) & 0xff) / 255.0;
        out->g = ((val >> 8) & 0xff) / 255.0;
        out->b = (val & 0xff) / 255.0;
        out->a = 1.0;
    } else {
        out->r = ((val >> 24) & 0xff) / 255.0;
        out->g = ((val >> 16) & 0xff) / 255.0;
        out->b = ((val >> 8) & 0xff) / 255.0;
        out->a = (val & 0xff) / 255.0;
    }
    return true;
}

static bool apply_theme_preset(AppState *st, const char *name) {
    if (!name || !name[0]) return false;
    int n = (int)(sizeof(THEME_PRESETS) / sizeof(THEME_PRESETS[0]));
    for (int i = 0; i < n; i++) {
        if (strcasecmp(THEME_PRESETS[i].name, name) == 0) {
            st->theme = THEME_PRESETS[i];
            return true;
        }
    }
    return false;
}

static MainTab parse_tab_name(const char *s, MainTab fallback) {
    if (!s || !s[0]) return fallback;
    if (strcasecmp(s, "recent") == 0 || strcmp(s, "0") == 0) return TAB_RECENT;
    if (strcasecmp(s, "emoji") == 0 || strcmp(s, "1") == 0) return TAB_EMOJI;
    if (strcasecmp(s, "kaomoji") == 0 || strcmp(s, "2") == 0) return TAB_KAOMOJI;
    if (strcasecmp(s, "symbols") == 0 || strcmp(s, "3") == 0) return TAB_SYMBOLS;
    if (strcasecmp(s, "nerdfont") == 0 || strcasecmp(s, "nerd") == 0 || strcmp(s, "4") == 0) return TAB_NERDFONT;
    if (strcasecmp(s, "phrases") == 0 || strcasecmp(s, "phrase") == 0 || strcmp(s, "5") == 0) return TAB_PHRASES;
    if (strcasecmp(s, "time") == 0 || strcmp(s, "6") == 0) return TAB_TIME;
    return fallback;
}

static char *trim_ws(char *s) {
    while (*s && isspace((unsigned char)*s)) s++;
    size_t len = strlen(s);
    while (len > 0 && isspace((unsigned char)s[len - 1])) s[--len] = '\0';
    return s;
}

static void utf8_pop_char(char *buf) {
    size_t len = strlen(buf);
    if (len == 0) return;
    while (len > 0 && ((unsigned char)buf[len - 1] & 0xC0) == 0x80) len--;
    if (len > 0) len--;
    buf[len] = '\0';
}

static void str_append_safe(char *dst, size_t dst_sz, const char *src) {
    size_t cur = strlen(dst);
    if (cur + 1 >= dst_sz) return;
    strncat(dst, src, dst_sz - cur - 1);
}

/* ==================== Config & Custom Phrases ==================== */

static void ensure_config_dir(void) {
    const char *home = getenv("HOME");
    if (!home || !home[0]) return;
    char dir[512];
    snprintf(dir, sizeof(dir), "%s/.config", home);
    mkdir(dir, 0755);
    snprintf(dir, sizeof(dir), "%s/.config/mint-toolbox", home);
    mkdir(dir, 0755);
}

static void get_phrases_path(char *buf, size_t sz) {
    const char *home = getenv("HOME");
    if (!home || !home[0]) home = "/tmp";
    snprintf(buf, sz, "%s/.config/mint-toolbox/phrases.tsv", home);
}

static void get_config_path(char *buf, size_t sz) {
    const char *home = getenv("HOME");
    if (!home || !home[0]) home = "/tmp";
    snprintf(buf, sz, "%s/.config/mint-toolbox/config.ini", home);
}

static void save_config_key(const char *key, const char *val) {
    if (!key || !key[0] || !val) return;
    ensure_config_dir();
    char path[512], tmp_path[540];
    get_config_path(path, sizeof(path));
    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", path);

    char lines[256][512];
    int nlines = 0;
    bool replaced = false;

    FILE *fp = fopen(path, "r");
    if (fp) {
        char buf[512];
        while (nlines < 255 && fgets(buf, sizeof(buf), fp)) {
            size_t len = strlen(buf);
            while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r')) buf[--len] = '\0';
            char copy[512];
            snprintf(copy, sizeof(copy), "%s", buf);
            char *s = trim_ws(copy);
            bool match = false;
            if (s[0] && s[0] != '#' && s[0] != ';' && s[0] != '[') {
                char *eq = strchr(s, '=');
                if (eq) {
                    *eq = '\0';
                    if (strcasecmp(trim_ws(s), key) == 0) match = true;
                }
            }
            if (match && !replaced) {
                snprintf(lines[nlines++], sizeof(lines[0]), "%s=%s", key, val);
                replaced = true;
            } else if (!match) {
                snprintf(lines[nlines++], sizeof(lines[0]), "%s", buf);
            }
        }
        fclose(fp);
    } else {
        snprintf(lines[nlines++], sizeof(lines[0]), "# mint-toolbox 配置文件");
    }

    if (!replaced && nlines < 256) {
        snprintf(lines[nlines++], sizeof(lines[0]), "%s=%s", key, val);
    }

    FILE *out = fopen(tmp_path, "w");
    if (!out) return;
    for (int i = 0; i < nlines; i++) {
        fprintf(out, "%s\n", lines[i]);
    }
    fclose(out);
    rename(tmp_path, path);
}

static void open_config_file_external(const AppState *st) {
    ensure_config_dir();
    char path[512];
    get_config_path(path, sizeof(path));
    if (access(path, F_OK) != 0) {
        save_config_key("theme", st->theme.name ? st->theme.name : "mint-dark-green");
        save_config_key("default_tab", MAIN_TAB_KEYS[st->default_tab]);
    }
    char cmd[2048];
    snprintf(cmd, sizeof(cmd),
             "(xdg-open \"%s\" || antigravity \"%s\" || code \"%s\") >/dev/null 2>&1 &",
             path, path, path);
    int rc = system(cmd);
    (void)rc;
}

static void load_config(AppState *st) {
    const char *home = getenv("HOME");
    if (!home || !home[0]) return;
    char path[512];
    get_config_path(path, sizeof(path));
    FILE *fp = fopen(path, "r");
    if (!fp) return;

    char line[512];
    while (fgets(line, sizeof(line), fp)) {
        char *s = trim_ws(line);
        if (!s[0] || s[0] == '#' || s[0] == ';' || s[0] == '[') continue;
        char *eq = strchr(s, '=');
        if (!eq) continue;
        *eq++ = '\0';
        char *k = trim_ws(s);
        char *v = trim_ws(eq);

        if (strcasecmp(k, "theme") == 0) apply_theme_preset(st, v);
        else if (strcasecmp(k, "default_tab") == 0) {
            st->default_tab = parse_tab_name(v, st->default_tab);
            st->tab = st->default_tab;
        }
        else if (strcasecmp(k, "font") == 0 && v[0]) snprintf(st->ui_font, sizeof(st->ui_font), "%s", v);
        else if (strcasecmp(k, "emoji_font") == 0 && v[0]) snprintf(st->emoji_font, sizeof(st->emoji_font), "%s", v);
        else if (strcasecmp(k, "nerd_font") == 0 && v[0]) snprintf(st->nerd_font, sizeof(st->nerd_font), "%s", v);
        else if (strcasecmp(k, "bg") == 0) {
            if (parse_hex_color(v, &st->theme.bg_top)) st->theme.bg_bot = st->theme.bg_top;
        }
        else if (strcasecmp(k, "header_bg") == 0) parse_hex_color(v, &st->theme.header_bg);
        else if (strcasecmp(k, "footer_bg") == 0) parse_hex_color(v, &st->theme.footer_bg);
        else if (strcasecmp(k, "border") == 0) parse_hex_color(v, &st->theme.border);
        else if (strcasecmp(k, "divider") == 0) parse_hex_color(v, &st->theme.divider);
        else if (strcasecmp(k, "accent") == 0) {
            if (parse_hex_color(v, &st->theme.accent)) {
                st->theme.accent_hi = st->theme.accent;
                st->theme.accent_lo = st->theme.accent;
                st->theme.accent_soft = st->theme.accent;
                st->theme.accent_soft.a = 0.18;
            }
        }
        else if (strcasecmp(k, "accent_text") == 0) parse_hex_color(v, &st->theme.accent_text);
        else if (strcasecmp(k, "tile_bg") == 0) {
            if (parse_hex_color(v, &st->theme.tile_top)) st->theme.tile_bot = st->theme.tile_top;
        }
        else if (strcasecmp(k, "tile_hover") == 0) parse_hex_color(v, &st->theme.tile_hover);
        else if (strcasecmp(k, "text") == 0) parse_hex_color(v, &st->theme.text);
        else if (strcasecmp(k, "text_sub") == 0) parse_hex_color(v, &st->theme.text_sub);
        else if (strcasecmp(k, "text_muted") == 0) parse_hex_color(v, &st->theme.text_muted);
    }
    fclose(fp);
}

static void load_phrases(AppState *st) {
    st->phrase_count = 0;
    char path[512];
    get_phrases_path(path, sizeof(path));
    FILE *fp = fopen(path, "r");
    if (!fp) return;

    char line[512];
    while (st->phrase_count < MAX_PHRASES && fgets(line, sizeof(line), fp)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
        char *s = line;
        while (*s == ' ') s++;
        if (!s[0] || s[0] == '#') continue;

        char *tab = strchr(s, '\t');
        PhraseItem *pi = &st->phrases[st->phrase_count++];
        if (tab) {
            *tab++ = '\0';
            snprintf(pi->text, sizeof(pi->text), "%s", s);
            snprintf(pi->desc, sizeof(pi->desc), "%s", tab);
        } else {
            snprintf(pi->text, sizeof(pi->text), "%s", s);
            snprintf(pi->desc, sizeof(pi->desc), "常用短语");
        }
    }
    fclose(fp);
}

static void save_phrases(const AppState *st) {
    ensure_config_dir();
    char path[512], tmp_path[540];
    get_phrases_path(path, sizeof(path));
    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", path);
    FILE *fp = fopen(tmp_path, "w");
    if (!fp) return;
    fprintf(fp, "# mint-toolbox 自定义短语（格式：上屏内容<Tab>备注说明）\n");
    for (int i = 0; i < st->phrase_count; i++) {
        fprintf(fp, "%s\t%s\n", st->phrases[i].text, st->phrases[i].desc);
    }
    fclose(fp);
    rename(tmp_path, path);
}

static void add_phrase(AppState *st, const char *text, const char *desc) {
    if (!text || !text[0] || st->phrase_count >= MAX_PHRASES) return;
    for (int i = st->phrase_count; i > 0; i--) {
        st->phrases[i] = st->phrases[i - 1];
    }
    snprintf(st->phrases[0].text, sizeof(st->phrases[0].text), "%s", text);
    snprintf(st->phrases[0].desc, sizeof(st->phrases[0].desc), "%s", (desc && desc[0]) ? desc : "常用短语");
    st->phrase_count++;
    save_phrases(st);
}

static void delete_phrase(AppState *st, int idx) {
    if (idx < 0 || idx >= st->phrase_count) return;
    for (int i = idx; i < st->phrase_count - 1; i++) {
        st->phrases[i] = st->phrases[i + 1];
    }
    st->phrase_count--;
    save_phrases(st);
}

static void open_phrases_file_external(void) {
    ensure_config_dir();
    char path[512];
    get_phrases_path(path, sizeof(path));
    if (access(path, F_OK) != 0) {
        FILE *fp = fopen(path, "w");
        if (fp) {
            fprintf(fp, "# mint-toolbox 自定义短语（格式：上屏内容<Tab>备注说明）\n");
            fprintf(fp, "收到，马上处理！\t工作回复\n");
            fclose(fp);
        }
    }
    char cmd[2048];
    snprintf(cmd, sizeof(cmd),
             "(xdg-open \"%s\" || antigravity \"%s\" || code \"%s\") >/dev/null 2>&1 &",
             path, path, path);
    int rc = system(cmd);
    (void)rc;
}

/* ==================== Recent History Persistence ==================== */

static void get_recent_path(char *buf, size_t sz) {
    const char *home = getenv("HOME");
    if (!home || !home[0]) home = "/tmp";
    snprintf(buf, sz, "%s/.local/share/mint-toolbox/recent.tsv", home);
}

static void ensure_recent_dir(void) {
    const char *home = getenv("HOME");
    if (!home || !home[0]) return;
    char dir[512];
    snprintf(dir, sizeof(dir), "%s/.local", home);
    mkdir(dir, 0755);
    snprintf(dir, sizeof(dir), "%s/.local/share", home);
    mkdir(dir, 0755);
    snprintf(dir, sizeof(dir), "%s/.local/share/mint-toolbox", home);
    mkdir(dir, 0755);
}

static void load_recents(AppState *st) {
    st->recent_count = 0;
    char path[512];
    get_recent_path(path, sizeof(path));
    FILE *fp = fopen(path, "r");
    if (!fp) return;
    char line[512];
    while (st->recent_count < MAX_RECENT && fgets(line, sizeof(line), fp)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
        char *t1 = strchr(line, '\t');
        if (!t1) continue;
        *t1++ = '\0';
        char *t2 = strchr(t1, '\t');
        if (!t2) continue;
        *t2++ = '\0';
        int k = atoi(line);
        if (k < KIND_EMOJI || k > KIND_PHRASE) k = KIND_SYMBOL;
        if (!t1[0]) continue;
        RecentItem *ri = &st->recents[st->recent_count++];
        ri->kind = (ItemKind)k;
        snprintf(ri->text, sizeof(ri->text), "%s", t1);
        snprintf(ri->desc, sizeof(ri->desc), "%s", t2);
    }
    fclose(fp);
}

static void save_recents(const AppState *st) {
    ensure_recent_dir();
    char path[512], tmp_path[540];
    get_recent_path(path, sizeof(path));
    snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", path);
    FILE *fp = fopen(tmp_path, "w");
    if (!fp) return;
    for (int i = 0; i < st->recent_count; i++) {
        fprintf(fp, "%d\t%s\t%s\n", (int)st->recents[i].kind, st->recents[i].text, st->recents[i].desc);
    }
    fclose(fp);
    rename(tmp_path, path);
}

static void add_recent(AppState *st, ItemKind kind, const char *text, const char *desc) {
    if (!text || !text[0]) return;
    RecentItem item;
    item.kind = kind;
    snprintf(item.text, sizeof(item.text), "%s", text);
    snprintf(item.desc, sizeof(item.desc), "%s", desc ? desc : "");

    int found = -1;
    for (int i = 0; i < st->recent_count; i++) {
        if (strcmp(st->recents[i].text, item.text) == 0) {
            found = i;
            break;
        }
    }
    if (found >= 0) {
        for (int i = found; i > 0; i--) st->recents[i] = st->recents[i - 1];
        st->recents[0] = item;
    } else {
        int lim = st->recent_count < MAX_RECENT ? st->recent_count : MAX_RECENT - 1;
        for (int i = lim; i > 0; i--) st->recents[i] = st->recents[i - 1];
        st->recents[0] = item;
        if (st->recent_count < MAX_RECENT) st->recent_count++;
    }
    save_recents(st);
}

/* ==================== Time Entries ==================== */

static void refresh_time_entries(AppState *st) {
    time_t now = time(NULL);
    struct tm lt;
    localtime_r(&now, &lt);

    static const char *WEEKDAYS_CN[7] = {
        "星期日", "星期一", "星期二", "星期三", "星期四", "星期五", "星期六"
    };
    static const char *WEEKDAYS_SHORT[7] = {
        "周日", "周一", "周二", "周三", "周四", "周五", "周六"
    };

    int n = 0;
    snprintf(st->time_entries[n].label, sizeof(st->time_entries[n].label), "标准日期");
    strftime(st->time_entries[n].value, sizeof(st->time_entries[n].value), "%Y-%m-%d", &lt);
    n++;

    snprintf(st->time_entries[n].label, sizeof(st->time_entries[n].label), "中文日期");
    snprintf(st->time_entries[n].value, sizeof(st->time_entries[n].value),
             "%04d年%02d月%02d日", lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday);
    n++;

    snprintf(st->time_entries[n].label, sizeof(st->time_entries[n].label), "日期时间");
    strftime(st->time_entries[n].value, sizeof(st->time_entries[n].value), "%Y-%m-%d %H:%M", &lt);
    n++;

    snprintf(st->time_entries[n].label, sizeof(st->time_entries[n].label), "精确到秒");
    strftime(st->time_entries[n].value, sizeof(st->time_entries[n].value), "%Y-%m-%d %H:%M:%S", &lt);
    n++;

    snprintf(st->time_entries[n].label, sizeof(st->time_entries[n].label), "当前时间");
    strftime(st->time_entries[n].value, sizeof(st->time_entries[n].value), "%H:%M", &lt);
    n++;

    snprintf(st->time_entries[n].label, sizeof(st->time_entries[n].label), "时间（含秒）");
    strftime(st->time_entries[n].value, sizeof(st->time_entries[n].value), "%H:%M:%S", &lt);
    n++;

    snprintf(st->time_entries[n].label, sizeof(st->time_entries[n].label), "星期");
    snprintf(st->time_entries[n].value, sizeof(st->time_entries[n].value), "%s", WEEKDAYS_CN[lt.tm_wday]);
    n++;

    snprintf(st->time_entries[n].label, sizeof(st->time_entries[n].label), "日期 + 星期");
    snprintf(st->time_entries[n].value, sizeof(st->time_entries[n].value),
             "%04d-%02d-%02d %s", lt.tm_year + 1900, lt.tm_mon + 1, lt.tm_mday, WEEKDAYS_SHORT[lt.tm_wday]);
    n++;

    snprintf(st->time_entries[n].label, sizeof(st->time_entries[n].label), "斜杠日期");
    strftime(st->time_entries[n].value, sizeof(st->time_entries[n].value), "%Y/%m/%d", &lt);
    n++;

    snprintf(st->time_entries[n].label, sizeof(st->time_entries[n].label), "紧凑日期");
    strftime(st->time_entries[n].value, sizeof(st->time_entries[n].value), "%Y%m%d", &lt);
    n++;

    snprintf(st->time_entries[n].label, sizeof(st->time_entries[n].label), "ISO 8601");
    strftime(st->time_entries[n].value, sizeof(st->time_entries[n].value), "%Y-%m-%dT%H:%M:%S", &lt);
    n++;

    snprintf(st->time_entries[n].label, sizeof(st->time_entries[n].label), "Unix 时间戳");
    snprintf(st->time_entries[n].value, sizeof(st->time_entries[n].value), "%lld", (long long)now);
    n++;

    st->time_count = n;
}

/* ==================== Rime-Proxied Input, Search & Dedicated Phrase Modal ==================== */

static void set_input_mode(AppState *st, InputMode mode) {
    st->input_mode = mode;
    st->input_preedit[0] = '\0';
    unlink(INPUT_EVENTS_FILE);
    if (mode == INPUT_NONE) {
        unlink(INPUT_MODE_FILE);
    } else {
        FILE *fp = fopen(INPUT_MODE_FILE, "w");
        if (fp) {
            const char *tag = (mode == INPUT_SEARCH) ? "search"
                            : (mode == INPUT_PHRASE_TEXT) ? "phrase_text" : "phrase_desc";
            fprintf(fp, "%s\n", tag);
            fclose(fp);
        }
    }
}

static void open_phrase_modal(AppState *st) {
    st->phrase_modal_open = true;
    st->phrase_modal_field = 0;
    st->phrase_text_buf[0] = '\0';
    st->phrase_desc_buf[0] = '\0';
    st->hover_modal_close = false;
    st->hover_modal_cancel = false;
    st->hover_modal_save = false;
    set_input_mode(st, INPUT_PHRASE_TEXT);
}

static void close_phrase_modal(AppState *st) {
    st->phrase_modal_open = false;
    st->phrase_text_buf[0] = '\0';
    st->phrase_desc_buf[0] = '\0';
    st->input_preedit[0] = '\0';
    set_input_mode(st, INPUT_NONE);
}

static bool commit_phrase_modal(AppState *st) {
    char tmp_text[256], tmp_desc[128];
    snprintf(tmp_text, sizeof(tmp_text), "%s", st->phrase_text_buf);
    snprintf(tmp_desc, sizeof(tmp_desc), "%s", st->phrase_desc_buf);
    char *t = trim_ws(tmp_text);
    char *d = trim_ws(tmp_desc);
    if (!t[0]) return false;
    add_phrase(st, t, d);
    close_phrase_modal(st);
    st->tab = TAB_PHRASES;
    st->scroll_y = 0;
    return true;
}

static bool is_search_active(const AppState *st) {
    return (!st->phrase_modal_open) && (st->input_mode == INPUT_SEARCH) &&
           (st->search_buf[0] != '\0' || st->input_preedit[0] != '\0');
}

static bool search_already_added(const AppState *st, const char *text) {
    for (int i = 0; i < st->search_count; i++) {
        if (strcmp(st->search_res[i].text, text) == 0) return true;
    }
    return false;
}

static void push_search_match(AppState *st, ItemKind kind, const char *text, const char *desc, const char *query) {
    if (st->search_count >= MAX_SEARCH_RES) return;
    bool hit = (strcasestr(desc, query) != NULL) || (strcasestr(text, query) != NULL);
    if (!hit) return;
    if (search_already_added(st, text)) return;
    SearchResult *r = &st->search_res[st->search_count++];
    r->kind = kind;
    snprintf(r->text, sizeof(r->text), "%s", text);
    snprintf(r->desc, sizeof(r->desc), "%s", desc);
}

static const SubCategory *get_sub_categories(MainTab tab, int *count_out);

static void run_search(AppState *st) {
    st->search_count = 0;
    st->scroll_y = 0;
    st->hover_item = -1;
    st->last_footer_item = -1;

    char query[384];
    snprintf(query, sizeof(query), "%s%s", st->search_buf, st->input_preedit);
    char *q = trim_ws(query);
    if (!q[0]) return;

    for (int i = 0; i < st->phrase_count; i++) {
        push_search_match(st, KIND_PHRASE, st->phrases[i].text, st->phrases[i].desc, q);
    }

    struct { MainTab tab; ItemKind kind; } sources[4] = {
        { TAB_NERDFONT, KIND_NERDFONT },
        { TAB_EMOJI,    KIND_EMOJI    },
        { TAB_KAOMOJI,  KIND_KAOMOJI  },
        { TAB_SYMBOLS,  KIND_SYMBOL   },
    };
    for (int s = 0; s < 4; s++) {
        int sc = 0;
        const SubCategory *cats = get_sub_categories(sources[s].tab, &sc);
        for (int c = 0; c < sc; c++) {
            for (int i = 0; i < cats[c].count; i++) {
                push_search_match(st, sources[s].kind, cats[c].items[i].text, cats[c].items[i].desc, q);
                if (st->search_count >= MAX_SEARCH_RES) return;
            }
        }
    }

    for (int i = 0; i < st->time_count; i++) {
        push_search_match(st, KIND_TIME, st->time_entries[i].value, st->time_entries[i].label, q);
    }
}

static bool process_rime_input_events(AppState *st) {
    if (st->input_mode == INPUT_NONE) return false;
    if (access(INPUT_EVENTS_FILE, F_OK) != 0) return false;

    char tmp_ev[128];
    snprintf(tmp_ev, sizeof(tmp_ev), "/tmp/mint-toolbox.events.%d", (int)getpid());
    if (rename(INPUT_EVENTS_FILE, tmp_ev) != 0) return false;

    FILE *fp = fopen(tmp_ev, "r");
    if (!fp) {
        unlink(tmp_ev);
        return false;
    }

    bool changed = false;
    char line[512];
    while (fgets(line, sizeof(line), fp)) {
        size_t len = strlen(line);
        while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = '\0';
        if (!line[0]) continue;

        char *target_buf = NULL;
        size_t target_sz = 0;
        if (st->input_mode == INPUT_SEARCH) {
            target_buf = st->search_buf; target_sz = sizeof(st->search_buf);
        } else if (st->input_mode == INPUT_PHRASE_TEXT) {
            target_buf = st->phrase_text_buf; target_sz = sizeof(st->phrase_text_buf);
        } else if (st->input_mode == INPUT_PHRASE_DESC) {
            target_buf = st->phrase_desc_buf; target_sz = sizeof(st->phrase_desc_buf);
        }

        if (strncmp(line, "TEXT\t", 5) == 0 && target_buf) {
            str_append_safe(target_buf, target_sz, line + 5);
            st->input_preedit[0] = '\0';
            changed = true;
        } else if (strncmp(line, "PREEDIT\t", 8) == 0) {
            snprintf(st->input_preedit, sizeof(st->input_preedit), "%.120s", line + 8);
            changed = true;
        } else if (strcmp(line, "PREEDIT") == 0) {
            if (st->input_preedit[0] != '\0') {
                st->input_preedit[0] = '\0';
                changed = true;
            }
        } else if (strcmp(line, "BS") == 0 && target_buf) {
            if (st->input_preedit[0] != '\0') st->input_preedit[0] = '\0';
            else utf8_pop_char(target_buf);
            changed = true;
        } else if (strcmp(line, "TAB") == 0 && st->phrase_modal_open) {
            st->phrase_modal_field = 1 - st->phrase_modal_field;
            set_input_mode(st, st->phrase_modal_field == 0 ? INPUT_PHRASE_TEXT : INPUT_PHRASE_DESC);
            changed = true;
        } else if (strcmp(line, "ENTER") == 0 && st->phrase_modal_open) {
            if (st->phrase_modal_field == 0) {
                char check[256];
                snprintf(check, sizeof(check), "%s", st->phrase_text_buf);
                if (trim_ws(check)[0]) {
                    st->phrase_modal_field = 1;
                    set_input_mode(st, INPUT_PHRASE_DESC);
                    changed = true;
                }
            } else {
                commit_phrase_modal(st);
                changed = true;
            }
        } else if (strcmp(line, "ESC") == 0) {
            if (st->phrase_modal_open) {
                close_phrase_modal(st);
            } else {
                st->search_buf[0] = '\0';
                st->input_preedit[0] = '\0';
                st->search_count = 0;
                set_input_mode(st, INPUT_NONE);
            }
            changed = true;
        }
    }

    fclose(fp);
    unlink(tmp_ev);

    if (changed && st->input_mode == INPUT_SEARCH) {
        run_search(st);
    }
    return changed;
}

/* ==================== Category & Grid Helpers ==================== */

static const SubCategory *get_sub_categories(MainTab tab, int *count_out) {
    switch (tab) {
        case TAB_EMOJI:
            *count_out = (int)(sizeof(EMOJI_CATS) / sizeof(EMOJI_CATS[0]));
            return EMOJI_CATS;
        case TAB_KAOMOJI:
            *count_out = (int)(sizeof(KAO_CATS) / sizeof(KAO_CATS[0]));
            return KAO_CATS;
        case TAB_SYMBOLS:
            *count_out = (int)(sizeof(SYM_CATS) / sizeof(SYM_CATS[0]));
            return SYM_CATS;
        case TAB_NERDFONT:
            *count_out = (int)(sizeof(NERDFONT_CATS) / sizeof(NERDFONT_CATS[0]));
            return NERDFONT_CATS;
        default:
            *count_out = 0;
            return NULL;
    }
}

static void get_grid_metrics(const AppState *st, int *cols, int *cell_w, int *cell_h, int *gap) {
    int usable_w = PANEL_W - PAD_X * 2 - 8;
    if (is_search_active(st)) {
        *cols = 6;
        *gap = 6;
        *cell_w = (usable_w - (*cols - 1) * (*gap)) / (*cols);
        *cell_h = 46;
        return;
    }
    MainTab tab = st->tab;
    if (tab == TAB_EMOJI || tab == TAB_SYMBOLS || tab == TAB_NERDFONT) {
        *cols = 10;
        *gap = 6;
        *cell_w = (usable_w - (*cols - 1) * (*gap)) / (*cols);
        *cell_h = 46;
    } else if (tab == TAB_RECENT) {
        *cols = 6;
        *gap = 6;
        *cell_w = (usable_w - (*cols - 1) * (*gap)) / (*cols);
        *cell_h = 46;
    } else if (tab == TAB_KAOMOJI) {
        *cols = 3;
        *gap = 8;
        *cell_w = (usable_w - (*cols - 1) * (*gap)) / (*cols);
        *cell_h = 40;
    } else {
        /* Single-column airy list rows for Phrases & Time */
        *cols = 1;
        *gap = 2;
        *cell_w = usable_w;
        *cell_h = 40;
    }
}

static int get_current_item_count(const AppState *st) {
    if (is_search_active(st)) return st->search_count;
    if (st->tab == TAB_RECENT) return st->recent_count;
    if (st->tab == TAB_PHRASES) return st->phrase_count;
    if (st->tab == TAB_TIME) return st->time_count;
    int sc = 0;
    const SubCategory *cats = get_sub_categories(st->tab, &sc);
    if (!cats || sc <= 0) return 0;
    int idx = st->sub_idx[st->tab];
    if (idx < 0 || idx >= sc) idx = 0;
    return cats[idx].count;
}

static const char *get_item_info(const AppState *st, int i, const char **desc_out, ItemKind *kind_out) {
    if (is_search_active(st)) {
        if (i < 0 || i >= st->search_count) return NULL;
        if (desc_out) *desc_out = st->search_res[i].desc;
        if (kind_out) *kind_out = st->search_res[i].kind;
        return st->search_res[i].text;
    }
    if (st->tab == TAB_RECENT) {
        if (i < 0 || i >= st->recent_count) return NULL;
        if (desc_out) *desc_out = st->recents[i].desc;
        if (kind_out) *kind_out = st->recents[i].kind;
        return st->recents[i].text;
    }
    if (st->tab == TAB_PHRASES) {
        if (i < 0 || i >= st->phrase_count) return NULL;
        if (desc_out) *desc_out = st->phrases[i].desc;
        if (kind_out) *kind_out = KIND_PHRASE;
        return st->phrases[i].text;
    }
    if (st->tab == TAB_TIME) {
        if (i < 0 || i >= st->time_count) return NULL;
        if (desc_out) *desc_out = st->time_entries[i].label;
        if (kind_out) *kind_out = KIND_TIME;
        return st->time_entries[i].value;
    }
    int sc = 0;
    const SubCategory *cats = get_sub_categories(st->tab, &sc);
    if (!cats || sc <= 0) return NULL;
    int idx = st->sub_idx[st->tab];
    if (idx < 0 || idx >= sc) idx = 0;
    if (i < 0 || i >= cats[idx].count) return NULL;
    if (desc_out) *desc_out = cats[idx].items[i].desc;
    if (kind_out) {
        if (st->tab == TAB_EMOJI) *kind_out = KIND_EMOJI;
        else if (st->tab == TAB_KAOMOJI) *kind_out = KIND_KAOMOJI;
        else if (st->tab == TAB_NERDFONT) *kind_out = KIND_NERDFONT;
        else *kind_out = KIND_SYMBOL;
    }
    return cats[idx].items[i].text;
}

static void compute_layout(AppState *st) {
    /* Top flush search bar + window close button */
    st->close_rect        = (Rect){ PX + PANEL_W - 40, PY + 8, 30, 30 };
    st->search_clear_rect = (Rect){ PX + PANEL_W - 92, PY + 11, 38, 24 };
    st->search_rect       = (Rect){ PX + 8, PY + 4, PANEL_W - 56, SEARCH_H - 8 };

    /* Second row: clean underline navigation tabs + subtle settings icon at far right */
    double tab_y = PY + SEARCH_H;
    double tws[TAB_COUNT] = { 50, 58, 64, 50, 56, 50, 50 };
    double tx = PX + PAD_X - 4;
    st->tab_track_rect    = (Rect){ PX, tab_y, PANEL_W, TABBAR_H };
    st->settings_btn_rect = (Rect){ PX + PANEL_W - 39, tab_y + 5, 28, 28 };
    for (int i = 0; i < TAB_COUNT; i++) {
        st->tab_rects[i] = (Rect){ tx, tab_y, tws[i], TABBAR_H };
        tx += tws[i] + 6;
    }

    /* Third row: quiet sub-category / action bar */
    double sub_bar_y = PY + SEARCH_H + TABBAR_H + 6;
    st->clear_rect        = (Rect){ PX + PANEL_W - PAD_X - 52, sub_bar_y, 52, 24 };
    st->edit_phrase_rect  = (Rect){ PX + PANEL_W - PAD_X - 66, sub_bar_y, 66, 24 };
    st->add_phrase_rect   = (Rect){ PX + PANEL_W - PAD_X - 140, sub_bar_y, 66, 24 };

    int sc = 0;
    const SubCategory *cats = get_sub_categories(st->tab, &sc);
    st->sub_count = is_search_active(st) ? 0 : sc;
    double sx = PX + PAD_X - 4;
    for (int i = 0; i < st->sub_count && i < 10; i++) {
        int len = (int)strlen(cats[i].name);
        double sw = (len <= 6) ? 54 : (len <= 9 ? 66 : 78);
        st->sub_rects[i] = (Rect){ sx, sub_bar_y, sw, 24 };
        sx += sw + 4;
    }

    /* Dedicated Add-Phrase Modal layout (centered inside panel) */
    double mw = 420, mh = 244;
    double mx = PX + (PANEL_W - mw) / 2.0;
    double my = PY + (PANEL_H - mh) / 2.0;
    st->modal_rect        = (Rect){ mx, my, mw, mh };
    st->modal_close_rect  = (Rect){ mx + mw - 36, my + 12, 26, 26 };
    st->modal_field1_rect = (Rect){ mx + 22, my + 74, mw - 44, 36 };
    st->modal_field2_rect = (Rect){ mx + 22, my + 140, mw - 44, 36 };
    st->modal_save_rect   = (Rect){ mx + mw - 110, my + mh - 46, 88, 32 };
    st->modal_cancel_rect = (Rect){ mx + mw - 186, my + mh - 46, 68, 32 };

    /* Compact Settings Modal layout (centered inside panel) */
    double smw = 446, smh = 274;
    double smx = PX + (PANEL_W - smw) / 2.0;
    double smy = PY + (PANEL_H - smh) / 2.0;
    st->set_modal_rect = (Rect){ smx, smy, smw, smh };
    st->set_close_rect = (Rect){ smx + smw - 36, smy + 12, 26, 26 };
    double tcw = 126, tch = 36, tgx = 12, tgy = 10;
    for (int i = 0; i < THEME_PRESET_COUNT && i < 6; i++) {
        int r = i / 3, c = i % 3;
        st->set_theme_rects[i] = (Rect){ smx + 22 + c * (tcw + tgx), smy + 72 + r * (tch + tgy), tcw, tch };
    }
    double dtw = 54, dtg = 4;
    for (int i = 0; i < TAB_COUNT; i++) {
        st->set_tab_rects[i] = (Rect){ smx + 22 + i * (dtw + dtg), smy + 186, dtw, 28 };
    }
    st->set_cfg_rect  = (Rect){ smx + 18, smy + smh - 42, 96, 28 };
    st->set_done_rect = (Rect){ smx + smw - 86, smy + smh - 42, 64, 28 };

    int count = get_current_item_count(st);
    int cols, cw, ch, gap;
    get_grid_metrics(st, &cols, &cw, &ch, &gap);
    int rows = (count + cols - 1) / cols;
    int content_h = rows > 0 ? (rows * ch + (rows - 1) * gap + 8) : 0;
    st->max_scroll = content_h > GRID_H ? (content_h - GRID_H) : 0;
    if (st->scroll_y < 0) st->scroll_y = 0;
    if (st->scroll_y > st->max_scroll) st->scroll_y = st->max_scroll;
}

static Rect get_phrase_del_rect(Rect row) {
    return (Rect){ row.x + row.w - 28, row.y + (row.h - 20) / 2.0, 20, 20 };
}

/* ==================== Text Drawing ==================== */

static void make_font_str(char *buf, size_t sz, const char *family, const char *style_size) {
    snprintf(buf, sz, "%s %s", family, style_size);
}

static void draw_text_centered(cairo_t *cr, const char *font_str, const char *text,
                               Rect r, Color col, bool ellipsis) {
    PangoLayout *layout = pango_cairo_create_layout(cr);
    PangoFontDescription *desc = pango_font_description_from_string(font_str);
    pango_layout_set_font_description(layout, desc);
    pango_font_description_free(desc);
    pango_layout_set_text(layout, text, -1);
    if (ellipsis) {
        pango_layout_set_width(layout, (int)((r.w - 8) * PANGO_SCALE));
        pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);
        pango_layout_set_alignment(layout, PANGO_ALIGN_CENTER);
    }

    int pw = 0, ph = 0;
    pango_layout_get_pixel_size(layout, &pw, &ph);
    double dx = ellipsis ? (r.x + 4) : (r.x + (r.w - pw) / 2.0);
    double dy = r.y + (r.h - ph) / 2.0;

    set_color(cr, col);
    cairo_move_to(cr, dx, dy);
    pango_cairo_show_layout(cr, layout);
    g_object_unref(layout);
}

static void draw_text_left(cairo_t *cr, const char *font_str, const char *text,
                           double x, double y, double max_w, Color col) {
    PangoLayout *layout = pango_cairo_create_layout(cr);
    PangoFontDescription *desc = pango_font_description_from_string(font_str);
    pango_layout_set_font_description(layout, desc);
    pango_font_description_free(desc);
    pango_layout_set_text(layout, text, -1);
    if (max_w > 0) {
        pango_layout_set_width(layout, (int)(max_w * PANGO_SCALE));
        pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);
    }
    set_color(cr, col);
    cairo_move_to(cr, x, y);
    pango_cairo_show_layout(cr, layout);
    g_object_unref(layout);
}

static void draw_text_right(cairo_t *cr, const char *font_str, const char *text,
                            double x, double y, double w, Color col) {
    PangoLayout *layout = pango_cairo_create_layout(cr);
    PangoFontDescription *desc = pango_font_description_from_string(font_str);
    pango_layout_set_font_description(layout, desc);
    pango_font_description_free(desc);
    pango_layout_set_text(layout, text, -1);
    pango_layout_set_width(layout, (int)(w * PANGO_SCALE));
    pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);
    pango_layout_set_alignment(layout, PANGO_ALIGN_RIGHT);
    set_color(cr, col);
    cairo_move_to(cr, x, y);
    pango_cairo_show_layout(cr, layout);
    g_object_unref(layout);
}

static void draw_soft_shadow(cairo_t *cr, double x, double y, double w, double h, double r, double strength) {
    for (int i = 6; i >= 1; i--) {
        double spread = i * 2.0;
        double alpha = strength * (0.045 / (double)i);
        rounded_rect(cr, x - spread * 0.5, y - spread * 0.2 + i * 0.9, w + spread, h + spread, r + spread * 0.45);
        cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, alpha);
        cairo_fill(cr);
    }
}

static void draw_search_icon(cairo_t *cr, Rect r, Color col) {
    double cx = r.x + r.w * 0.5 - 1.5;
    double cy = r.y + r.h * 0.5 - 1.5;
    double rad = 5.0;
    cairo_save(cr);
    set_color(cr, col);
    cairo_set_line_width(cr, 1.55);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_new_path(cr);
    cairo_arc(cr, cx, cy, rad, 0, 2 * M_PI);
    cairo_stroke(cr);
    cairo_new_path(cr);
    cairo_move_to(cr, cx + rad * 0.72, cy + rad * 0.72);
    cairo_line_to(cr, cx + rad * 0.72 + 4.0, cy + rad * 0.72 + 4.0);
    cairo_stroke(cr);
    cairo_restore(cr);
}

static void draw_settings_icon(cairo_t *cr, Rect r, Color col) {
    double cx = r.x + r.w * 0.5;
    double cy = r.y + r.h * 0.5;
    double x0 = cx - 6.0, x1 = cx + 6.0;
    double y1 = cy - 3.2, y2 = cy + 3.2;
    double k1 = cx + 2.2, k2 = cx - 2.2;
    double kr = 2.0;

    cairo_save(cr);
    set_color(cr, col);
    cairo_set_line_width(cr, 1.35);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);

    /* Top slider track + hollow thumb */
    cairo_new_path(cr);
    cairo_move_to(cr, x0, y1); cairo_line_to(cr, k1 - kr - 0.8, y1);
    cairo_move_to(cr, k1 + kr + 0.8, y1); cairo_line_to(cr, x1, y1);
    cairo_stroke(cr);
    cairo_new_path(cr);
    cairo_arc(cr, k1, y1, kr, 0, 2 * M_PI);
    cairo_stroke(cr);

    /* Bottom slider track + hollow thumb */
    cairo_new_path(cr);
    cairo_move_to(cr, x0, y2); cairo_line_to(cr, k2 - kr - 0.8, y2);
    cairo_move_to(cr, k2 + kr + 0.8, y2); cairo_line_to(cr, x1, y2);
    cairo_stroke(cr);
    cairo_new_path(cr);
    cairo_arc(cr, k2, y2, kr, 0, 2 * M_PI);
    cairo_stroke(cr);

    cairo_restore(cr);
}

static void draw_close_x(cairo_t *cr, Rect r, Color col) {
    cairo_save(cr);
    cairo_new_path(cr);
    set_color(cr, col);
    cairo_set_line_width(cr, 1.65);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    double cx = r.x + r.w / 2.0;
    double cy = r.y + r.h / 2.0;
    cairo_move_to(cr, cx - 4.2, cy - 4.2);
    cairo_line_to(cr, cx + 4.2, cy + 4.2);
    cairo_move_to(cr, cx + 4.2, cy - 4.2);
    cairo_line_to(cr, cx - 4.2, cy + 4.2);
    cairo_stroke(cr);
    cairo_restore(cr);
}

/* ==================== Dedicated Phrase Composer Modal ==================== */

static void render_phrase_modal(cairo_t *cr, const AppState *st,
                                const char *f_title, const char *f_lbl,
                                const char *f_val, const char *f_btn, const char *f_btn_b) {
    const Theme *th = &st->theme;

    /* Calm scrim over panel */
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, th->is_light ? 0.30 : 0.60);
    cairo_rectangle(cr, PX, PY, PANEL_W, PANEL_H);
    cairo_fill(cr);

    Rect m = st->modal_rect;
    draw_soft_shadow(cr, m.x, m.y, m.w, m.h, 12.0, th->is_light ? 1.2 : 2.2);

    /* Flat elevated modal surface */
    rounded_rect(cr, m.x, m.y, m.w, m.h, 12.0);
    set_color(cr, th->bg_top);
    cairo_fill_preserve(cr);
    set_color(cr, th->border);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    /* Modal header */
    draw_text_left(cr, f_title, "新建常用短语", m.x + 22, m.y + 18, 220, th->text);
    if (st->hover_modal_close) {
        rounded_rect(cr, st->modal_close_rect.x, st->modal_close_rect.y,
                     st->modal_close_rect.w, st->modal_close_rect.h, 6);
        set_hover_tint(cr, th, 0.10, 0.07);
        cairo_fill(cr);
    }
    draw_close_x(cr, st->modal_close_rect, st->hover_modal_close ? th->text : th->text_muted);

    /* Field 1: 短语内容 (neutral label, restrained 1px focus border) */
    bool f1_active = (st->phrase_modal_field == 0);
    draw_text_left(cr, f_lbl, "短语内容", m.x + 22, m.y + 52, 200, th->text_sub);
    Rect r1 = st->modal_field1_rect;
    rounded_rect(cr, r1.x, r1.y, r1.w, r1.h, 7);
    set_color(cr, th->well_bg);
    cairo_fill_preserve(cr);
    set_color(cr, f1_active ? th->accent : th->divider);
    cairo_set_line_width(cr, f1_active ? 1.25 : 1.0);
    cairo_stroke(cr);

    char d1[400];
    if (st->phrase_text_buf[0] || (f1_active && st->input_preedit[0])) {
        snprintf(d1, sizeof(d1), "%s%s%s", st->phrase_text_buf, f1_active ? st->input_preedit : "", f1_active ? "|" : "");
        draw_text_left(cr, f_val, d1, r1.x + 11, r1.y + 9, r1.w - 22, th->text);
    } else {
        draw_text_left(cr, f_val, "输入中文或英文短语...",
                       r1.x + 11, r1.y + 9, r1.w - 22, th->text_muted);
    }

    /* Field 2: 备注说明 */
    bool f2_active = (st->phrase_modal_field == 1);
    draw_text_left(cr, f_lbl, "备注说明（可选）", m.x + 22, m.y + 118, 220, th->text_sub);
    Rect r2 = st->modal_field2_rect;
    rounded_rect(cr, r2.x, r2.y, r2.w, r2.h, 7);
    set_color(cr, th->well_bg);
    cairo_fill_preserve(cr);
    set_color(cr, f2_active ? th->accent : th->divider);
    cairo_set_line_width(cr, f2_active ? 1.25 : 1.0);
    cairo_stroke(cr);

    char d2[280];
    if (st->phrase_desc_buf[0] || (f2_active && st->input_preedit[0])) {
        snprintf(d2, sizeof(d2), "%s%s%s", st->phrase_desc_buf, f2_active ? st->input_preedit : "", f2_active ? "|" : "");
        draw_text_left(cr, f_val, d2, r2.x + 11, r2.y + 9, r2.w - 22, th->text);
    } else {
        draw_text_left(cr, f_val, "例如：工作回复（留空默认“常用短语”）",
                       r2.x + 11, r2.y + 9, r2.w - 22, th->text_muted);
    }

    /* Action buttons: ghost Cancel + flat solid Save */
    Rect rc = st->modal_cancel_rect;
    if (st->hover_modal_cancel) {
        rounded_rect(cr, rc.x, rc.y, rc.w, rc.h, 7);
        set_hover_tint(cr, th, 0.08, 0.06);
        cairo_fill(cr);
    }
    draw_text_centered(cr, f_btn, "取消", rc, st->hover_modal_cancel ? th->text : th->text_sub, false);

    bool can_save = (st->phrase_text_buf[0] != '\0');
    Rect rs = st->modal_save_rect;
    rounded_rect(cr, rs.x, rs.y, rs.w, rs.h, 7);
    if (can_save) {
        set_color(cr, st->hover_modal_save ? th->accent_hi : th->accent);
        cairo_fill(cr);
        draw_text_centered(cr, f_btn_b, "保存短语", rs, th->accent_text, false);
    } else {
        set_hover_tint(cr, th, 0.08, 0.07);
        cairo_fill(cr);
        draw_text_centered(cr, f_btn_b, "保存短语", rs, th->text_muted, false);
    }
}

/* ==================== Compact Settings Modal ==================== */

static void render_settings_modal(cairo_t *cr, const AppState *st,
                                  const char *f_title, const char *f_lbl,
                                  const char *f_btn, const char *f_btn_b) {
    const Theme *th = &st->theme;

    /* Calm scrim over panel */
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, th->is_light ? 0.30 : 0.60);
    cairo_rectangle(cr, PX, PY, PANEL_W, PANEL_H);
    cairo_fill(cr);

    Rect m = st->set_modal_rect;
    draw_soft_shadow(cr, m.x, m.y, m.w, m.h, 12.0, th->is_light ? 1.2 : 2.2);

    /* Flat elevated modal surface */
    rounded_rect(cr, m.x, m.y, m.w, m.h, 12.0);
    set_color(cr, th->bg_top);
    cairo_fill_preserve(cr);
    set_color(cr, th->border);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    /* Modal header */
    draw_text_left(cr, f_title, "外观与偏好", m.x + 22, m.y + 18, 220, th->text);
    if (st->hover_set_close) {
        rounded_rect(cr, st->set_close_rect.x, st->set_close_rect.y,
                     st->set_close_rect.w, st->set_close_rect.h, 6);
        set_hover_tint(cr, th, 0.10, 0.07);
        cairo_fill(cr);
    }
    draw_close_x(cr, st->set_close_rect, st->hover_set_close ? th->text : th->text_muted);

    /* Section 1: 主题 (2x3 swatch grid) */
    draw_text_left(cr, f_lbl, "主题配色", m.x + 22, m.y + 50, 200, th->text_sub);
    for (int i = 0; i < THEME_PRESET_COUNT && i < 6; i++) {
        Rect r = st->set_theme_rects[i];
        bool active = (th->name && strcasecmp(th->name, THEME_PRESETS[i].name) == 0);
        bool hovered = (st->hover_set_theme == i);

        rounded_rect(cr, r.x, r.y, r.w, r.h, 8);
        if (active) {
            set_color(cr, th->accent_soft);
            cairo_fill_preserve(cr);
            set_color(cr, th->accent);
            cairo_set_line_width(cr, 1.3);
            cairo_stroke(cr);
        } else {
            if (hovered) {
                set_hover_tint(cr, th, 0.08, 0.055);
            } else {
                set_color(cr, th->well_bg);
            }
            cairo_fill_preserve(cr);
            set_color(cr, th->divider);
            cairo_set_line_width(cr, 1.0);
            cairo_stroke(cr);
        }

        /* Crisp 2-tone split circular swatch (surface + accent) */
        double sx = r.x + 20.0, sy = r.y + r.h * 0.5, sr = 7.5;
        cairo_save(cr);
        cairo_arc(cr, sx, sy, sr, 0, 2 * M_PI);
        cairo_clip(cr);
        set_color(cr, THEME_PRESETS[i].bg_top);
        cairo_rectangle(cr, sx - sr, sy - sr, sr, sr * 2);
        cairo_fill(cr);
        set_color(cr, THEME_PRESETS[i].accent);
        cairo_rectangle(cr, sx, sy - sr, sr, sr * 2);
        cairo_fill(cr);
        cairo_restore(cr);

        cairo_new_path(cr);
        cairo_arc(cr, sx, sy, sr, 0, 2 * M_PI);
        cairo_set_source_rgba(cr, th->is_light ? 0.0 : 1.0,
                              th->is_light ? 0.0 : 1.0,
                              th->is_light ? 0.0 : 1.0, 0.22);
        cairo_set_line_width(cr, 0.9);
        cairo_stroke(cr);

        draw_text_left(cr, active ? f_btn_b : f_btn, THEME_LABELS[i],
                       r.x + 36, r.y + 10, r.w - 44, active ? th->text : th->text_sub);
    }

    /* Section 2: 默认打开标签页 */
    draw_text_left(cr, f_lbl, "默认打开标签页", m.x + 22, m.y + 164, 220, th->text_sub);
    for (int i = 0; i < TAB_COUNT; i++) {
        Rect tr = st->set_tab_rects[i];
        bool active = ((int)st->default_tab == i);
        bool hovered = (st->hover_set_tab == i);
        rounded_rect(cr, tr.x, tr.y, tr.w, tr.h, 6);
        if (active) {
            set_color(cr, th->accent_soft);
            cairo_fill_preserve(cr);
            set_color(cr, th->accent);
            cairo_set_line_width(cr, 1.2);
            cairo_stroke(cr);
            draw_text_centered(cr, f_btn_b, MAIN_TAB_NAMES[i], tr, th->text, false);
        } else {
            if (hovered) {
                set_hover_tint(cr, th, 0.08, 0.055);
                cairo_fill(cr);
            } else {
                set_color(cr, th->well_bg);
                cairo_fill_preserve(cr);
                set_color(cr, th->divider);
                cairo_set_line_width(cr, 0.8);
                cairo_stroke(cr);
            }
            draw_text_centered(cr, f_btn, MAIN_TAB_NAMES[i], tr, hovered ? th->text : th->text_sub, false);
        }
    }

    /* Subtle divider above modal footer */
    set_color(cr, th->divider);
    cairo_rectangle(cr, m.x + 1, m.y + m.h - 52, m.w - 2, 1);
    cairo_fill(cr);

    /* Footer: ghost Open Config + Done button */
    Rect rc = st->set_cfg_rect;
    if (st->hover_set_cfg) {
        rounded_rect(cr, rc.x, rc.y, rc.w, rc.h, 6);
        set_hover_tint(cr, th, 0.08, 0.06);
        cairo_fill(cr);
    }
    draw_text_centered(cr, f_btn, "打开配置文件", rc, st->hover_set_cfg ? th->text : th->text_muted, false);

    Rect rd = st->set_done_rect;
    rounded_rect(cr, rd.x, rd.y, rd.w, rd.h, 6);
    set_color(cr, st->hover_set_done ? th->accent_hi : th->accent);
    cairo_fill(cr);
    draw_text_centered(cr, f_btn_b, "完成", rd, th->accent_text, false);
}

/* ==================== Restrained Native UI Renderer ==================== */

static void render_ui(cairo_t *cr, AppState *st) {
    compute_layout(st);
    const Theme *th = &st->theme;

    char f_title[200], f_tab_b[200], f_tab[200], f_sub_b[200], f_sub[200];
    char f_card_lbl[200], f_card_val[200], f_kao[200], f_sym[200];
    char f_emoji[128], f_nerd[160], f_foot_ui[200], f_foot_em[320], f_foot_nf[320];

    make_font_str(f_title,    sizeof(f_title),    st->ui_font, "Bold 10");
    make_font_str(f_tab_b,    sizeof(f_tab_b),    st->ui_font, "Bold 9");
    make_font_str(f_tab,      sizeof(f_tab),      st->ui_font, "9");
    make_font_str(f_sub_b,    sizeof(f_sub_b),    st->ui_font, "Bold 8.5");
    make_font_str(f_sub,      sizeof(f_sub),      st->ui_font, "8.5");
    make_font_str(f_card_lbl, sizeof(f_card_lbl), st->ui_font, "8.5");
    make_font_str(f_card_val, sizeof(f_card_val), st->ui_font, "9.5");
    make_font_str(f_kao,      sizeof(f_kao),      st->ui_font, "9");
    make_font_str(f_sym,      sizeof(f_sym),      st->ui_font, "13.5");
    make_font_str(f_emoji,    sizeof(f_emoji),    st->emoji_font, "19");
    make_font_str(f_nerd,     sizeof(f_nerd),     st->nerd_font, "17");
    make_font_str(f_foot_ui,  sizeof(f_foot_ui),  st->ui_font, "9");
    snprintf(f_foot_em, sizeof(f_foot_em), "%s, %s 9", st->ui_font, st->emoji_font);
    snprintf(f_foot_nf, sizeof(f_foot_nf), "%s, %s 9.5", st->nerd_font, st->ui_font);

    /* Clear transparent ARGB canvas */
    cairo_save(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
    cairo_paint(cr);
    cairo_restore(cr);

    double r = st->has_argb ? CORNER_R : 0.0;

    /* 1. Soft ARGB drop shadow */
    if (st->has_argb) {
        draw_soft_shadow(cr, PX, PY, PANEL_W, PANEL_H, r, th->is_light ? 1.05 : 1.95);
    }

    /* 2. Clip to clean flat panel surface */
    cairo_save(cr);
    rounded_rect(cr, PX + 0.5, PY + 0.5, PANEL_W - 1.0, PANEL_H - 1.0, r);
    cairo_clip(cr);

    set_color(cr, th->bg_top);
    cairo_rectangle(cr, PX, PY, PANEL_W, PANEL_H);
    cairo_fill(cr);

    bool any_modal = (st->phrase_modal_open || st->settings_modal_open);
    /* ==================== Row 1: Flush Search Bar (Leads the Job) ==================== */
    bool search_focus = (!any_modal && st->input_mode == INPUT_SEARCH);
    Rect sicon_r = { PX + PAD_X - 2, PY + 8, 26, 30 };
    draw_search_icon(cr, sicon_r, search_focus ? th->accent : th->text_muted);

    double stx = PX + PAD_X + 26;
    double sty = PY + 14;
    double stw = PANEL_W - PAD_X - 110;
    if (search_focus) {
        if (st->search_buf[0] || st->input_preedit[0]) {
            char line_txt[420];
            snprintf(line_txt, sizeof(line_txt), "%s%s|", st->search_buf, st->input_preedit);
            draw_text_left(cr, f_card_val, line_txt, stx, sty, stw, th->text);
        } else {
            draw_text_left(cr, f_card_val, "输入中文或英文实时检索全部分类...", stx, sty, stw, th->text_muted);
        }
    } else {
        draw_text_left(cr, f_card_val, "搜索 Emoji、颜文字、符号、Nerd 图标或短语...", stx, sty, stw, th->text_muted);
    }

    if (search_focus) {
        if (st->hover_search_clear) {
            rounded_rect(cr, st->search_clear_rect.x, st->search_clear_rect.y,
                         st->search_clear_rect.w, st->search_clear_rect.h, 6);
            set_hover_tint(cr, th, 0.10, 0.07);
            cairo_fill(cr);
        }
        draw_text_centered(cr, f_sub, "清除", st->search_clear_rect,
                           st->hover_search_clear ? th->text : th->text_muted, false);
        /* Quiet vertical separator between clear-search and close-window */
        set_color(cr, th->divider);
        cairo_rectangle(cr, PX + PANEL_W - 46, PY + 14, 1, 18);
        cairo_fill(cr);
    }

    /* Window close button */
    if (!any_modal && st->hover_close) {
        rounded_rect(cr, st->close_rect.x, st->close_rect.y, st->close_rect.w, st->close_rect.h, 7);
        set_hover_tint(cr, th, 0.10, 0.07);
        cairo_fill(cr);
    }
    draw_close_x(cr, st->close_rect, (!any_modal && st->hover_close) ? th->text : th->text_muted);

    /* Crisp 1px bottom hairline under search bar (accented only when search focused) */
    set_color(cr, search_focus ? th->accent : th->divider);
    cairo_rectangle(cr, PX, PY + SEARCH_H - (search_focus ? 1.5 : 1.0), PANEL_W, search_focus ? 1.5 : 1.0);
    cairo_fill(cr);

    /* ==================== Row 2: Solid Accent Pill Main Tab Strip ==================== */
    double tab_bot_y = PY + SEARCH_H + TABBAR_H;
    set_color(cr, th->divider);
    cairo_rectangle(cr, PX, tab_bot_y - 1.0, PANEL_W, 1.0);
    cairo_fill(cr);

    for (int i = 0; i < TAB_COUNT; i++) {
        Rect tr = st->tab_rects[i];
        Rect pill = { tr.x + 1.0, tr.y + 6.0, tr.w - 2.0, tr.h - 12.0 };
        bool active = (!is_search_active(st) && (int)st->tab == i);
        bool hovered = (!any_modal && st->hover_tab == i);
        if (active) {
            rounded_rect(cr, pill.x, pill.y, pill.w, pill.h, 7.0);
            set_color(cr, th->accent);
            cairo_fill(cr);
            draw_text_centered(cr, f_tab_b, MAIN_TAB_NAMES[i], pill, th->accent_text, false);
        } else {
            if (hovered) {
                rounded_rect(cr, pill.x, pill.y, pill.w, pill.h, 7.0);
                set_hover_tint(cr, th, 0.08, 0.055);
                cairo_fill(cr);
            }
            draw_text_centered(cr, f_tab, MAIN_TAB_NAMES[i], pill,
                               hovered ? th->text_sub : th->text_muted, false);
        }
    }

    /* Subtle restrained settings icon tucked at far right of tab strip */
    if (!any_modal && st->hover_settings) {
        rounded_rect(cr, st->settings_btn_rect.x, st->settings_btn_rect.y,
                     st->settings_btn_rect.w, st->settings_btn_rect.h, 6);
        set_hover_tint(cr, th, 0.09, 0.065);
        cairo_fill(cr);
    }
    draw_settings_icon(cr, st->settings_btn_rect,
                       st->settings_modal_open ? th->accent : ((!any_modal && st->hover_settings) ? th->text : th->text_muted));

    /* ==================== Row 3: Quiet Sub-category / Action Bar ==================== */
    int sc = 0;
    const SubCategory *cats = get_sub_categories(st->tab, &sc);
    double sub_y = PY + SEARCH_H + TABBAR_H + 10;
    if (is_search_active(st)) {
        char info[128];
        snprintf(info, sizeof(info), "匹配结果（%d）", st->search_count);
        draw_text_left(cr, f_sub, info, PX + PAD_X, sub_y, 240, th->text_sub);
    } else if (st->tab == TAB_RECENT) {
        char info[64];
        snprintf(info, sizeof(info), "最近使用（%d）", st->recent_count);
        draw_text_left(cr, f_sub, info, PX + PAD_X, sub_y, 220, th->text_muted);
        if (st->recent_count > 0) {
            if (st->hover_clear) {
                rounded_rect(cr, st->clear_rect.x, st->clear_rect.y, st->clear_rect.w, st->clear_rect.h, 6);
                set_hover_tint(cr, th, 0.08, 0.06);
                cairo_fill(cr);
            }
            draw_text_centered(cr, f_sub, "清空", st->clear_rect,
                               st->hover_clear ? th->text : th->text_muted, false);
        }
    } else if (st->tab == TAB_PHRASES) {
        char info[128];
        snprintf(info, sizeof(info), "自定义短语（%d）", st->phrase_count);
        draw_text_left(cr, f_sub, info, PX + PAD_X, sub_y, 220, th->text_muted);

        /* + 添加 restrained tinted secondary action (main tab owns solid accent) */
        Rect ar = st->add_phrase_rect;
        rounded_rect(cr, ar.x, ar.y, ar.w, ar.h, 6);
        if (st->hover_add_phrase) {
            set_color(cr, th->accent);
            cairo_fill(cr);
            draw_text_centered(cr, f_sub_b, "+ 添加", ar, th->accent_text, false);
        } else {
            set_color(cr, th->accent_soft);
            cairo_fill(cr);
            draw_text_centered(cr, f_sub_b, "+ 添加", ar, th->accent, false);
        }

        /* 编辑文件 quiet ghost button */
        Rect er = st->edit_phrase_rect;
        if (st->hover_edit_phrase) {
            rounded_rect(cr, er.x, er.y, er.w, er.h, 6);
            set_hover_tint(cr, th, 0.08, 0.06);
            cairo_fill(cr);
        }
        draw_text_centered(cr, f_sub, "编辑文件", er, st->hover_edit_phrase ? th->text : th->text_sub, false);
    } else if (st->tab == TAB_TIME) {
        char live_banner[192];
        snprintf(live_banner, sizeof(live_banner), "当前时间  %s",
                 st->time_count > 3 ? st->time_entries[3].value : "");
        draw_text_left(cr, f_sub, live_banner, PX + PAD_X, sub_y, PANEL_W - 32, th->text_muted);
    } else {
        int cur_sub = st->sub_idx[st->tab];
        for (int i = 0; i < sc && i < 10; i++) {
            Rect sbr = st->sub_rects[i];
            bool active = (i == cur_sub);
            bool hovered = (!any_modal && i == st->hover_sub);
            if (active) {
                draw_text_centered(cr, f_sub_b, cats[i].name, sbr, th->text, false);
            } else {
                draw_text_centered(cr, f_sub, cats[i].name, sbr,
                                   hovered ? th->text_sub : th->text_muted, false);
            }
        }
    }

    /* ==================== Airy Borderless Content Canvas ==================== */
    cairo_save(cr);
    cairo_rectangle(cr, PX, GRID_TOP, PANEL_W, GRID_H);
    cairo_clip(cr);

    int count = get_current_item_count(st);
    if (count == 0) {
        Rect empty_r = { PX + PAD_X, GRID_TOP, PANEL_W - PAD_X * 2, GRID_H };
        const char *msg = "暂无内容";
        if (is_search_active(st)) msg = "未找到匹配项，试试其他中文或英文关键词";
        else if (st->tab == TAB_RECENT) msg = "暂无最近记录，点选任意项目后会自动保留在这里";
        else if (st->tab == TAB_PHRASES) msg = "暂无自定义短语，点击右上角「+ 添加」新建";
        draw_text_centered(cr, f_tab, msg, empty_r, th->text_muted, true);
    } else {
        int cols, cw, ch, gap;
        get_grid_metrics(st, &cols, &cw, &ch, &gap);
        bool is_list_view = (!is_search_active(st) && (st->tab == TAB_TIME || st->tab == TAB_PHRASES));

        for (int i = 0; i < count; i++) {
            int row = i / cols;
            int col = i % cols;
            Rect ir = {
                PX + PAD_X + col * (cw + gap),
                GRID_TOP + 2 + row * (ch + gap) - st->scroll_y,
                cw,
                ch
            };
            if (ir.y + ir.h < GRID_TOP || ir.y > GRID_BOTTOM) continue;

            bool hovered = (!any_modal && i == st->hover_item);
            bool flashed = (i == st->flash_item && st->flash_ticks > 0);

            /* Borderless at rest: only hover or click-flash paints a surface */
            if (flashed) {
                rounded_rect(cr, ir.x, ir.y, ir.w, ir.h, is_list_view ? 7.0 : 8.0);
                set_color(cr, th->accent);
                cairo_fill(cr);
            } else if (hovered) {
                rounded_rect(cr, ir.x, ir.y, ir.w, ir.h, is_list_view ? 7.0 : 8.0);
                cairo_set_source_rgba(cr, th->accent.r, th->accent.g, th->accent.b,
                                      th->is_light ? (is_list_view ? 0.12 : 0.15)
                                                   : (is_list_view ? 0.14 : 0.17));
                cairo_fill(cr);
            }

            Color tile_fg = flashed ? th->accent_text : th->text;
            if (is_list_view) {
                const char *lbl = (st->tab == TAB_TIME) ? st->time_entries[i].label : st->phrases[i].desc;
                const char *val = (st->tab == TAB_TIME) ? st->time_entries[i].value : st->phrases[i].text;
                bool show_del = (st->tab == TAB_PHRASES && hovered && !flashed);
                double right_pad = show_del ? 36.0 : 12.0;
                double lbl_w = 148.0;
                double val_w = ir.w - 24.0 - lbl_w - (show_del ? 24.0 : 0.0);

                draw_text_left(cr, f_card_val, val, ir.x + 12, ir.y + 11, val_w, tile_fg);
                draw_text_right(cr, f_card_lbl, lbl, ir.x + ir.w - right_pad - lbl_w, ir.y + 12, lbl_w,
                                flashed ? th->accent_text : th->text_muted);

                if (show_del) {
                    Rect dr = get_phrase_del_rect(ir);
                    bool del_hov = (st->hover_del_idx == i);
                    if (del_hov) {
                        rounded_rect(cr, dr.x, dr.y, dr.w, dr.h, 5);
                        set_color(cr, th->close_hover);
                        cairo_fill(cr);
                    }
                    draw_text_centered(cr, f_sub_b, "×", dr,
                                       del_hov ? (Color){1, 1, 1, 1} : th->text_muted, false);
                }
            } else {
                ItemKind kind = KIND_SYMBOL;
                const char *txt = get_item_info(st, i, NULL, &kind);
                if (!txt) continue;
                if (kind == KIND_EMOJI) {
                    draw_text_centered(cr, f_emoji, txt, ir, tile_fg, false);
                } else if (kind == KIND_NERDFONT) {
                    draw_text_centered(cr, f_nerd, txt, ir, tile_fg, false);
                } else if (kind == KIND_KAOMOJI || kind == KIND_TIME || kind == KIND_PHRASE) {
                    draw_text_centered(cr, f_kao, txt, ir, tile_fg, true);
                } else {
                    draw_text_centered(cr, f_sym, txt, ir, tile_fg, false);
                }
            }
        }
    }

    /* Quiet neutral scrollbar */
    if (st->max_scroll > 0) {
        double track_h = GRID_H - 8;
        double total_h = GRID_H + st->max_scroll;
        double thumb_h = fmax(26.0, track_h * (GRID_H / total_h));
        double thumb_y = GRID_TOP + 4 + (track_h - thumb_h) * ((double)st->scroll_y / st->max_scroll);
        rounded_rect(cr, PX + PANEL_W - 8, thumb_y, 3.5, thumb_h, 1.75);
        set_hover_tint(cr, th, 0.22, 0.20);
        cairo_fill(cr);
    }

    cairo_restore(cr);

    /* ==================== Quiet Typographic Footer (No Pill Badges) ==================== */
    double fy = PY + PANEL_H - FOOTER_H;
    set_color(cr, th->footer_bg);
    cairo_rectangle(cr, PX, fy, PANEL_W, FOOTER_H);
    cairo_fill(cr);
    set_color(cr, th->divider);
    cairo_rectangle(cr, PX, fy, PANEL_W, 1);
    cairo_fill(cr);

    if (!any_modal && count > 0) {
        if (st->hover_item >= 0 && st->hover_item < count) {
            st->last_footer_item = st->hover_item;
        }
        int footer_idx = (st->hover_item >= 0 && st->hover_item < count)
                         ? st->hover_item : st->last_footer_item;
        if (footer_idx < 0 || footer_idx >= count) footer_idx = 0;

        const char *desc = NULL;
        ItemKind kind = KIND_SYMBOL;
        const char *txt = get_item_info(st, footer_idx, &desc, &kind);
        if (txt) {
            char hint[384] = {0};
            if ((kind == KIND_TIME || kind == KIND_PHRASE) && desc) {
                snprintf(hint, sizeof(hint), "%s  ·  %s", desc, txt);
            } else if (desc && desc[0]) {
                snprintf(hint, sizeof(hint), "%s  %s", txt, desc);
            } else {
                snprintf(hint, sizeof(hint), "%s", txt);
            }
            const char *footer_font = f_foot_ui;
            if (kind == KIND_EMOJI) footer_font = f_foot_em;
            else if (kind == KIND_NERDFONT) footer_font = f_foot_nf;
            draw_text_left(cr, footer_font, hint, PX + PAD_X, fy + 9, PANEL_W - PAD_X * 2 - 64, th->text_sub);
            draw_text_right(cr, f_card_lbl, KIND_BADGE_NAMES[kind], PX + PANEL_W - PAD_X - 60, fy + 10, 60, th->text_muted);
        }
    }

    /* Modal Overlays (drawn inside panel clip) */
    if (st->phrase_modal_open) {
        render_phrase_modal(cr, st, f_title, f_sub, f_foot_ui, f_sub, f_sub_b);
    } else if (st->settings_modal_open) {
        render_settings_modal(cr, st, f_title, f_sub, f_sub, f_sub_b);
    }

    cairo_restore(cr); /* End panel clip */

    /* 3. Crisp 1px flat outer border */
    rounded_rect(cr, PX + 0.5, PY + 0.5, PANEL_W - 1.0, PANEL_H - 1.0, r);
    set_color(cr, th->border);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
}

static int hit_test_item(const AppState *st, double x, double y, bool *is_del_btn) {
    if (is_del_btn) *is_del_btn = false;
    if (y < GRID_TOP || y > GRID_BOTTOM) return -1;
    int count = get_current_item_count(st);
    int cols, cw, ch, gap;
    get_grid_metrics(st, &cols, &cw, &ch, &gap);
    for (int i = 0; i < count; i++) {
        int row = i / cols;
        int col = i % cols;
        Rect ir = {
            PX + PAD_X + col * (cw + gap),
            GRID_TOP + 2 + row * (ch + gap) - st->scroll_y,
            cw,
            ch
        };
        if (rect_contains(ir, x, y)) {
            if (is_del_btn && !is_search_active(st) && st->tab == TAB_PHRASES) {
                Rect dr = get_phrase_del_rect(ir);
                if (rect_contains(dr, x, y)) *is_del_btn = true;
            }
            return i;
        }
    }
    return -1;
}

/* Locate Fcitx5 Input Window coordinates if present */
static bool find_fcitx5_anchor(Display *dpy, int *out_x, int *out_y) {
    Window root = DefaultRootWindow(dpy);
    Window r_ret, p_ret, *children = NULL;
    unsigned int nchildren = 0;
    if (!XQueryTree(dpy, root, &r_ret, &p_ret, &children, &nchildren) || !children) {
        return false;
    }
    bool found = false;
    Atom net_wm_name = XInternAtom(dpy, "_NET_WM_NAME", False);
    for (unsigned int i = 0; i < nchildren; i++) {
        Atom actual_type;
        int actual_fmt;
        unsigned long nitems, bytes_after;
        unsigned char *prop = NULL;
        if (XGetWindowProperty(dpy, children[i], net_wm_name, 0, 64, False, AnyPropertyType,
                               &actual_type, &actual_fmt, &nitems, &bytes_after, &prop) == Success && prop) {
            if (actual_fmt == 8 && strstr((const char *)prop, "Fcitx5 Input Window") != NULL) {
                XWindowAttributes attrs;
                if (XGetWindowAttributes(dpy, children[i], &attrs)) {
                    if (attrs.x > 0 || attrs.y > 0) {
                        *out_x = attrs.x;
                        *out_y = attrs.y;
                        found = true;
                    }
                }
            }
            XFree(prop);
        }
        if (found) break;
    }
    XFree(children);
    return found;
}

/* Cached XTest handle */
typedef int (*XTestFakeKeyEventFn)(Display *, unsigned int, Bool, unsigned long);
static void *g_xtst_handle = NULL;
static XTestFakeKeyEventFn g_xtst_fake_key = NULL;
static KeyCode g_pause_kc = 0;

static void init_xtest(Display *dpy) {
    g_xtst_handle = dlopen("libXtst.so.6", RTLD_LAZY);
    if (g_xtst_handle) {
        g_xtst_fake_key = (XTestFakeKeyEventFn)dlsym(g_xtst_handle, "XTestFakeKeyEvent");
    }
    g_pause_kc = XKeysymToKeycode(dpy, XK_Pause);
}

static void fini_xtest(void) {
    if (g_xtst_handle) {
        dlclose(g_xtst_handle);
        g_xtst_handle = NULL;
        g_xtst_fake_key = NULL;
    }
}

static void commit_selection_and_signal(Display *dpy, const char *text) {
    FILE *fp = fopen(RESULT_TMP_FILE, "wb");
    if (!fp) return;
    fwrite(text, 1, strlen(text), fp);
    fclose(fp);
    rename(RESULT_TMP_FILE, RESULT_FILE);

    if (g_xtst_fake_key && g_pause_kc != 0) {
        g_xtst_fake_key(dpy, g_pause_kc, True, 0);
        g_xtst_fake_key(dpy, g_pause_kc, False, 0);
        XFlush(dpy);
    }
}

static void handle_singleton_pid(void) {
    FILE *fp = fopen(PID_FILE, "r");
    if (fp) {
        pid_t old_pid = 0;
        if (fscanf(fp, "%d", &old_pid) == 1 && old_pid > 1 && old_pid != getpid()) {
            kill(old_pid, SIGTERM);
            usleep(30000);
        }
        fclose(fp);
    }
    fp = fopen(PID_FILE, "w");
    if (fp) {
        fprintf(fp, "%d\n", (int)getpid());
        fclose(fp);
    }
}

static void cleanup_runtime_files(void) {
    unlink(INPUT_MODE_FILE);
    unlink(INPUT_EVENTS_FILE);
    FILE *fp = fopen(PID_FILE, "r");
    if (fp) {
        pid_t stored = 0;
        if (fscanf(fp, "%d", &stored) == 1 && stored == getpid()) {
            fclose(fp);
            unlink(PID_FILE);
            return;
        }
        fclose(fp);
    }
}

static void print_help(void) {
    printf(
        "mint-toolbox v%s - Native X11 floating toolbox for Fcitx5 + Rime\n"
        "\n"
        "Usage: mint-toolbox [OPTIONS]\n"
        "  --theme <name>         Preset theme: mint-dark-green, mint-light-green,\n"
        "                         mint-dark-blue, mint-light-blue, nord, mojave-dark\n"
        "  --tab <name|0-6>       Initial tab: recent, emoji, kaomoji, symbols,\n"
        "                         nerdfont, phrases, time\n"
        "  --search <query>       Launch or preview with initial search query\n"
        "  --preview-modal        Show dedicated add-phrase modal in preview PNG\n"
        "  --preview-settings     Show compact settings modal in preview PNG\n"
        "  --render-preview <png> Render offscreen preview PNG and exit\n"
        "  --audit-glyphs         Verify all built-in items render with 0 missing glyphs\n"
        "  --version              Show version\n"
        "  --help                 Show this help\n",
        APP_VERSION
    );
}

int main(int argc, char **argv) {
    const char *preview_png = NULL;
    const char *cli_theme = NULL;
    const char *cli_tab = NULL;
    const char *cli_search = NULL;
    bool preview_modal = false;
    bool preview_settings = false;
    bool audit_glyphs = false;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            print_help();
            return 0;
        } else if (strcmp(argv[i], "--version") == 0 || strcmp(argv[i], "-v") == 0) {
            printf("mint-toolbox %s\n", APP_VERSION);
            return 0;
        } else if (strcmp(argv[i], "--render-preview") == 0 && i + 1 < argc) {
            preview_png = argv[++i];
        } else if (strcmp(argv[i], "--theme") == 0 && i + 1 < argc) {
            cli_theme = argv[++i];
        } else if (strcmp(argv[i], "--tab") == 0 && i + 1 < argc) {
            cli_tab = argv[++i];
        } else if (strcmp(argv[i], "--search") == 0 && i + 1 < argc) {
            cli_search = argv[++i];
        } else if (strcmp(argv[i], "--preview-modal") == 0) {
            preview_modal = true;
        } else if (strcmp(argv[i], "--preview-settings") == 0) {
            preview_settings = true;
        } else if (strcmp(argv[i], "--audit-glyphs") == 0) {
            audit_glyphs = true;
        }
    }

    AppState st;
    memset(&st, 0, sizeof(st));
    st.theme = THEME_PRESETS[0];
    snprintf(st.ui_font, sizeof(st.ui_font), "%s", DEFAULT_UI_FONT);
    snprintf(st.emoji_font, sizeof(st.emoji_font), "%s", DEFAULT_EMOJI_FONT);
    snprintf(st.nerd_font, sizeof(st.nerd_font), "%s", DEFAULT_NERD_FONT);
    st.tab = TAB_EMOJI;
    st.default_tab = TAB_EMOJI;
    st.hover_tab = -1;
    st.hover_sub = -1;
    st.hover_item = -1;
    st.last_footer_item = -1;
    st.hover_del_idx = -1;
    st.hover_set_theme = -1;
    st.hover_set_tab = -1;
    st.flash_item = -1;
    st.has_argb = true;

    load_config(&st);
    if (cli_theme) apply_theme_preset(&st, cli_theme);
    if (cli_tab) st.tab = parse_tab_name(cli_tab, st.tab);

    if (audit_glyphs) {
        cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 200, 60);
        cairo_t *cr = cairo_create(surf);
        int bad = 0;
        MainTab audit_tabs[4] = { TAB_EMOJI, TAB_KAOMOJI, TAB_SYMBOLS, TAB_NERDFONT };
        char f0[128], f1[200], f2[200], f3[160];
        make_font_str(f0, sizeof(f0), st.emoji_font, "18");
        make_font_str(f1, sizeof(f1), st.ui_font, "9.5");
        make_font_str(f2, sizeof(f2), st.ui_font, "13");
        make_font_str(f3, sizeof(f3), st.nerd_font, "16");
        const char *fonts[4] = { f0, f1, f2, f3 };
        int total_checked = 0;
        for (int ti = 0; ti < 4; ti++) {
            int sc = 0;
            const SubCategory *cats = get_sub_categories(audit_tabs[ti], &sc);
            for (int c = 0; c < sc; c++) {
                for (int k = 0; k < cats[c].count; k++) {
                    total_checked++;
                    PangoLayout *layout = pango_cairo_create_layout(cr);
                    PangoFontDescription *desc = pango_font_description_from_string(fonts[ti]);
                    pango_layout_set_font_description(layout, desc);
                    pango_font_description_free(desc);
                    pango_layout_set_text(layout, cats[c].items[k].text, -1);
                    int unk = pango_layout_get_unknown_glyphs_count(layout);
                    if (unk > 0) {
                        printf("UNKNOWN tab=%s cat=%s idx=%d text=%s desc=%s unk=%d\n",
                               MAIN_TAB_NAMES[audit_tabs[ti]], cats[c].name, k,
                               cats[c].items[k].text, cats[c].items[k].desc, unk);
                        bad++;
                    }
                    g_object_unref(layout);
                }
            }
        }
        printf("GLYPH_AUDIT_DONE checked=%d bad=%d\n", total_checked, bad);
        cairo_destroy(cr);
        cairo_surface_destroy(surf);
        return bad ? 1 : 0;
    }

    refresh_time_entries(&st);
    load_recents(&st);
    load_phrases(&st);

    if (preview_png) {
        if (st.tab == TAB_RECENT && st.recent_count == 0) {
            st.recents[0] = (RecentItem){ KIND_EMOJI, "😄", "大笑" };
            st.recents[1] = (RecentItem){ KIND_NERDFONT, "\ue73c", "Python nf-dev-python" };
            st.recents[2] = (RecentItem){ KIND_KAOMOJI, "(≧▽≦)", "超级开心" };
            st.recents[3] = (RecentItem){ KIND_NERDFONT, "\ue702", "Git nf-dev-git" };
            st.recents[4] = (RecentItem){ KIND_SYMBOL, "→", "向右箭头" };
            st.recents[5] = (RecentItem){ KIND_EMOJI, "🚀", "火箭" };
            st.recent_count = 6;
        }
        if (st.tab == TAB_PHRASES && st.phrase_count == 0) {
            st.phrases[0] = (PhraseItem){ "收到，马上处理！", "工作回复" };
            st.phrases[1] = (PhraseItem){ "LGTM, ship it! 🚀", "Code Review" };
            st.phrases[2] = (PhraseItem){ "user@example.com", "常用邮箱" };
            st.phrases[3] = (PhraseItem){ "git status && git diff --stat", "常用命令" };
            st.phrase_count = 4;
        }
        if (cli_search && cli_search[0]) {
            st.input_mode = INPUT_SEARCH;
            snprintf(st.search_buf, sizeof(st.search_buf), "%s", cli_search);
            run_search(&st);
        }
        if (preview_modal) {
            st.tab = TAB_PHRASES;
            st.phrase_modal_open = true;
            st.phrase_modal_field = 0;
            snprintf(st.phrase_text_buf, sizeof(st.phrase_text_buf), "好的，马上安排处理！");
            snprintf(st.phrase_desc_buf, sizeof(st.phrase_desc_buf), "工作回复");
        } else if (preview_settings) {
            st.settings_modal_open = true;
        }
        st.hover_item = (get_current_item_count(&st) > 0) ? 0 : -1;
        cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, WIN_W, WIN_H);
        cairo_t *cr = cairo_create(surf);
        render_ui(cr, &st);
        cairo_surface_write_to_png(surf, preview_png);
        cairo_destroy(cr);
        cairo_surface_destroy(surf);
        return 0;
    }

    signal(SIGTERM, handle_signal);
    signal(SIGINT, handle_signal);
    handle_singleton_pid();
    unlink(INPUT_MODE_FILE);
    unlink(INPUT_EVENTS_FILE);

    if (cli_search && cli_search[0]) {
        snprintf(st.search_buf, sizeof(st.search_buf), "%s", cli_search);
        set_input_mode(&st, INPUT_SEARCH);
        run_search(&st);
    }

    Display *dpy = XOpenDisplay(NULL);
    if (!dpy) {
        fprintf(stderr, "mint-toolbox: cannot open X11 display\n");
        cleanup_runtime_files();
        return 1;
    }

    int screen = DefaultScreen(dpy);
    Window root = RootWindow(dpy, screen);
    int scr_w = DisplayWidth(dpy, screen);
    int scr_h = DisplayHeight(dpy, screen);

    XVisualInfo vinfo;
    Visual *visual = DefaultVisual(dpy, screen);
    int depth = DefaultDepth(dpy, screen);
    Colormap cmap = DefaultColormap(dpy, screen);
    st.has_argb = false;
    if (XMatchVisualInfo(dpy, screen, 32, TrueColor, &vinfo)) {
        visual = vinfo.visual;
        depth = vinfo.depth;
        cmap = XCreateColormap(dpy, root, visual, AllocNone);
        st.has_argb = true;
    }

    int ax = scr_w / 2 - WIN_W / 2;
    int ay = scr_h / 2 - WIN_H / 2;
    if (find_fcitx5_anchor(dpy, &ax, &ay)) {
        ax -= PX;
        if (ay + PANEL_H + 40 > scr_h) ay = ay - PANEL_H - PY - 6;
        else ay = ay + 36 - PY;
    } else {
        Window r_ret, c_ret;
        int rx = 0, ry = 0, wx = 0, wy = 0;
        unsigned int mask = 0;
        if (XQueryPointer(dpy, root, &r_ret, &c_ret, &rx, &ry, &wx, &wy, &mask)) {
            ax = rx - 50;
            ay = ry + 12;
        }
    }
    if (ax + WIN_W + 6 > scr_w) ax = scr_w - WIN_W - 6;
    if (ay + WIN_H + 6 > scr_h) ay = scr_h - WIN_H - 6;
    if (ax < 4) ax = 4;
    if (ay < 4) ay = 4;
    st.win_x = ax;
    st.win_y = ay;

    XSetWindowAttributes swa;
    memset(&swa, 0, sizeof(swa));
    swa.colormap = cmap;
    swa.border_pixel = 0;
    swa.background_pixel = 0;
    swa.override_redirect = True;
    swa.event_mask = ExposureMask | PointerMotionMask | ButtonPressMask | ButtonReleaseMask | LeaveWindowMask;

    Window win = XCreateWindow(
        dpy, root, ax, ay, WIN_W, WIN_H, 0,
        depth, InputOutput, visual,
        CWColormap | CWBorderPixel | CWBackPixel | CWOverrideRedirect | CWEventMask,
        &swa
    );

    Atom wm_type = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE", False);
    Atom wm_type_combo = XInternAtom(dpy, "_NET_WM_WINDOW_TYPE_COMBO", False);
    XChangeProperty(dpy, win, wm_type, XA_ATOM, 32, PropModeReplace, (unsigned char *)&wm_type_combo, 1);

    Atom net_wm_name = XInternAtom(dpy, "_NET_WM_NAME", False);
    Atom utf8_str = XInternAtom(dpy, "UTF8_STRING", False);
    const char *title = "Mint Toolbox";
    XChangeProperty(dpy, win, net_wm_name, utf8_str, 8, PropModeReplace, (unsigned char *)title, (int)strlen(title));

    XMapRaised(dpy, win);
    XFlush(dpy);

    init_xtest(dpy);

    cairo_surface_t *xsurf = cairo_xlib_surface_create(dpy, win, visual, WIN_W, WIN_H);
    cairo_surface_t *back = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, WIN_W, WIN_H);
    cairo_t *bcr = cairo_create(back);
    cairo_t *xcr = cairo_create(xsurf);

    bool need_redraw = true;
    time_t last_time_sec = time(NULL);
    bool seen_button_released_after_open = false;

    int xfd = ConnectionNumber(dpy);
    while (!g_should_quit) {
        if (process_rime_input_events(&st)) {
            need_redraw = true;
        }

        if (need_redraw) {
            render_ui(bcr, &st);
            cairo_save(xcr);
            cairo_set_operator(xcr, CAIRO_OPERATOR_SOURCE);
            cairo_set_source_surface(xcr, back, 0, 0);
            cairo_paint(xcr);
            cairo_restore(xcr);
            cairo_surface_flush(xsurf);
            XFlush(dpy);
            need_redraw = false;
        }

        if (XPending(dpy) == 0) {
            fd_set fds;
            FD_ZERO(&fds);
            FD_SET(xfd, &fds);
            struct timeval tv = {0, 20000};
            select(xfd + 1, &fds, NULL, NULL, &tv);

            if (st.flash_ticks > 0) {
                st.flash_ticks--;
                if (st.flash_ticks == 0) {
                    st.flash_item = -1;
                    need_redraw = true;
                }
            }

            if (st.tab == TAB_TIME && !is_search_active(&st) && !st.phrase_modal_open) {
                time_t now_s = time(NULL);
                if (now_s != last_time_sec) {
                    last_time_sec = now_s;
                    refresh_time_entries(&st);
                    need_redraw = true;
                }
            }

            if (!st.dragging) {
                Window r_ret, c_ret;
                int rx = 0, ry = 0, wx = 0, wy = 0;
                unsigned int mask = 0;
                if (XQueryPointer(dpy, root, &r_ret, &c_ret, &rx, &ry, &wx, &wy, &mask)) {
                    bool any_btn = (mask & (Button1Mask | Button2Mask | Button3Mask)) != 0;
                    if (!any_btn) {
                        seen_button_released_after_open = true;
                    } else if (seen_button_released_after_open) {
                        bool inside = (rx >= st.win_x + PX && rx <= st.win_x + PX + PANEL_W &&
                                       ry >= st.win_y + PY && ry <= st.win_y + PY + PANEL_H);
                        if (!inside) {
                            g_should_quit = 1;
                            break;
                        }
                        double lx = rx - st.win_x, ly = ry - st.win_y;
                        if (!st.phrase_modal_open && (mask & Button1Mask) && rect_contains(st.close_rect, lx, ly)) {
                            g_should_quit = 1;
                            break;
                        }
                    }
                }
            }
            continue;
        }

        while (XPending(dpy) > 0) {
            XEvent ev;
            XNextEvent(dpy, &ev);

            if (ev.type == Expose) {
                need_redraw = true;
            } else if (ev.type == LeaveNotify) {
                if (!st.dragging) {
                    st.hover_tab = -1; st.hover_sub = -1; st.hover_item = -1; st.hover_del_idx = -1;
                    st.hover_close = false; st.hover_settings = false; st.hover_clear = false; st.hover_search = false;
                    st.hover_search_clear = false; st.hover_add_phrase = false; st.hover_edit_phrase = false;
                    st.hover_modal_close = false; st.hover_modal_cancel = false; st.hover_modal_save = false;
                    st.hover_set_close = false; st.hover_set_theme = -1; st.hover_set_tab = -1;
                    st.hover_set_cfg = false; st.hover_set_done = false;
                    need_redraw = true;
                }
            } else if (ev.type == MotionNotify) {
                if (st.dragging) {
                    int nx = st.win_x + (ev.xmotion.x_root - st.drag_start_root_x);
                    int ny = st.win_y + (ev.xmotion.y_root - st.drag_start_root_y);
                    XMoveWindow(dpy, win, nx, ny);
                    XFlush(dpy);
                    continue;
                }
                double mx = ev.xmotion.x, my = ev.xmotion.y;

                /* Modal hover handling */
                if (st.phrase_modal_open) {
                    bool hmc = rect_contains(st.modal_close_rect, mx, my);
                    bool hmcan = rect_contains(st.modal_cancel_rect, mx, my);
                    bool hms = rect_contains(st.modal_save_rect, mx, my);
                    if (hmc != st.hover_modal_close || hmcan != st.hover_modal_cancel || hms != st.hover_modal_save) {
                        st.hover_modal_close = hmc;
                        st.hover_modal_cancel = hmcan;
                        st.hover_modal_save = hms;
                        need_redraw = true;
                    }
                    continue;
                }
                if (st.settings_modal_open) {
                    bool hsc = rect_contains(st.set_close_rect, mx, my);
                    bool hcfg = rect_contains(st.set_cfg_rect, mx, my);
                    bool hdn = rect_contains(st.set_done_rect, mx, my);
                    int hth = -1, htb = -1;
                    for (int i = 0; i < THEME_PRESET_COUNT && i < 6; i++) {
                        if (rect_contains(st.set_theme_rects[i], mx, my)) { hth = i; break; }
                    }
                    for (int i = 0; i < TAB_COUNT; i++) {
                        if (rect_contains(st.set_tab_rects[i], mx, my)) { htb = i; break; }
                    }
                    if (hsc != st.hover_set_close || hcfg != st.hover_set_cfg || hdn != st.hover_set_done ||
                        hth != st.hover_set_theme || htb != st.hover_set_tab) {
                        st.hover_set_close = hsc; st.hover_set_cfg = hcfg; st.hover_set_done = hdn;
                        st.hover_set_theme = hth; st.hover_set_tab = htb;
                        need_redraw = true;
                    }
                    continue;
                }

                int nt = -1, ns = -1, ni = -1, ndel = -1;
                bool nc = rect_contains(st.close_rect, mx, my);
                bool nset = rect_contains(st.settings_btn_rect, mx, my);
                bool nsc = (st.input_mode == INPUT_SEARCH && rect_contains(st.search_clear_rect, mx, my));
                bool nsr = (!nsc && rect_contains(st.search_rect, mx, my));
                bool nclr = (!is_search_active(&st) && st.tab == TAB_RECENT && st.recent_count > 0 && rect_contains(st.clear_rect, mx, my));
                bool nadd = (!is_search_active(&st) && st.tab == TAB_PHRASES && rect_contains(st.add_phrase_rect, mx, my));
                bool nedt = (!is_search_active(&st) && st.tab == TAB_PHRASES && rect_contains(st.edit_phrase_rect, mx, my));
                if (!nc && !nset && !nsc && !nsr && !nclr && !nadd && !nedt) {
                    for (int i = 0; i < TAB_COUNT; i++) {
                        if (rect_contains(st.tab_rects[i], mx, my)) { nt = i; break; }
                    }
                    for (int i = 0; i < st.sub_count; i++) {
                        if (rect_contains(st.sub_rects[i], mx, my)) { ns = i; break; }
                    }
                    bool is_del = false;
                    ni = hit_test_item(&st, mx, my, &is_del);
                    if (is_del) ndel = ni;
                }
                if (nt != st.hover_tab || ns != st.hover_sub || ni != st.hover_item ||
                    ndel != st.hover_del_idx || nc != st.hover_close || nset != st.hover_settings ||
                    nclr != st.hover_clear || nsr != st.hover_search || nsc != st.hover_search_clear ||
                    nadd != st.hover_add_phrase || nedt != st.hover_edit_phrase) {
                    st.hover_tab = nt; st.hover_sub = ns; st.hover_item = ni; st.hover_del_idx = ndel;
                    st.hover_close = nc; st.hover_settings = nset; st.hover_clear = nclr; st.hover_search = nsr;
                    st.hover_search_clear = nsc; st.hover_add_phrase = nadd; st.hover_edit_phrase = nedt;
                    need_redraw = true;
                }
            } else if (ev.type == ButtonPress) {
                unsigned int btn = ev.xbutton.button;
                double mx = ev.xbutton.x, my = ev.xbutton.y;

                /* Dedicated Add-Phrase Modal click handling */
                if (st.phrase_modal_open) {
                    if (btn == Button3) {
                        close_phrase_modal(&st);
                        need_redraw = true;
                        continue;
                    }
                    if (btn != Button1) continue;
                    if (rect_contains(st.modal_close_rect, mx, my) ||
                        rect_contains(st.modal_cancel_rect, mx, my) ||
                        !rect_contains(st.modal_rect, mx, my)) {
                        close_phrase_modal(&st);
                        need_redraw = true;
                    } else if (rect_contains(st.modal_field1_rect, mx, my)) {
                        st.phrase_modal_field = 0;
                        set_input_mode(&st, INPUT_PHRASE_TEXT);
                        need_redraw = true;
                    } else if (rect_contains(st.modal_field2_rect, mx, my)) {
                        st.phrase_modal_field = 1;
                        set_input_mode(&st, INPUT_PHRASE_DESC);
                        need_redraw = true;
                    } else if (rect_contains(st.modal_save_rect, mx, my)) {
                        commit_phrase_modal(&st);
                        need_redraw = true;
                    }
                    continue;
                }

                /* Compact Settings Modal click handling */
                if (st.settings_modal_open) {
                    if (btn == Button3) {
                        st.settings_modal_open = false;
                        need_redraw = true;
                        continue;
                    }
                    if (btn != Button1) continue;
                    if (rect_contains(st.set_close_rect, mx, my) ||
                        rect_contains(st.set_done_rect, mx, my) ||
                        !rect_contains(st.set_modal_rect, mx, my)) {
                        st.settings_modal_open = false;
                        need_redraw = true;
                        continue;
                    }
                    if (rect_contains(st.set_cfg_rect, mx, my)) {
                        open_config_file_external(&st);
                        g_should_quit = 1;
                        break;
                    }
                    for (int i = 0; i < THEME_PRESET_COUNT && i < 6; i++) {
                        if (rect_contains(st.set_theme_rects[i], mx, my)) {
                            st.theme = THEME_PRESETS[i];
                            save_config_key("theme", THEME_PRESETS[i].name);
                            need_redraw = true;
                            break;
                        }
                    }
                    for (int i = 0; i < TAB_COUNT; i++) {
                        if (rect_contains(st.set_tab_rects[i], mx, my)) {
                            st.default_tab = (MainTab)i;
                            save_config_key("default_tab", MAIN_TAB_KEYS[i]);
                            need_redraw = true;
                            break;
                        }
                    }
                    continue;
                }

                if (btn == Button3) {
                    g_should_quit = 1;
                    break;
                }
                if (btn == Button4) {
                    st.scroll_y -= 48;
                    if (st.scroll_y < 0) st.scroll_y = 0;
                    bool is_del = false;
                    st.hover_item = hit_test_item(&st, mx, my, &is_del);
                    st.hover_del_idx = is_del ? st.hover_item : -1;
                    need_redraw = true;
                    continue;
                }
                if (btn == Button5) {
                    st.scroll_y += 48;
                    if (st.scroll_y > st.max_scroll) st.scroll_y = st.max_scroll;
                    bool is_del = false;
                    st.hover_item = hit_test_item(&st, mx, my, &is_del);
                    st.hover_del_idx = is_del ? st.hover_item : -1;
                    need_redraw = true;
                    continue;
                }
                if (btn != Button1) continue;

                if (rect_contains(st.close_rect, mx, my)) {
                    g_should_quit = 1;
                    break;
                }

                if (rect_contains(st.settings_btn_rect, mx, my)) {
                    if (st.input_mode != INPUT_NONE) set_input_mode(&st, INPUT_NONE);
                    st.settings_modal_open = true;
                    st.hover_set_close = false;
                    st.hover_set_theme = -1;
                    st.hover_set_tab = -1;
                    st.hover_set_cfg = false;
                    st.hover_set_done = false;
                    need_redraw = true;
                    continue;
                }

                if (st.input_mode == INPUT_SEARCH && rect_contains(st.search_clear_rect, mx, my)) {
                    st.search_buf[0] = '\0';
                    st.input_preedit[0] = '\0';
                    st.search_count = 0;
                    st.last_footer_item = -1;
                    set_input_mode(&st, INPUT_NONE);
                    need_redraw = true;
                    continue;
                }

                if (rect_contains(st.search_rect, mx, my)) {
                    if (st.input_mode != INPUT_SEARCH) {
                        st.search_buf[0] = '\0';
                        set_input_mode(&st, INPUT_SEARCH);
                        run_search(&st);
                        need_redraw = true;
                    }
                    continue;
                }

                if (!is_search_active(&st) && st.tab == TAB_RECENT && st.recent_count > 0 && rect_contains(st.clear_rect, mx, my)) {
                    st.recent_count = 0;
                    st.hover_item = -1;
                    st.last_footer_item = -1;
                    st.hover_clear = false;
                    st.scroll_y = 0;
                    save_recents(&st);
                    need_redraw = true;
                    continue;
                }

                /* Open dedicated 2-field phrase composer modal! */
                if (!is_search_active(&st) && st.tab == TAB_PHRASES && rect_contains(st.add_phrase_rect, mx, my)) {
                    open_phrase_modal(&st);
                    need_redraw = true;
                    continue;
                }

                if (!is_search_active(&st) && st.tab == TAB_PHRASES && rect_contains(st.edit_phrase_rect, mx, my)) {
                    open_phrases_file_external();
                    g_should_quit = 1;
                    break;
                }

                bool handled = false;
                for (int i = 0; i < TAB_COUNT; i++) {
                    if (rect_contains(st.tab_rects[i], mx, my)) {
                        if (st.input_mode == INPUT_SEARCH) {
                            st.search_buf[0] = '\0';
                            st.search_count = 0;
                            set_input_mode(&st, INPUT_NONE);
                        }
                        st.tab = (MainTab)i;
                        st.scroll_y = 0;
                        st.hover_item = -1;
                        st.last_footer_item = -1;
                        st.hover_del_idx = -1;
                        st.flash_item = -1;
                        st.flash_ticks = 0;
                        if (st.tab == TAB_TIME) refresh_time_entries(&st);
                        if (st.tab == TAB_PHRASES) load_phrases(&st);
                        need_redraw = true;
                        handled = true;
                        break;
                    }
                }
                if (handled) continue;

                if (my >= PY + SEARCH_H && my < PY + SEARCH_H + TABBAR_H) {
                    st.dragging = true;
                    st.drag_start_root_x = ev.xbutton.x_root;
                    st.drag_start_root_y = ev.xbutton.y_root;
                    continue;
                }

                for (int i = 0; i < st.sub_count; i++) {
                    if (rect_contains(st.sub_rects[i], mx, my)) {
                        st.sub_idx[st.tab] = i;
                        st.scroll_y = 0;
                        st.hover_item = -1;
                        st.last_footer_item = -1;
                        st.flash_item = -1;
                        st.flash_ticks = 0;
                        need_redraw = true;
                        handled = true;
                        break;
                    }
                }
                if (handled) continue;

                bool is_del = false;
                int idx = hit_test_item(&st, mx, my, &is_del);
                if (idx >= 0) {
                    if (is_del && !is_search_active(&st) && st.tab == TAB_PHRASES) {
                        delete_phrase(&st, idx);
                        st.hover_item = -1;
                        st.last_footer_item = -1;
                        st.hover_del_idx = -1;
                        need_redraw = true;
                        continue;
                    }
                    if (!is_search_active(&st) && st.tab == TAB_TIME) refresh_time_entries(&st);
                    const char *desc = NULL;
                    ItemKind kind = KIND_SYMBOL;
                    const char *txt = get_item_info(&st, idx, &desc, &kind);
                    if (txt && txt[0]) {
                        char txt_copy[256], desc_copy[128];
                        snprintf(txt_copy, sizeof(txt_copy), "%s", txt);
                        snprintf(desc_copy, sizeof(desc_copy), "%s", desc ? desc : "");
                        commit_selection_and_signal(dpy, txt_copy);
                        add_recent(&st, kind, txt_copy, desc_copy);
                        st.flash_item = (!is_search_active(&st) && st.tab == TAB_RECENT) ? 0 : idx;
                        st.flash_ticks = 3;
                        need_redraw = true;
                    }
                }
            } else if (ev.type == ButtonRelease) {
                if (ev.xbutton.button == Button1 && st.dragging) {
                    st.win_x += (ev.xbutton.x_root - st.drag_start_root_x);
                    st.win_y += (ev.xbutton.y_root - st.drag_start_root_y);
                    st.dragging = false;
                }
            }
        }
    }

    cairo_destroy(bcr);
    cairo_destroy(xcr);
    cairo_surface_destroy(back);
    cairo_surface_destroy(xsurf);
    XUnmapWindow(dpy, win);
    XDestroyWindow(dpy, win);
    XFlush(dpy);
    if (st.has_argb) XFreeColormap(dpy, cmap);

    cleanup_runtime_files();
    fini_xtest();
    XCloseDisplay(dpy);
    return 0;
}
