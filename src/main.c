#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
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

/* Runtime IPC paths */
#define PID_FILE        "/tmp/mint-toolbox.pid"
#define RESULT_FILE     "/tmp/mint-toolbox-result.txt"
#define RESULT_TMP_FILE "/tmp/mint-toolbox-result.txt.tmp"

/* Recent history limits */
#define MAX_RECENT      48

/* Window geometry */
#define WIN_W       540
#define WIN_H       400
#define CORNER_R    12.0
#define HEADER_H    46
#define SUBBAR_H    36
#define FOOTER_H    30
#define GRID_TOP    (HEADER_H + SUBBAR_H + 4)
#define GRID_BOTTOM (WIN_H - FOOTER_H - 4)
#define GRID_H      (GRID_BOTTOM - GRID_TOP)
#define PAD_X       12

/* Palette: 碧月青 (Mint Dark Green) */
typedef struct { double r, g, b, a; } Color;

static const Color C_BG          = {0x2f/255.0, 0x31/255.0, 0x32/255.0, 0.98};
static const Color C_HEADER_BG   = {0x27/255.0, 0x29/255.0, 0x2a/255.0, 0.99};
static const Color C_FOOTER_BG   = {0x29/255.0, 0x2b/255.0, 0x2c/255.0, 0.99};
static const Color C_BORDER      = {0x4a/255.0, 0x52/255.0, 0x4f/255.0, 1.0};
static const Color C_DIVIDER     = {0x3e/255.0, 0x43/255.0, 0x41/255.0, 1.0};
static const Color C_MINT        = {0x1c/255.0, 0xc8/255.0, 0x83/255.0, 1.0}; /* #1cc883 */
static const Color C_MINT_SOFT   = {0x1c/255.0, 0xc8/255.0, 0x83/255.0, 0.18};
static const Color C_MINT_DARK   = {0x0e/255.0, 0x25/255.0, 0x1c/255.0, 1.0};
static const Color C_TILE_BG     = {0x3a/255.0, 0x3d/255.0, 0x3e/255.0, 1.0};
static const Color C_TILE_HOVER  = {0x32/255.0, 0x4b/255.0, 0x42/255.0, 1.0};
static const Color C_TEXT        = {0xe8/255.0, 0xe8/255.0, 0xe8/255.0, 1.0};
static const Color C_TEXT_SUB    = {0xb0/255.0, 0xb8/255.0, 0xb5/255.0, 1.0};
static const Color C_TEXT_MUTED  = {0x88/255.0, 0x92/255.0, 0x8e/255.0, 1.0};
static const Color C_CLOSE_HOVER = {0xd9/255.0, 0x53/255.0, 0x4f/255.0, 1.0};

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
    KIND_TIME     = 4
} ItemKind;

typedef struct {
    ItemKind kind;
    char text[96];
    char desc[128];
} RecentItem;

typedef enum {
    TAB_RECENT   = 0,
    TAB_EMOJI    = 1,
    TAB_KAOMOJI  = 2,
    TAB_SYMBOLS  = 3,
    TAB_NERDFONT = 4,
    TAB_TIME     = 5,
    TAB_COUNT    = 6
} MainTab;

static const char *MAIN_TAB_NAMES[TAB_COUNT] = {
    "最近", "Emoji", "颜文字", "符号", "Nerd", "时间"
};

typedef struct {
    MainTab tab;
    int sub_idx[TAB_COUNT];
    int scroll_y;
    int max_scroll;
    int hover_tab;
    int hover_sub;
    int hover_item;
    int flash_item;
    int flash_ticks;
    bool hover_close;
    bool hover_clear;

    Rect tab_rects[TAB_COUNT];
    Rect sub_rects[10];
    int sub_count;
    Rect close_rect;
    Rect clear_rect;

    TimeEntry time_entries[12];
    int time_count;

    RecentItem recents[MAX_RECENT];
    int recent_count;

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
    char line[320];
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
        if (k < KIND_EMOJI || k > KIND_TIME) k = KIND_SYMBOL;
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

    /* Remove duplicate if already present */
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

static void get_grid_metrics(MainTab tab, int *cols, int *cell_w, int *cell_h, int *gap) {
    int usable_w = WIN_W - PAD_X * 2 - 8; /* reserve 8px for scrollbar */
    if (tab == TAB_EMOJI || tab == TAB_SYMBOLS || tab == TAB_NERDFONT) {
        *cols = 9;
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
    if (st->tab == TAB_RECENT) return st->recent_count;
    if (st->tab == TAB_TIME) return st->time_count;
    int sc = 0;
    const SubCategory *cats = get_sub_categories(st->tab, &sc);
    if (!cats || sc <= 0) return 0;
    int idx = st->sub_idx[st->tab];
    if (idx < 0 || idx >= sc) idx = 0;
    return cats[idx].count;
}

static const char *get_item_info(const AppState *st, int i, const char **desc_out, ItemKind *kind_out) {
    if (st->tab == TAB_RECENT) {
        if (i < 0 || i >= st->recent_count) return NULL;
        if (desc_out) *desc_out = st->recents[i].desc;
        if (kind_out) *kind_out = st->recents[i].kind;
        return st->recents[i].text;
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
    /* Close button */
    st->close_rect = (Rect){ WIN_W - 40, 7, 32, 32 };
    st->clear_rect = (Rect){ WIN_W - 64, HEADER_H + 6, 52, 24 };

    /* 6 Main tabs */
    double tx = 110;
    double tws[TAB_COUNT] = { 50, 56, 62, 50, 56, 50 };
    for (int i = 0; i < TAB_COUNT; i++) {
        st->tab_rects[i] = (Rect){ tx, 9, tws[i], 28 };
        tx += tws[i] + 6;
    }

    /* Sub categories */
    int sc = 0;
    const SubCategory *cats = get_sub_categories(st->tab, &sc);
    st->sub_count = sc;
    double sx = PAD_X;
    for (int i = 0; i < sc && i < 10; i++) {
        int len = (int)strlen(cats[i].name);
        double sw = (len <= 6) ? 54 : (len <= 9 ? 66 : 78);
        if (st->tab == TAB_EMOJI) {
            sw = (len <= 6) ? 55 : 68;
        }
        st->sub_rects[i] = (Rect){ sx, HEADER_H + 6, sw, 24 };
        sx += sw + 6;
    }

    /* Scroll limits */
    int count = get_current_item_count(st);
    int cols, cw, ch, gap;
    get_grid_metrics(st->tab, &cols, &cw, &ch, &gap);
    int rows = (count + cols - 1) / cols;
    int content_h = rows > 0 ? (rows * ch + (rows - 1) * gap + 8) : 0;
    st->max_scroll = content_h > GRID_H ? (content_h - GRID_H) : 0;
    if (st->scroll_y < 0) st->scroll_y = 0;
    if (st->scroll_y > st->max_scroll) st->scroll_y = st->max_scroll;
}

/* ==================== Text Drawing ==================== */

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

    /* Clear transparent background */
    cairo_save(cr);
    cairo_set_operator(cr, CAIRO_OPERATOR_CLEAR);
    cairo_paint(cr);
    cairo_restore(cr);

    /* Clip to outer rounded panel */
    double r = st->has_argb ? CORNER_R : 0.0;
    cairo_save(cr);
    rounded_rect(cr, 0.5, 0.5, WIN_W - 1.0, WIN_H - 1.0, r);
    cairo_clip(cr);

    /* Main panel background */
    set_color(cr, C_BG);
    cairo_paint(cr);

    /* Header background */
    set_color(cr, C_HEADER_BG);
    cairo_rectangle(cr, 0, 0, WIN_W, HEADER_H);
    cairo_fill(cr);

    /* Header bottom divider */
    set_color(cr, C_DIVIDER);
    cairo_rectangle(cr, 0, HEADER_H - 1, WIN_W, 1);
    cairo_fill(cr);

    /* Brand icon (mint leaf badge) + title */
    rounded_rect(cr, 12, 13, 20, 20, 6);
    set_color(cr, C_MINT);
    cairo_fill(cr);
    cairo_save(cr);
    cairo_new_path(cr);
    set_color(cr, C_MINT_DARK);
    cairo_set_line_width(cr, 1.8);
    cairo_move_to(cr, 18, 27);
    cairo_curve_to(cr, 18, 20, 24, 18, 27, 18);
    cairo_curve_to(cr, 27, 23, 24, 27, 18, 27);
    cairo_stroke(cr);
    cairo_restore(cr);

    draw_text_left(cr, "WenQuanYi Micro Hei Bold 10", "薄荷工具箱", 38, 15, 70, C_TEXT);

    /* Main Tabs */
    for (int i = 0; i < TAB_COUNT; i++) {
        Rect tr = st->tab_rects[i];
        bool active = ((int)st->tab == i);
        bool hovered = (st->hover_tab == i);
        if (active) {
            rounded_rect(cr, tr.x, tr.y, tr.w, tr.h, 7);
            set_color(cr, C_MINT);
            cairo_fill(cr);
            draw_text_centered(cr, "WenQuanYi Micro Hei Bold 9.5", MAIN_TAB_NAMES[i], tr, C_MINT_DARK, false);
        } else {
            if (hovered) {
                rounded_rect(cr, tr.x, tr.y, tr.w, tr.h, 7);
                set_color(cr, C_TILE_BG);
                cairo_fill(cr);
            }
            draw_text_centered(cr, "WenQuanYi Micro Hei 9.5", MAIN_TAB_NAMES[i], tr,
                               hovered ? C_TEXT : C_TEXT_SUB, false);
        }
    }

    /* Close button */
    if (st->hover_close) {
        rounded_rect(cr, st->close_rect.x, st->close_rect.y, st->close_rect.w, st->close_rect.h, 6);
        set_color(cr, C_CLOSE_HOVER);
        cairo_fill(cr);
    }
    cairo_save(cr);
    cairo_new_path(cr);
    set_color(cr, st->hover_close ? C_TEXT : C_TEXT_SUB);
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

    /* Sub-category bar */
    int sc = 0;
    const SubCategory *cats = get_sub_categories(st->tab, &sc);
    if (st->tab == TAB_RECENT) {
        char info[64];
        snprintf(info, sizeof(info), "最近使用（%d）", st->recent_count);
        draw_text_left(cr, "WenQuanYi Micro Hei 9", info, PAD_X + 2, HEADER_H + 10, 200, C_TEXT_SUB);
        if (st->recent_count > 0) {
            rounded_rect(cr, st->clear_rect.x, st->clear_rect.y, st->clear_rect.w, st->clear_rect.h, 12);
            set_color(cr, st->hover_clear ? C_CLOSE_HOVER : C_TILE_BG);
            cairo_fill(cr);
            draw_text_centered(cr, "WenQuanYi Micro Hei 8.5", "清空", st->clear_rect,
                               st->hover_clear ? C_TEXT : C_TEXT_SUB, false);
        }
    } else if (st->tab == TAB_TIME) {
        char live_banner[192];
        snprintf(live_banner, sizeof(live_banner), "当前时间  %s",
                 st->time_count > 3 ? st->time_entries[3].value : "");
        draw_text_left(cr, "WenQuanYi Micro Hei 9", live_banner, PAD_X + 2, HEADER_H + 10, WIN_W - 24, C_TEXT_SUB);
    } else {
        int cur_sub = st->sub_idx[st->tab];
        for (int i = 0; i < sc && i < 10; i++) {
            Rect sr = st->sub_rects[i];
            bool active = (i == cur_sub);
            bool hovered = (i == st->hover_sub);
            if (active) {
                rounded_rect(cr, sr.x, sr.y, sr.w, sr.h, 12);
                set_color(cr, C_MINT_SOFT);
                cairo_fill_preserve(cr);
                set_color(cr, C_MINT);
                cairo_set_line_width(cr, 1.0);
                cairo_stroke(cr);
                draw_text_centered(cr, "WenQuanYi Micro Hei Bold 8.5", cats[i].name, sr, C_MINT, false);
            } else {
                if (hovered) {
                    rounded_rect(cr, sr.x, sr.y, sr.w, sr.h, 12);
                    set_color(cr, C_TILE_BG);
                    cairo_fill(cr);
                }
                draw_text_centered(cr, "WenQuanYi Micro Hei 8.5", cats[i].name, sr,
                                   hovered ? C_TEXT : C_TEXT_MUTED, false);
            }
        }
    }

    /* Grid area (clipped) */
    cairo_save(cr);
    cairo_rectangle(cr, 0, GRID_TOP, WIN_W, GRID_H);
    cairo_clip(cr);

    int count = get_current_item_count(st);
    if (st->tab == TAB_RECENT && count == 0) {
        Rect empty_r = { PAD_X, GRID_TOP, WIN_W - PAD_X * 2, GRID_H };
        draw_text_centered(cr, "WenQuanYi Micro Hei 9.5", "暂无最近记录，点选任意项目后会自动保留在这里",
                           empty_r, C_TEXT_MUTED, false);
    } else {
        int cols, cw, ch, gap;
        get_grid_metrics(st->tab, &cols, &cw, &ch, &gap);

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
                set_color(cr, C_MINT);
                cairo_fill(cr);
            } else {
                set_color(cr, hovered ? C_TILE_HOVER : C_TILE_BG);
                cairo_fill_preserve(cr);
                if (hovered) {
                    set_color(cr, C_MINT);
                    cairo_set_line_width(cr, 1.4);
                    cairo_stroke(cr);
                } else {
                    cairo_new_path(cr);
                }
            }

            Color tile_fg = flashed ? C_MINT_DARK : C_TEXT;
            if (st->tab == TAB_TIME) {
                draw_text_left(cr, "WenQuanYi Micro Hei 8", st->time_entries[i].label,
                               ir.x + 10, ir.y + 6, ir.w - 20,
                               flashed ? C_MINT_DARK : (hovered ? C_MINT : C_TEXT_MUTED));
                draw_text_left(cr, "WenQuanYi Micro Hei Bold 10", st->time_entries[i].value,
                               ir.x + 10, ir.y + 22, ir.w - 20, tile_fg);
            } else {
                ItemKind kind = KIND_SYMBOL;
                const char *txt = get_item_info(st, i, NULL, &kind);
                if (!txt) continue;
                if (kind == KIND_EMOJI) {
                    draw_text_centered(cr, "Noto Color Emoji 18", txt, ir, tile_fg, false);
                } else if (kind == KIND_NERDFONT) {
                    draw_text_centered(cr, "Symbols Nerd Font Mono 16", txt, ir, tile_fg, false);
                } else if (kind == KIND_KAOMOJI || kind == KIND_TIME) {
                    draw_text_centered(cr, "WenQuanYi Micro Hei 9", txt, ir, tile_fg, true);
                } else {
                    draw_text_centered(cr, "WenQuanYi Micro Hei 13", txt, ir, tile_fg, false);
                }
            }
        }
    }

    /* Scrollbar if scrollable */
    if (st->max_scroll > 0) {
        double track_h = GRID_H - 8;
        double total_h = GRID_H + st->max_scroll;
        double thumb_h = fmax(24.0, track_h * (GRID_H / total_h));
        double thumb_y = GRID_TOP + 4 + (track_h - thumb_h) * ((double)st->scroll_y / st->max_scroll);
        rounded_rect(cr, WIN_W - 8, thumb_y, 4, thumb_h, 2);
        set_color(cr, C_MINT);
        cairo_fill(cr);
    }

    cairo_restore(cr);

    /* Footer bar: ONLY show hovered item's info */
    set_color(cr, C_FOOTER_BG);
    cairo_rectangle(cr, 0, WIN_H - FOOTER_H, WIN_W, FOOTER_H);
    cairo_fill(cr);
    set_color(cr, C_DIVIDER);
    cairo_rectangle(cr, 0, WIN_H - FOOTER_H, WIN_W, 1);
    cairo_fill(cr);

    if (st->hover_item >= 0) {
        const char *desc = NULL;
        ItemKind kind = KIND_SYMBOL;
        const char *txt = get_item_info(st, st->hover_item, &desc, &kind);
        char hint[256] = {0};
        if (kind == KIND_TIME && txt && desc) {
            snprintf(hint, sizeof(hint), "%s  ·  %s", desc, txt);
        } else if (txt && desc && desc[0]) {
            snprintf(hint, sizeof(hint), "%s  ·  %s", txt, desc);
        } else if (txt) {
            snprintf(hint, sizeof(hint), "%s", txt);
        }
        if (hint[0]) {
            const char *footer_font = "WenQuanYi Micro Hei 9";
            if (kind == KIND_EMOJI) footer_font = "WenQuanYi Micro Hei, Noto Color Emoji 9";
            else if (kind == KIND_NERDFONT) footer_font = "Symbols Nerd Font Mono, WenQuanYi Micro Hei 9.5";
            draw_text_left(cr, footer_font, hint, 12, WIN_H - FOOTER_H + 7, WIN_W - 24, C_MINT);
        }
    }

    cairo_restore(cr);

    /* Outer border */
    rounded_rect(cr, 0.5, 0.5, WIN_W - 1.0, WIN_H - 1.0, r);
    set_color(cr, C_BORDER);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
}

static int hit_test_item(const AppState *st, double x, double y) {
    if (y < GRID_TOP || y > GRID_BOTTOM) return -1;
    int count = get_current_item_count(st);
    int cols, cw, ch, gap;
    get_grid_metrics(st->tab, &cols, &cw, &ch, &gap);
    for (int i = 0; i < count; i++) {
        int row = i / cols;
        int col = i % cols;
        Rect ir = {
            PAD_X + col * (cw + gap),
            GRID_TOP + 2 + row * (ch + gap) - st->scroll_y,
            cw,
            ch
        };
        if (rect_contains(ir, x, y)) return i;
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

/* Cached XTest handle for instant repeated commits without dlopen overhead */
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

/* Write selected UTF-8 text atomically and signal Rime Lua via XTest Pause key */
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

static void cleanup_pid(void) {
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

int main(int argc, char **argv) {
    const char *preview_png = NULL;
    int initial_tab = TAB_EMOJI;
    bool audit_glyphs = false;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--render-preview") == 0 && i + 1 < argc) {
            preview_png = argv[++i];
        } else if (strcmp(argv[i], "--tab") == 0 && i + 1 < argc) {
            initial_tab = atoi(argv[++i]);
            if (initial_tab < 0 || initial_tab >= TAB_COUNT) initial_tab = TAB_EMOJI;
        } else if (strcmp(argv[i], "--audit-glyphs") == 0) {
            audit_glyphs = true;
        }
    }

    if (audit_glyphs) {
        cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 200, 60);
        cairo_t *cr = cairo_create(surf);
        int bad = 0;
        MainTab audit_tabs[4] = { TAB_EMOJI, TAB_KAOMOJI, TAB_SYMBOLS, TAB_NERDFONT };
        const char *fonts[4] = {
            "Noto Color Emoji 18",
            "WenQuanYi Micro Hei 9.5",
            "WenQuanYi Micro Hei 13",
            "Symbols Nerd Font Mono 16"
        };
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

    AppState st;
    memset(&st, 0, sizeof(st));
    st.tab = (MainTab)initial_tab;
    st.hover_tab = -1;
    st.hover_sub = -1;
    st.hover_item = -1;
    st.flash_item = -1;
    st.flash_ticks = 0;
    st.has_argb = true;
    refresh_time_entries(&st);
    load_recents(&st);

    /* Offscreen PNG preview mode for testing */
    if (preview_png) {
        if (st.tab == TAB_RECENT && st.recent_count == 0) {
            /* Populate sample recents in memory only for preview */
            st.recents[0] = (RecentItem){ KIND_EMOJI, "😄", "开心大笑" };
            st.recents[1] = (RecentItem){ KIND_NERDFONT, "\ue73c", "Python nf-dev-python" };
            st.recents[2] = (RecentItem){ KIND_KAOMOJI, "(≧▽≦)", "超级开心" };
            st.recents[3] = (RecentItem){ KIND_NERDFONT, "\ue702", "Git nf-dev-git" };
            st.recents[4] = (RecentItem){ KIND_SYMBOL, "→", "向右箭头" };
            st.recents[5] = (RecentItem){ KIND_EMOJI, "🚀", "火箭起飞" };
            st.recent_count = 6;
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

    Display *dpy = XOpenDisplay(NULL);
    if (!dpy) {
        fprintf(stderr, "mint-toolbox: cannot open X11 display\n");
        cleanup_pid();
        return 1;
    }

    int screen = DefaultScreen(dpy);
    Window root = RootWindow(dpy, screen);
    int scr_w = DisplayWidth(dpy, screen);
    int scr_h = DisplayHeight(dpy, screen);

    /* Try 32-bit ARGB visual for true anti-aliased rounded corners */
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

    /* Smart popup positioning */
    int ax = scr_w / 2 - WIN_W / 2;
    int ay = scr_h / 2 - WIN_H / 2;
    if (find_fcitx5_anchor(dpy, &ax, &ay)) {
        if (ay + WIN_H + 40 > scr_h) {
            ay = ay - WIN_H - 8;
        } else {
            ay = ay + 36;
        }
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
            struct timeval tv = {0, 35000};
            select(xfd + 1, &fds, NULL, NULL, &tv);

            if (st.flash_ticks > 0) {
                st.flash_ticks--;
                if (st.flash_ticks == 0) {
                    st.flash_item = -1;
                    need_redraw = true;
                }
            }

            if (st.tab == TAB_TIME) {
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
                if (!st.dragging && (st.hover_tab != -1 || st.hover_sub != -1 || st.hover_item != -1 || st.hover_close || st.hover_clear)) {
                    st.hover_tab = -1;
                    st.hover_sub = -1;
                    st.hover_item = -1;
                    st.hover_close = false;
                    st.hover_clear = false;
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
                int nt = -1, ns = -1, ni = -1;
                bool nc = rect_contains(st.close_rect, mx, my);
                bool nclr = (st.tab == TAB_RECENT && st.recent_count > 0 && rect_contains(st.clear_rect, mx, my));
                if (!nc && !nclr) {
                    for (int i = 0; i < TAB_COUNT; i++) {
                        if (rect_contains(st.tab_rects[i], mx, my)) { nt = i; break; }
                    }
                    for (int i = 0; i < st.sub_count; i++) {
                        if (rect_contains(st.sub_rects[i], mx, my)) { ns = i; break; }
                    }
                    ni = hit_test_item(&st, mx, my);
                }
                if (nt != st.hover_tab || ns != st.hover_sub || ni != st.hover_item || nc != st.hover_close || nclr != st.hover_clear) {
                    st.hover_tab = nt;
                    st.hover_sub = ns;
                    st.hover_item = ni;
                    st.hover_close = nc;
                    st.hover_clear = nclr;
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
                    st.hover_item = hit_test_item(&st, mx, my);
                    need_redraw = true;
                    continue;
                }
                if (btn == Button5) {
                    st.scroll_y += 48;
                    if (st.scroll_y > st.max_scroll) st.scroll_y = st.max_scroll;
                    st.hover_item = hit_test_item(&st, mx, my);
                    need_redraw = true;
                    continue;
                }
                if (btn != Button1) continue;

                if (rect_contains(st.close_rect, mx, my)) {
                    g_should_quit = 1;
                    break;
                }

                /* Clear recents button */
                if (st.tab == TAB_RECENT && st.recent_count > 0 && rect_contains(st.clear_rect, mx, my)) {
                    st.recent_count = 0;
                    st.hover_item = -1;
                    st.hover_clear = false;
                    st.scroll_y = 0;
                    save_recents(&st);
                    need_redraw = true;
                    continue;
                }

                bool handled = false;
                for (int i = 0; i < TAB_COUNT; i++) {
                    if (rect_contains(st.tab_rects[i], mx, my)) {
                        st.tab = (MainTab)i;
                        st.scroll_y = 0;
                        st.hover_item = -1;
                        st.flash_item = -1;
                        st.flash_ticks = 0;
                        if (st.tab == TAB_TIME) refresh_time_entries(&st);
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

                /* Grid item click -> commit immediately, record in Recent, and keep panel open */
                int idx = hit_test_item(&st, mx, my);
                if (idx >= 0) {
                    if (st.tab == TAB_TIME) refresh_time_entries(&st);
                    const char *desc = NULL;
                    ItemKind kind = KIND_SYMBOL;
                    const char *txt = get_item_info(&st, idx, &desc, &kind);
                    if (txt && txt[0]) {
                        char txt_copy[96], desc_copy[128];
                        snprintf(txt_copy, sizeof(txt_copy), "%s", txt);
                        snprintf(desc_copy, sizeof(desc_copy), "%s", desc ? desc : "");
                        commit_selection_and_signal(dpy, txt_copy);
                        add_recent(&st, kind, txt_copy, desc_copy);
                        /* If on Recent tab, item moved to slot 0 */
                        st.flash_item = (st.tab == TAB_RECENT) ? 0 : idx;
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

    cleanup_pid();
    fini_xtest();
    XCloseDisplay(dpy);
    return 0;
}
