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

#define APP_VERSION       "1.1.0"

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

/* Window geometry */
#define WIN_W       604
#define WIN_H       436
#define CORNER_R    12.0
#define HEADER_H    46
#define SEARCH_H    38
#define SUBBAR_H    34
#define FOOTER_H    30
#define GRID_TOP    (HEADER_H + SEARCH_H + SUBBAR_H + 4)
#define GRID_BOTTOM (WIN_H - FOOTER_H - 4)
#define GRID_H      (GRID_BOTTOM - GRID_TOP)
#define PAD_X       12

/* Cross-distro generic font fallback chains */
#define DEFAULT_UI_FONT    "Noto Sans CJK SC, WenQuanYi Micro Hei, Sans"
#define DEFAULT_EMOJI_FONT "Noto Color Emoji"
#define DEFAULT_NERD_FONT  "Symbols Nerd Font Mono, Symbols Nerd Font"

typedef struct { double r, g, b, a; } Color;

typedef struct {
    const char *name;
    Color bg;
    Color header_bg;
    Color footer_bg;
    Color border;
    Color divider;
    Color accent;
    Color accent_soft;
    Color accent_text;
    Color tile_bg;
    Color tile_hover;
    Color text;
    Color text_sub;
    Color text_muted;
    Color close_hover;
} Theme;

static const Theme THEME_PRESETS[] = {
    {
        .name        = "mint-dark-green",
        .bg          = {0x2f/255.0, 0x31/255.0, 0x32/255.0, 0.98},
        .header_bg   = {0x27/255.0, 0x29/255.0, 0x2a/255.0, 0.99},
        .footer_bg   = {0x29/255.0, 0x2b/255.0, 0x2c/255.0, 0.99},
        .border      = {0x4a/255.0, 0x52/255.0, 0x4f/255.0, 1.0},
        .divider     = {0x3e/255.0, 0x43/255.0, 0x41/255.0, 1.0},
        .accent      = {0x1c/255.0, 0xc8/255.0, 0x83/255.0, 1.0},
        .accent_soft = {0x1c/255.0, 0xc8/255.0, 0x83/255.0, 0.18},
        .accent_text = {0x0e/255.0, 0x25/255.0, 0x1c/255.0, 1.0},
        .tile_bg     = {0x3a/255.0, 0x3d/255.0, 0x3e/255.0, 1.0},
        .tile_hover  = {0x32/255.0, 0x4b/255.0, 0x42/255.0, 1.0},
        .text        = {0xe8/255.0, 0xe8/255.0, 0xe8/255.0, 1.0},
        .text_sub    = {0xb0/255.0, 0xb8/255.0, 0xb5/255.0, 1.0},
        .text_muted  = {0x88/255.0, 0x92/255.0, 0x8e/255.0, 1.0},
        .close_hover = {0xd9/255.0, 0x53/255.0, 0x4f/255.0, 1.0},
    },
    {
        .name        = "mint-light-green",
        .bg          = {0xf2/255.0, 0xf4/255.0, 0xf3/255.0, 0.99},
        .header_bg   = {0xe7/255.0, 0xeb/255.0, 0xe9/255.0, 0.99},
        .footer_bg   = {0xea/255.0, 0xee/255.0, 0xec/255.0, 0.99},
        .border      = {0xc8/255.0, 0xd4/255.0, 0xce/255.0, 1.0},
        .divider     = {0xd7/255.0, 0xe0/255.0, 0xdc/255.0, 1.0},
        .accent      = {0x4f/255.0, 0xae/255.0, 0x7b/255.0, 1.0},
        .accent_soft = {0x4f/255.0, 0xae/255.0, 0x7b/255.0, 0.16},
        .accent_text = {0xff/255.0, 0xff/255.0, 0xff/255.0, 1.0},
        .tile_bg     = {0xff/255.0, 0xff/255.0, 0xff/255.0, 1.0},
        .tile_hover  = {0xe5/255.0, 0xf4/255.0, 0xec/255.0, 1.0},
        .text        = {0x2b/255.0, 0x30/255.0, 0x2e/255.0, 1.0},
        .text_sub    = {0x5b/255.0, 0x66/255.0, 0x61/255.0, 1.0},
        .text_muted  = {0x7c/255.0, 0x87/255.0, 0x82/255.0, 1.0},
        .close_hover = {0xd9/255.0, 0x53/255.0, 0x4f/255.0, 1.0},
    },
    {
        .name        = "mint-dark-blue",
        .bg          = {0x35/255.0, 0x38/255.0, 0x3b/255.0, 0.98},
        .header_bg   = {0x2c/255.0, 0x2f/255.0, 0x32/255.0, 0.99},
        .footer_bg   = {0x2e/255.0, 0x31/255.0, 0x34/255.0, 0.99},
        .border      = {0x4c/255.0, 0x54/255.0, 0x58/255.0, 1.0},
        .divider     = {0x41/255.0, 0x46/255.0, 0x4a/255.0, 1.0},
        .accent      = {0x1a/255.0, 0xc0/255.0, 0xc6/255.0, 1.0},
        .accent_soft = {0x1a/255.0, 0xc0/255.0, 0xc6/255.0, 0.18},
        .accent_text = {0x0b/255.0, 0x24/255.0, 0x26/255.0, 1.0},
        .tile_bg     = {0x42/255.0, 0x46/255.0, 0x49/255.0, 1.0},
        .tile_hover  = {0x31/255.0, 0x4e/255.0, 0x52/255.0, 1.0},
        .text        = {0xef/255.0, 0xef/255.0, 0xef/255.0, 1.0},
        .text_sub    = {0xb4/255.0, 0xbc/255.0, 0xc0/255.0, 1.0},
        .text_muted  = {0x8b/255.0, 0x95/255.0, 0x99/255.0, 1.0},
        .close_hover = {0xd9/255.0, 0x53/255.0, 0x4f/255.0, 1.0},
    },
    {
        .name        = "mint-light-blue",
        .bg          = {0xf2/255.0, 0xf4/255.0, 0xf7/255.0, 0.99},
        .header_bg   = {0xe7/255.0, 0xeb/255.0, 0xf2/255.0, 0.99},
        .footer_bg   = {0xea/255.0, 0xee/255.0, 0xf4/255.0, 0.99},
        .border      = {0xc8/255.0, 0xd1/255.0, 0xde/255.0, 1.0},
        .divider     = {0xd7/255.0, 0xdf/255.0, 0xea/255.0, 1.0},
        .accent      = {0x64/255.0, 0x95/255.0, 0xed/255.0, 1.0},
        .accent_soft = {0x64/255.0, 0x95/255.0, 0xed/255.0, 0.16},
        .accent_text = {0xff/255.0, 0xff/255.0, 0xff/255.0, 1.0},
        .tile_bg     = {0xff/255.0, 0xff/255.0, 0xff/255.0, 1.0},
        .tile_hover  = {0xe8/255.0, 0xf0/255.0, 0xfd/255.0, 1.0},
        .text        = {0x2e/255.0, 0x33/255.0, 0x3b/255.0, 1.0},
        .text_sub    = {0x5d/255.0, 0x67/255.0, 0x76/255.0, 1.0},
        .text_muted  = {0x7e/255.0, 0x89/255.0, 0x99/255.0, 1.0},
        .close_hover = {0xd9/255.0, 0x53/255.0, 0x4f/255.0, 1.0},
    },
    {
        .name        = "nord",
        .bg          = {0xec/255.0, 0xef/255.0, 0xf4/255.0, 0.99},
        .header_bg   = {0xe5/255.0, 0xe9/255.0, 0xf0/255.0, 0.99},
        .footer_bg   = {0xe5/255.0, 0xe9/255.0, 0xf0/255.0, 0.99},
        .border      = {0xc5/255.0, 0xce/255.0, 0xdc/255.0, 1.0},
        .divider     = {0xd8/255.0, 0xde/255.0, 0xe9/255.0, 1.0},
        .accent      = {0x5e/255.0, 0x81/255.0, 0xac/255.0, 1.0},
        .accent_soft = {0x8f/255.0, 0xbc/255.0, 0xbb/255.0, 0.25},
        .accent_text = {0xff/255.0, 0xff/255.0, 0xff/255.0, 1.0},
        .tile_bg     = {0xf8/255.0, 0xfa/255.0, 0xfc/255.0, 1.0},
        .tile_hover  = {0xe2/255.0, 0xee/255.0, 0xf0/255.0, 1.0},
        .text        = {0x2e/255.0, 0x34/255.0, 0x40/255.0, 1.0},
        .text_sub    = {0x4c/255.0, 0x56/255.0, 0x6a/255.0, 1.0},
        .text_muted  = {0x6c/255.0, 0x76/255.0, 0x8a/255.0, 1.0},
        .close_hover = {0xbf/255.0, 0x61/255.0, 0x6a/255.0, 1.0},
    },
    {
        .name        = "mojave-dark",
        .bg          = {0x25/255.0, 0x23/255.0, 0x20/255.0, 0.98},
        .header_bg   = {0x1e/255.0, 0x1c/255.0, 0x1a/255.0, 0.99},
        .footer_bg   = {0x20/255.0, 0x1e/255.0, 0x1c/255.0, 0.99},
        .border      = {0x44/255.0, 0x40/255.0, 0x3b/255.0, 1.0},
        .divider     = {0x35/255.0, 0x32/255.0, 0x2e/255.0, 1.0},
        .accent      = {0x00/255.0, 0x68/255.0, 0xd6/255.0, 1.0},
        .accent_soft = {0x00/255.0, 0x68/255.0, 0xd6/255.0, 0.22},
        .accent_text = {0xff/255.0, 0xff/255.0, 0xff/255.0, 1.0},
        .tile_bg     = {0x32/255.0, 0x2f/255.0, 0x2c/255.0, 1.0},
        .tile_hover  = {0x26/255.0, 0x3a/255.0, 0x52/255.0, 1.0},
        .text        = {0xee/255.0, 0xed/255.0, 0xec/255.0, 1.0},
        .text_sub    = {0xb0/255.0, 0xae/255.0, 0xab/255.0, 1.0},
        .text_muted  = {0x88/255.0, 0x86/255.0, 0x82/255.0, 1.0},
        .close_hover = {0xd9/255.0, 0x53/255.0, 0x4f/255.0, 1.0},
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
    int sub_idx[TAB_COUNT];
    int scroll_y;
    int max_scroll;
    int hover_tab;
    int hover_sub;
    int hover_item;
    int hover_del_idx;
    int flash_item;
    int flash_ticks;
    bool hover_close;
    bool hover_clear;
    bool hover_search;
    bool hover_search_clear;
    bool hover_add_phrase;
    bool hover_edit_phrase;

    Rect tab_rects[TAB_COUNT];
    Rect sub_rects[10];
    int sub_count;
    Rect close_rect;
    Rect clear_rect;
    Rect search_rect;
    Rect search_clear_rect;
    Rect add_phrase_rect;
    Rect edit_phrase_rect;

    /* Rime-proxied input state */
    InputMode input_mode;
    char input_buf[256];       /* Committed text in search or active phrase field */
    char input_preedit[128];   /* Live Rime composing preedit (e.g. pinyin/english) */
    char draft_phrase_text[256];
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
    while (len > 0 && ((unsigned char)buf[len - 1] & 0xC0) == 0x80) {
        len--;
    }
    if (len > 0) len--;
    buf[len] = '\0';
}

static void str_append_safe(char *dst, size_t dst_sz, const char *src) {
    size_t cur = strlen(dst);
    if (cur + 1 >= dst_sz) return;
    size_t avail = dst_sz - cur - 1;
    strncat(dst, src, avail);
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

static void load_config(AppState *st) {
    const char *home = getenv("HOME");
    if (!home || !home[0]) return;
    char path[512];
    snprintf(path, sizeof(path), "%s/.config/mint-toolbox/config.ini", home);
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
        else if (strcasecmp(k, "default_tab") == 0) st->tab = parse_tab_name(v, st->tab);
        else if (strcasecmp(k, "font") == 0 && v[0]) snprintf(st->ui_font, sizeof(st->ui_font), "%s", v);
        else if (strcasecmp(k, "emoji_font") == 0 && v[0]) snprintf(st->emoji_font, sizeof(st->emoji_font), "%s", v);
        else if (strcasecmp(k, "nerd_font") == 0 && v[0]) snprintf(st->nerd_font, sizeof(st->nerd_font), "%s", v);
        else if (strcasecmp(k, "bg") == 0) parse_hex_color(v, &st->theme.bg);
        else if (strcasecmp(k, "header_bg") == 0) parse_hex_color(v, &st->theme.header_bg);
        else if (strcasecmp(k, "footer_bg") == 0) parse_hex_color(v, &st->theme.footer_bg);
        else if (strcasecmp(k, "border") == 0) parse_hex_color(v, &st->theme.border);
        else if (strcasecmp(k, "divider") == 0) parse_hex_color(v, &st->theme.divider);
        else if (strcasecmp(k, "accent") == 0) {
            if (parse_hex_color(v, &st->theme.accent)) {
                st->theme.accent_soft = st->theme.accent;
                st->theme.accent_soft.a = 0.18;
            }
        }
        else if (strcasecmp(k, "accent_text") == 0) parse_hex_color(v, &st->theme.accent_text);
        else if (strcasecmp(k, "tile_bg") == 0) parse_hex_color(v, &st->theme.tile_bg);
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
    /* Insert at top so newly added phrase is immediately visible */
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

/* ==================== Rime-Proxied Input & Search Engine ==================== */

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

static bool is_search_active(const AppState *st) {
    return (st->input_mode == INPUT_SEARCH) && (st->input_buf[0] != '\0' || st->input_preedit[0] != '\0');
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

    char query[384];
    snprintf(query, sizeof(query), "%s%s", st->input_buf, st->input_preedit);
    char *q = trim_ws(query);
    if (!q[0]) return;

    /* 1. Custom phrases first */
    for (int i = 0; i < st->phrase_count; i++) {
        push_search_match(st, KIND_PHRASE, st->phrases[i].text, st->phrases[i].desc, q);
    }

    /* 2. Nerd Font, Emoji, Kaomoji, Symbols */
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

    /* 3. Time entries */
    for (int i = 0; i < st->time_count; i++) {
        push_search_match(st, KIND_TIME, st->time_entries[i].value, st->time_entries[i].label, q);
    }
}

/* Drain events sent from lua/mint_toolbox_processor.lua */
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

        if (strncmp(line, "TEXT\t", 5) == 0) {
            const char *txt = line + 5;
            str_append_safe(st->input_buf, sizeof(st->input_buf), txt);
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
        } else if (strcmp(line, "BS") == 0) {
            if (st->input_preedit[0] != '\0') {
                st->input_preedit[0] = '\0';
            } else {
                utf8_pop_char(st->input_buf);
            }
            changed = true;
        } else if (strcmp(line, "ENTER") == 0) {
            if (st->input_mode == INPUT_PHRASE_TEXT) {
                char *trimmed = trim_ws(st->input_buf);
                if (trimmed[0]) {
                    snprintf(st->draft_phrase_text, sizeof(st->draft_phrase_text), "%s", trimmed);
                    st->input_buf[0] = '\0';
                    set_input_mode(st, INPUT_PHRASE_DESC);
                    changed = true;
                }
            } else if (st->input_mode == INPUT_PHRASE_DESC) {
                char *trimmed = trim_ws(st->input_buf);
                add_phrase(st, st->draft_phrase_text, trimmed);
                st->draft_phrase_text[0] = '\0';
                st->input_buf[0] = '\0';
                set_input_mode(st, INPUT_NONE);
                st->tab = TAB_PHRASES;
                changed = true;
            }
        } else if (strcmp(line, "ESC") == 0) {
            st->input_buf[0] = '\0';
            st->input_preedit[0] = '\0';
            st->draft_phrase_text[0] = '\0';
            st->search_count = 0;
            set_input_mode(st, INPUT_NONE);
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
    int usable_w = WIN_W - PAD_X * 2 - 8;
    if (is_search_active(st)) {
        *cols = 6;
        *gap = 7;
        *cell_w = (usable_w - (*cols - 1) * (*gap)) / (*cols);
        *cell_h = 44;
        return;
    }
    MainTab tab = st->tab;
    if (tab == TAB_EMOJI || tab == TAB_SYMBOLS || tab == TAB_NERDFONT) {
        *cols = 10;
        *gap = 6;
        *cell_w = (usable_w - (*cols - 1) * (*gap)) / (*cols);
        *cell_h = 44;
    } else if (tab == TAB_RECENT) {
        *cols = 6;
        *gap = 7;
        *cell_w = (usable_w - (*cols - 1) * (*gap)) / (*cols);
        *cell_h = 44;
    } else if (tab == TAB_KAOMOJI) {
        *cols = 3;
        *gap = 8;
        *cell_w = (usable_w - (*cols - 1) * (*gap)) / (*cols);
        *cell_h = 40;
    } else {
        *cols = 2;
        *gap = 8;
        *cell_w = (usable_w - (*cols - 1) * (*gap)) / (*cols);
        *cell_h = 48;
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
    st->close_rect        = (Rect){ WIN_W - 40, 7, 32, 32 };
    st->search_rect       = (Rect){ PAD_X, HEADER_H + 6, WIN_W - PAD_X * 2, 28 };
    st->search_clear_rect = (Rect){ WIN_W - PAD_X - 28, HEADER_H + 8, 24, 24 };

    st->clear_rect        = (Rect){ WIN_W - 64, HEADER_H + SEARCH_H + 5, 52, 24 };
    st->edit_phrase_rect  = (Rect){ WIN_W - 76, HEADER_H + SEARCH_H + 5, 64, 24 };
    st->add_phrase_rect   = (Rect){ WIN_W - 148, HEADER_H + SEARCH_H + 5, 64, 24 };

    double tx = 112;
    double tws[TAB_COUNT] = { 50, 56, 62, 50, 54, 50, 50 };
    for (int i = 0; i < TAB_COUNT; i++) {
        st->tab_rects[i] = (Rect){ tx, 9, tws[i], 28 };
        tx += tws[i] + 6;
    }

    int sc = 0;
    const SubCategory *cats = get_sub_categories(st->tab, &sc);
    st->sub_count = is_search_active(st) ? 0 : sc;
    double sx = PAD_X;
    for (int i = 0; i < st->sub_count && i < 10; i++) {
        int len = (int)strlen(cats[i].name);
        double sw = (len <= 6) ? 60 : (len <= 9 ? 72 : 84);
        st->sub_rects[i] = (Rect){ sx, HEADER_H + SEARCH_H + 5, sw, 24 };
        sx += sw + 6;
    }

    int count = get_current_item_count(st);
    int cols, cw, ch, gap;
    get_grid_metrics(st, &cols, &cw, &ch, &gap);
    int rows = (count + cols - 1) / cols;
    int content_h = rows > 0 ? (rows * ch + (rows - 1) * gap + 8) : 0;
    st->max_scroll = content_h > GRID_H ? (content_h - GRID_H) : 0;
    if (st->scroll_y < 0) st->scroll_y = 0;
    if (st->scroll_y > st->max_scroll) st->scroll_y = st->max_scroll;
}

static Rect get_phrase_del_rect(Rect card) {
    return (Rect){ card.x + card.w - 22, card.y + 4, 18, 18 };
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

/* ==================== UI Renderer ==================== */

static void render_ui(cairo_t *cr, AppState *st) {
    compute_layout(st);
    const Theme *th = &st->theme;

    char f_title[200], f_tab_b[200], f_tab[200], f_sub_b[200], f_sub[200];
    char f_card_lbl[200], f_card_val[200], f_kao[200], f_sym[200];
    char f_emoji[128], f_nerd[160], f_foot_ui[200], f_foot_em[320], f_foot_nf[320];

    make_font_str(f_title,    sizeof(f_title),    st->ui_font, "Bold 10");
    make_font_str(f_tab_b,    sizeof(f_tab_b),    st->ui_font, "Bold 9.5");
    make_font_str(f_tab,      sizeof(f_tab),      st->ui_font, "9.5");
    make_font_str(f_sub_b,    sizeof(f_sub_b),    st->ui_font, "Bold 8.5");
    make_font_str(f_sub,      sizeof(f_sub),      st->ui_font, "8.5");
    make_font_str(f_card_lbl, sizeof(f_card_lbl), st->ui_font, "8");
    make_font_str(f_card_val, sizeof(f_card_val), st->ui_font, "Bold 9.5");
    make_font_str(f_kao,      sizeof(f_kao),      st->ui_font, "9");
    make_font_str(f_sym,      sizeof(f_sym),      st->ui_font, "13");
    make_font_str(f_emoji,    sizeof(f_emoji),    st->emoji_font, "18");
    make_font_str(f_nerd,     sizeof(f_nerd),     st->nerd_font, "16");
    make_font_str(f_foot_ui,  sizeof(f_foot_ui),  st->ui_font, "9");
    snprintf(f_foot_em, sizeof(f_foot_em), "%s, %s 9", st->ui_font, st->emoji_font);
    snprintf(f_foot_nf, sizeof(f_foot_nf), "%s, %s 9.5", st->nerd_font, st->ui_font);

    /* Clear transparent background */
    cairo_save(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
    cairo_paint(cr);
    cairo_restore(cr);

    double r = st->has_argb ? CORNER_R : 0.0;
    cairo_save(cr);
    rounded_rect(cr, 0.5, 0.5, WIN_W - 1.0, WIN_H - 1.0, r);
    cairo_clip(cr);

    set_color(cr, th->bg);
    cairo_paint(cr);

    /* Header */
    set_color(cr, th->header_bg);
    cairo_rectangle(cr, 0, 0, WIN_W, HEADER_H);
    cairo_fill(cr);
    set_color(cr, th->divider);
    cairo_rectangle(cr, 0, HEADER_H - 1, WIN_W, 1);
    cairo_fill(cr);

    /* Brand icon + title */
    rounded_rect(cr, 12, 13, 20, 20, 6);
    set_color(cr, th->accent);
    cairo_fill(cr);
    cairo_save(cr);
    cairo_new_path(cr);
    set_color(cr, th->accent_text);
    cairo_set_line_width(cr, 1.8);
    cairo_move_to(cr, 18, 27);
    cairo_curve_to(cr, 18, 20, 24, 18, 27, 18);
    cairo_curve_to(cr, 27, 23, 24, 27, 18, 27);
    cairo_stroke(cr);
    cairo_restore(cr);

    draw_text_left(cr, f_title, "薄荷工具箱", 38, 15, 72, th->text);

    /* Main Tabs */
    for (int i = 0; i < TAB_COUNT; i++) {
        Rect tr = st->tab_rects[i];
        bool active = (!is_search_active(st) && (int)st->tab == i);
        bool hovered = (st->hover_tab == i);
        if (active) {
            rounded_rect(cr, tr.x, tr.y, tr.w, tr.h, 7);
            set_color(cr, th->accent);
            cairo_fill(cr);
            draw_text_centered(cr, f_tab_b, MAIN_TAB_NAMES[i], tr, th->accent_text, false);
        } else {
            if (hovered) {
                rounded_rect(cr, tr.x, tr.y, tr.w, tr.h, 7);
                set_color(cr, th->tile_bg);
                cairo_fill(cr);
            }
            draw_text_centered(cr, f_tab, MAIN_TAB_NAMES[i], tr,
                               hovered ? th->text : th->text_sub, false);
        }
    }

    /* Close button */
    if (st->hover_close) {
        rounded_rect(cr, st->close_rect.x, st->close_rect.y, st->close_rect.w, st->close_rect.h, 6);
        set_color(cr, th->close_hover);
        cairo_fill(cr);
    }
    cairo_save(cr);
    cairo_new_path(cr);
    set_color(cr, st->hover_close ? (Color){1, 1, 1, 1} : th->text_sub);
    cairo_set_line_width(cr, 1.7);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    double cx = st->close_rect.x + st->close_rect.w / 2.0;
    double cy = st->close_rect.y + st->close_rect.h / 2.0;
    cairo_move_to(cr, cx - 4.5, cy - 4.5);
    cairo_line_to(cr, cx + 4.5, cy + 4.5);
    cairo_move_to(cr, cx + 4.5, cy - 4.5);
    cairo_line_to(cr, cx - 4.5, cy + 4.5);
    cairo_stroke(cr);
    cairo_restore(cr);

    /* ==================== Search / Input Bar ==================== */
    bool input_active = (st->input_mode != INPUT_NONE);
    rounded_rect(cr, st->search_rect.x, st->search_rect.y, st->search_rect.w, st->search_rect.h, 8);
    set_color(cr, input_active ? th->tile_hover : th->tile_bg);
    cairo_fill_preserve(cr);
    set_color(cr, input_active ? th->accent : (st->hover_search ? th->text_muted : th->divider));
    cairo_set_line_width(cr, input_active ? 1.4 : 1.0);
    cairo_stroke(cr);

    /* Left icon in search/input bar */
    const char *bar_icon = (st->input_mode == INPUT_PHRASE_TEXT || st->input_mode == INPUT_PHRASE_DESC)
                           ? "\uf044" : "\uf002";
    Rect icon_r = { st->search_rect.x + 6, st->search_rect.y, 24, st->search_rect.h };
    char f_nf_sm[160];
    make_font_str(f_nf_sm, sizeof(f_nf_sm), st->nerd_font, "10.5");
    draw_text_centered(cr, f_nf_sm, bar_icon, icon_r, input_active ? th->accent : th->text_muted, false);

    double text_x = st->search_rect.x + 32;
    double text_y = st->search_rect.y + 6;
    double text_max_w = st->search_rect.w - 64;

    if (st->input_mode == INPUT_PHRASE_TEXT) {
        char line_txt[420];
        if (st->input_buf[0] || st->input_preedit[0]) {
            snprintf(line_txt, sizeof(line_txt), "短语内容：%s%s|", st->input_buf, st->input_preedit);
            draw_text_left(cr, f_foot_ui, line_txt, text_x, text_y, text_max_w, th->text);
        } else {
            draw_text_left(cr, f_foot_ui, "输入新短语内容（回车下一步，Esc 取消）...", text_x, text_y, text_max_w, th->text_muted);
        }
    } else if (st->input_mode == INPUT_PHRASE_DESC) {
        char line_txt[420];
        if (st->input_buf[0] || st->input_preedit[0]) {
            snprintf(line_txt, sizeof(line_txt), "备注说明：%s%s|", st->input_buf, st->input_preedit);
            draw_text_left(cr, f_foot_ui, line_txt, text_x, text_y, text_max_w, th->text);
        } else {
            draw_text_left(cr, f_foot_ui, "输入备注说明（回车保存，留空默认“常用短语”）...", text_x, text_y, text_max_w, th->text_muted);
        }
    } else if (st->input_mode == INPUT_SEARCH) {
        char line_txt[420];
        if (st->input_buf[0] || st->input_preedit[0]) {
            snprintf(line_txt, sizeof(line_txt), "%s%s|", st->input_buf, st->input_preedit);
            draw_text_left(cr, f_foot_ui, line_txt, text_x, text_y, text_max_w, th->text);
        } else {
            draw_text_left(cr, f_foot_ui, "直接打字搜索中英文（如 火箭 / python / git / 开心）...", text_x, text_y, text_max_w, th->text_muted);
        }
    } else {
        draw_text_left(cr, f_foot_ui, "点此检索全部分类（支持中文、拼音与 Nerd 图标名）", text_x, text_y, text_max_w, th->text_muted);
    }

    /* Clear / exit input button inside search bar */
    if (input_active) {
        if (st->hover_search_clear) {
            rounded_rect(cr, st->search_clear_rect.x, st->search_clear_rect.y,
                         st->search_clear_rect.w, st->search_clear_rect.h, 5);
            set_color(cr, th->close_hover);
            cairo_fill(cr);
        }
        draw_text_centered(cr, f_sub_b, "×", st->search_clear_rect,
                           st->hover_search_clear ? (Color){1, 1, 1, 1} : th->text_sub, false);
    }

    /* ==================== Sub-category / Action Bar ==================== */
    int sc = 0;
    const SubCategory *cats = get_sub_categories(st->tab, &sc);
    double sub_y = HEADER_H + SEARCH_H + 9;
    if (is_search_active(st)) {
        char info[128];
        snprintf(info, sizeof(info), "搜索结果（%d）", st->search_count);
        draw_text_left(cr, f_foot_ui, info, PAD_X + 2, sub_y, 240, th->accent);
    } else if (st->tab == TAB_RECENT) {
        char info[64];
        snprintf(info, sizeof(info), "最近使用（%d）", st->recent_count);
        draw_text_left(cr, f_foot_ui, info, PAD_X + 2, sub_y, 220, th->text_sub);
        if (st->recent_count > 0) {
            rounded_rect(cr, st->clear_rect.x, st->clear_rect.y, st->clear_rect.w, st->clear_rect.h, 12);
            set_color(cr, st->hover_clear ? th->close_hover : th->tile_bg);
            cairo_fill(cr);
            draw_text_centered(cr, f_sub, "清空", st->clear_rect,
                               st->hover_clear ? (Color){1, 1, 1, 1} : th->text_sub, false);
        }
    } else if (st->tab == TAB_PHRASES) {
        char info[128];
        snprintf(info, sizeof(info), "自定义短语（%d）", st->phrase_count);
        draw_text_left(cr, f_foot_ui, info, PAD_X + 2, sub_y, 220, th->text_sub);

        /* + 添加 button */
        bool adding = (st->input_mode == INPUT_PHRASE_TEXT || st->input_mode == INPUT_PHRASE_DESC);
        rounded_rect(cr, st->add_phrase_rect.x, st->add_phrase_rect.y, st->add_phrase_rect.w, st->add_phrase_rect.h, 12);
        set_color(cr, (adding || st->hover_add_phrase) ? th->accent : th->accent_soft);
        cairo_fill(cr);
        draw_text_centered(cr, f_sub_b, "+ 添加", st->add_phrase_rect,
                           (adding || st->hover_add_phrase) ? th->accent_text : th->accent, false);

        /* 编辑文件 button */
        rounded_rect(cr, st->edit_phrase_rect.x, st->edit_phrase_rect.y, st->edit_phrase_rect.w, st->edit_phrase_rect.h, 12);
        set_color(cr, st->hover_edit_phrase ? th->tile_hover : th->tile_bg);
        cairo_fill(cr);
        draw_text_centered(cr, f_sub, "编辑文件", st->edit_phrase_rect,
                           st->hover_edit_phrase ? th->text : th->text_sub, false);
    } else if (st->tab == TAB_TIME) {
        char live_banner[192];
        snprintf(live_banner, sizeof(live_banner), "当前时间  %s",
                 st->time_count > 3 ? st->time_entries[3].value : "");
        draw_text_left(cr, f_foot_ui, live_banner, PAD_X + 2, sub_y, WIN_W - 24, th->text_sub);
    } else {
        int cur_sub = st->sub_idx[st->tab];
        for (int i = 0; i < sc && i < 10; i++) {
            Rect sr = st->sub_rects[i];
            bool active = (i == cur_sub);
            bool hovered = (i == st->hover_sub);
            if (active) {
                rounded_rect(cr, sr.x, sr.y, sr.w, sr.h, 12);
                set_color(cr, th->accent_soft);
                cairo_fill_preserve(cr);
                set_color(cr, th->accent);
                cairo_set_line_width(cr, 1.0);
                cairo_stroke(cr);
                draw_text_centered(cr, f_sub_b, cats[i].name, sr, th->accent, false);
            } else {
                if (hovered) {
                    rounded_rect(cr, sr.x, sr.y, sr.w, sr.h, 12);
                    set_color(cr, th->tile_bg);
                    cairo_fill(cr);
                }
                draw_text_centered(cr, f_sub, cats[i].name, sr,
                                   hovered ? th->text : th->text_muted, false);
            }
        }
    }

    /* ==================== Grid Area ==================== */
    cairo_save(cr);
    cairo_rectangle(cr, 0, GRID_TOP, WIN_W, GRID_H);
    cairo_clip(cr);

    int count = get_current_item_count(st);
    if (count == 0) {
        Rect empty_r = { PAD_X, GRID_TOP, WIN_W - PAD_X * 2, GRID_H };
        const char *msg = "暂无内容";
        if (is_search_active(st)) msg = "未找到匹配项，试试其他中文或英文关键词";
        else if (st->tab == TAB_RECENT) msg = "暂无最近记录，点选任意项目后会自动保留在这里";
        else if (st->tab == TAB_PHRASES) msg = "暂无自定义短语，点右上角「+ 添加」新建一条";
        draw_text_centered(cr, f_tab, msg, empty_r, th->text_muted, true);
    } else {
        int cols, cw, ch, gap;
        get_grid_metrics(st, &cols, &cw, &ch, &gap);

        for (int i = 0; i < count; i++) {
            int row = i / cols;
            int col = i % cols;
            Rect ir = {
                PAD_X + col * (cw + gap),
                GRID_TOP + 2 + row * (ch + gap) - st->scroll_y,
                cw,
                ch
            };
            if (ir.y + ir.h < GRID_TOP || ir.y > GRID_BOTTOM) continue;

            bool hovered = (i == st->hover_item);
            bool flashed = (i == st->flash_item && st->flash_ticks > 0);
            rounded_rect(cr, ir.x, ir.y, ir.w, ir.h, 8);
            if (flashed) {
                set_color(cr, th->accent);
                cairo_fill(cr);
            } else {
                set_color(cr, hovered ? th->tile_hover : th->tile_bg);
                cairo_fill_preserve(cr);
                if (hovered) {
                    set_color(cr, th->accent);
                    cairo_set_line_width(cr, 1.4);
                    cairo_stroke(cr);
                } else {
                    cairo_new_path(cr);
                }
            }

            Color tile_fg = flashed ? th->accent_text : th->text;
            if (!is_search_active(st) && st->tab == TAB_TIME) {
                draw_text_left(cr, f_card_lbl, st->time_entries[i].label,
                               ir.x + 10, ir.y + 6, ir.w - 20,
                               flashed ? th->accent_text : (hovered ? th->accent : th->text_muted));
                draw_text_left(cr, f_card_val, st->time_entries[i].value,
                               ir.x + 10, ir.y + 22, ir.w - 20, tile_fg);
            } else if (!is_search_active(st) && st->tab == TAB_PHRASES) {
                draw_text_left(cr, f_card_lbl, st->phrases[i].desc,
                               ir.x + 10, ir.y + 6, ir.w - 34,
                               flashed ? th->accent_text : (hovered ? th->accent : th->text_muted));
                draw_text_left(cr, f_card_val, st->phrases[i].text,
                               ir.x + 10, ir.y + 22, ir.w - 24, tile_fg);
                /* Hover delete badge on phrase card */
                if (hovered && !flashed) {
                    Rect dr = get_phrase_del_rect(ir);
                    bool del_hov = (st->hover_del_idx == i);
                    rounded_rect(cr, dr.x, dr.y, dr.w, dr.h, 4);
                    set_color(cr, del_hov ? th->close_hover : th->bg);
                    cairo_fill(cr);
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

    if (st->max_scroll > 0) {
        double track_h = GRID_H - 8;
        double total_h = GRID_H + st->max_scroll;
        double thumb_h = fmax(24.0, track_h * (GRID_H / total_h));
        double thumb_y = GRID_TOP + 4 + (track_h - thumb_h) * ((double)st->scroll_y / st->max_scroll);
        rounded_rect(cr, WIN_W - 8, thumb_y, 4, thumb_h, 2);
        set_color(cr, th->accent);
        cairo_fill(cr);
    }

    cairo_restore(cr);

    /* ==================== Footer Bar ==================== */
    set_color(cr, th->footer_bg);
    cairo_rectangle(cr, 0, WIN_H - FOOTER_H, WIN_W, FOOTER_H);
    cairo_fill(cr);
    set_color(cr, th->divider);
    cairo_rectangle(cr, 0, WIN_H - FOOTER_H, WIN_W, 1);
    cairo_fill(cr);

    if (st->hover_item >= 0) {
        const char *desc = NULL;
        ItemKind kind = KIND_SYMBOL;
        const char *txt = get_item_info(st, st->hover_item, &desc, &kind);
        char hint[384] = {0};
        if ((kind == KIND_TIME || kind == KIND_PHRASE) && txt && desc) {
            snprintf(hint, sizeof(hint), "%s  ·  %s", desc, txt);
        } else if (txt && desc && desc[0]) {
            snprintf(hint, sizeof(hint), "%s  ·  %s", txt, desc);
        } else if (txt) {
            snprintf(hint, sizeof(hint), "%s", txt);
        }
        if (hint[0]) {
            const char *footer_font = f_foot_ui;
            if (kind == KIND_EMOJI) footer_font = f_foot_em;
            else if (kind == KIND_NERDFONT) footer_font = f_foot_nf;
            draw_text_left(cr, footer_font, hint, 12, WIN_H - FOOTER_H + 7, WIN_W - 24, th->accent);
        }
    }

    cairo_restore(cr);

    /* Outer border */
    rounded_rect(cr, 0.5, 0.5, WIN_W - 1.0, WIN_H - 1.0, r);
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
            PAD_X + col * (cw + gap),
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
        "  --search <query>       Preview or launch with initial search query\n"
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
    st.hover_tab = -1;
    st.hover_sub = -1;
    st.hover_item = -1;
    st.hover_del_idx = -1;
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
            snprintf(st.input_buf, sizeof(st.input_buf), "%s", cli_search);
            run_search(&st);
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
        snprintf(st.input_buf, sizeof(st.input_buf), "%s", cli_search);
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
        if (ay + WIN_H + 40 > scr_h) ay = ay - WIN_H - 8;
        else ay = ay + 36;
    } else {
        Window r_ret, c_ret;
        int rx = 0, ry = 0, wx = 0, wy = 0;
        unsigned int mask = 0;
        if (XQueryPointer(dpy, root, &r_ret, &c_ret, &rx, &ry, &wx, &wy, &mask)) {
            ax = rx - 40;
            ay = ry + 16;
        }
    }
    if (ax + WIN_W + 12 > scr_w) ax = scr_w - WIN_W - 12;
    if (ay + WIN_H + 12 > scr_h) ay = scr_h - WIN_H - 12;
    if (ax < 12) ax = 12;
    if (ay < 12) ay = 12;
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
            struct timeval tv = {0, 20000}; /* 20ms tick -> 50 FPS live search responsiveness */
            select(xfd + 1, &fds, NULL, NULL, &tv);

            if (st.flash_ticks > 0) {
                st.flash_ticks--;
                if (st.flash_ticks == 0) {
                    st.flash_item = -1;
                    need_redraw = true;
                }
            }

            if (st.tab == TAB_TIME && !is_search_active(&st)) {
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
                        bool inside = (rx >= st.win_x && rx <= st.win_x + WIN_W &&
                                       ry >= st.win_y && ry <= st.win_y + WIN_H);
                        if (!inside) {
                            g_should_quit = 1;
                            break;
                        }
                        double lx = rx - st.win_x, ly = ry - st.win_y;
                        if ((mask & Button1Mask) && rect_contains(st.close_rect, lx, ly)) {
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
                    st.hover_tab = -1;
                    st.hover_sub = -1;
                    st.hover_item = -1;
                    st.hover_del_idx = -1;
                    st.hover_close = false;
                    st.hover_clear = false;
                    st.hover_search = false;
                    st.hover_search_clear = false;
                    st.hover_add_phrase = false;
                    st.hover_edit_phrase = false;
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
                int nt = -1, ns = -1, ni = -1, ndel = -1;
                bool nc = rect_contains(st.close_rect, mx, my);
                bool nsc = (st.input_mode != INPUT_NONE && rect_contains(st.search_clear_rect, mx, my));
                bool nsr = (!nsc && rect_contains(st.search_rect, mx, my));
                bool nclr = (!is_search_active(&st) && st.tab == TAB_RECENT && st.recent_count > 0 && rect_contains(st.clear_rect, mx, my));
                bool nadd = (!is_search_active(&st) && st.tab == TAB_PHRASES && rect_contains(st.add_phrase_rect, mx, my));
                bool nedt = (!is_search_active(&st) && st.tab == TAB_PHRASES && rect_contains(st.edit_phrase_rect, mx, my));
                if (!nc && !nsc && !nsr && !nclr && !nadd && !nedt) {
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
                    ndel != st.hover_del_idx || nc != st.hover_close || nclr != st.hover_clear ||
                    nsr != st.hover_search || nsc != st.hover_search_clear ||
                    nadd != st.hover_add_phrase || nedt != st.hover_edit_phrase) {
                    st.hover_tab = nt;
                    st.hover_sub = ns;
                    st.hover_item = ni;
                    st.hover_del_idx = ndel;
                    st.hover_close = nc;
                    st.hover_clear = nclr;
                    st.hover_search = nsr;
                    st.hover_search_clear = nsc;
                    st.hover_add_phrase = nadd;
                    st.hover_edit_phrase = nedt;
                    need_redraw = true;
                }
            } else if (ev.type == ButtonPress) {
                unsigned int btn = ev.xbutton.button;
                double mx = ev.xbutton.x, my = ev.xbutton.y;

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

                /* Search clear / cancel input mode */
                if (st.input_mode != INPUT_NONE && rect_contains(st.search_clear_rect, mx, my)) {
                    st.input_buf[0] = '\0';
                    st.input_preedit[0] = '\0';
                    st.draft_phrase_text[0] = '\0';
                    st.search_count = 0;
                    set_input_mode(&st, INPUT_NONE);
                    need_redraw = true;
                    continue;
                }

                /* Click search bar -> enter search input mode */
                if (rect_contains(st.search_rect, mx, my)) {
                    if (st.input_mode != INPUT_SEARCH) {
                        st.input_buf[0] = '\0';
                        st.draft_phrase_text[0] = '\0';
                        set_input_mode(&st, INPUT_SEARCH);
                        run_search(&st);
                        need_redraw = true;
                    }
                    continue;
                }

                /* Recent clear button */
                if (!is_search_active(&st) && st.tab == TAB_RECENT && st.recent_count > 0 && rect_contains(st.clear_rect, mx, my)) {
                    st.recent_count = 0;
                    st.hover_item = -1;
                    st.hover_clear = false;
                    st.scroll_y = 0;
                    save_recents(&st);
                    need_redraw = true;
                    continue;
                }

                /* Phrases "+ 添加" button */
                if (!is_search_active(&st) && st.tab == TAB_PHRASES && rect_contains(st.add_phrase_rect, mx, my)) {
                    st.input_buf[0] = '\0';
                    st.draft_phrase_text[0] = '\0';
                    set_input_mode(&st, INPUT_PHRASE_TEXT);
                    need_redraw = true;
                    continue;
                }

                /* Phrases "编辑文件" button */
                if (!is_search_active(&st) && st.tab == TAB_PHRASES && rect_contains(st.edit_phrase_rect, mx, my)) {
                    open_phrases_file_external();
                    g_should_quit = 1;
                    break;
                }

                /* Main tab switch */
                bool handled = false;
                for (int i = 0; i < TAB_COUNT; i++) {
                    if (rect_contains(st.tab_rects[i], mx, my)) {
                        if (st.input_mode != INPUT_NONE) {
                            st.input_buf[0] = '\0';
                            st.draft_phrase_text[0] = '\0';
                            st.search_count = 0;
                            set_input_mode(&st, INPUT_NONE);
                        }
                        st.tab = (MainTab)i;
                        st.scroll_y = 0;
                        st.hover_item = -1;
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

                if (my < HEADER_H) {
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
                        st.flash_item = -1;
                        st.flash_ticks = 0;
                        need_redraw = true;
                        handled = true;
                        break;
                    }
                }
                if (handled) continue;

                /* Grid item click (or phrase delete) */
                bool is_del = false;
                int idx = hit_test_item(&st, mx, my, &is_del);
                if (idx >= 0) {
                    if (is_del && !is_search_active(&st) && st.tab == TAB_PHRASES) {
                        delete_phrase(&st, idx);
                        st.hover_item = -1;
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
