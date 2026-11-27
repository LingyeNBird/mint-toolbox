#define _POSIX_C_SOURCE 200809L
#include <cairo/cairo.h>
#include <math.h>
#include <pango/pangocairo.h>
#include <stdio.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static void rounded_rect(cairo_t *cr, double x, double y, double w, double h, double r) {
    if (r > w * 0.5) r = w * 0.5;
    if (r > h * 0.5) r = h * 0.5;
    cairo_new_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2.0, 0.0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0.0, M_PI / 2.0);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2.0, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 3.0 * M_PI / 2.0);
    cairo_close_path(cr);
}

static void draw_text(cairo_t *cr, const char *font_desc, const char *text,
                      double x, double y, double max_w,
                      double r, double g, double b, double a,
                      PangoAlignment align) {
    PangoLayout *layout = pango_cairo_create_layout(cr);
    PangoFontDescription *desc = pango_font_description_from_string(font_desc);
    pango_layout_set_font_description(layout, desc);
    pango_layout_set_text(layout, text, -1);
    if (max_w > 0) {
        pango_layout_set_width(layout, (int)(max_w * PANGO_SCALE));
        pango_layout_set_ellipsize(layout, PANGO_ELLIPSIZE_END);
    }
    pango_layout_set_alignment(layout, align);
    cairo_save(cr);
    cairo_set_source_rgba(cr, r, g, b, a);
    cairo_move_to(cr, x, y);
    pango_cairo_show_layout(cr, layout);
    cairo_restore(cr);
    pango_font_description_free(desc);
    g_object_unref(layout);
}

static void draw_soft_shadow(cairo_t *cr, double x, double y, double w, double h,
                             double r, double spread, double dy, double alpha) {
    for (int i = 10; i >= 1; i--) {
        double t = (double)i / 10.0;
        double pad = spread * t;
        double layer_a = alpha * (1.0 - t) * (1.0 - t) * 0.36;
        rounded_rect(cr, x - pad * 0.65, y - pad * 0.25 + dy * t,
                     w + pad * 1.3, h + pad * 1.15, r + pad * 0.5);
        cairo_set_source_rgba(cr, 0.0, 0.02, 0.03, layer_a);
        cairo_fill(cr);
    }
}

static void draw_mint_emblem(cairo_t *cr, double x, double y, double size) {
    double r = size * 0.26;
    /* Outer luminous glow */
    cairo_pattern_t *glow = cairo_pattern_create_radial(
        x + size * 0.5, y + size * 0.5, size * 0.15,
        x + size * 0.5, y + size * 0.5, size * 0.95);
    cairo_pattern_add_color_stop_rgba(glow, 0.0, 0.11, 0.85, 0.55, 0.42);
    cairo_pattern_add_color_stop_rgba(glow, 1.0, 0.11, 0.85, 0.55, 0.0);
    cairo_set_source(cr, glow);
    cairo_arc(cr, x + size * 0.5, y + size * 0.5, size * 0.95, 0, 2 * M_PI);
    cairo_fill(cr);
    cairo_pattern_destroy(glow);

    /* Squircle body */
    rounded_rect(cr, x, y, size, size, r);
    cairo_pattern_t *bg = cairo_pattern_create_linear(x, y, x + size, y + size);
    cairo_pattern_add_color_stop_rgba(bg, 0.0, 0.20, 0.90, 0.60, 1.0);
    cairo_pattern_add_color_stop_rgba(bg, 0.55, 0.10, 0.76, 0.49, 1.0);
    cairo_pattern_add_color_stop_rgba(bg, 1.0, 0.05, 0.50, 0.36, 1.0);
    cairo_set_source(cr, bg);
    cairo_fill(cr);
    cairo_pattern_destroy(bg);

    /* Specular rim */
    rounded_rect(cr, x + 0.75, y + 0.75, size - 1.5, size - 1.5, r - 0.5);
    cairo_pattern_t *rim = cairo_pattern_create_linear(x, y, x, y + size);
    cairo_pattern_add_color_stop_rgba(rim, 0.0, 1.0, 1.0, 1.0, 0.55);
    cairo_pattern_add_color_stop_rgba(rim, 1.0, 1.0, 1.0, 1.0, 0.05);
    cairo_set_source(cr, rim);
    cairo_set_line_width(cr, 1.5);
    cairo_stroke(cr);
    cairo_pattern_destroy(rim);

    /* Stylized Mint Leaf vector */
    cairo_save(cr);
    cairo_translate(cr, x + size * 0.5, y + size * 0.52);
    double s = size * 0.30;
    cairo_new_path(cr);
    cairo_move_to(cr, -s * 0.72, s * 0.75);
    cairo_curve_to(cr, -s * 0.95, -s * 0.25, -s * 0.15, -s * 1.02, s * 0.88, -s * 0.85);
    cairo_curve_to(cr, s * 0.95, 0.18 * s, s * 0.22, s * 0.95, -s * 0.72, s * 0.75);
    cairo_close_path(cr);
    cairo_set_source_rgba(cr, 0.96, 1.0, 0.98, 0.96);
    cairo_fill(cr);

    /* Leaf center vein */
    cairo_new_path(cr);
    cairo_move_to(cr, -s * 0.72, s * 0.75);
    cairo_curve_to(cr, -s * 0.12, s * 0.12, s * 0.25, -s * 0.26, s * 0.65, -s * 0.62);
    cairo_set_source_rgba(cr, 0.07, 0.58, 0.39, 0.85);
    cairo_set_line_width(cr, size * 0.048);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_stroke(cr);
    cairo_restore(cr);
}

static void draw_fcitx_mockup(cairo_t *cr, double x, double y, double w, double h) {
    draw_soft_shadow(cr, x, y, w, h, 14.0, 22.0, 10.0, 0.85);

    /* Fcitx5 Mint Dark Green card */
    rounded_rect(cr, x, y, w, h, 14.0);
    cairo_pattern_t *bg = cairo_pattern_create_linear(x, y, x, y + h);
    cairo_pattern_add_color_stop_rgba(bg, 0.0, 0.175, 0.192, 0.196, 0.98);
    cairo_pattern_add_color_stop_rgba(bg, 1.0, 0.135, 0.150, 0.155, 0.98);
    cairo_set_source(cr, bg);
    cairo_fill(cr);
    cairo_pattern_destroy(bg);

    /* Rim border */
    rounded_rect(cr, x + 0.5, y + 0.5, w - 1.0, h - 1.0, 13.5);
    cairo_set_source_rgba(cr, 0.11, 0.78, 0.51, 0.42);
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);

    /* Top preedit row */
    draw_text(cr, "WenQuanYi Micro Hei Bold 13", "/", x + 18, y + 13, 30,
              0.24, 0.91, 0.63, 1.0, PANGO_ALIGN_LEFT);
    /* Caret */
    cairo_set_source_rgba(cr, 0.24, 0.91, 0.63, 0.9);
    cairo_rectangle(cr, x + 31, y + 15, 2.0, 18.0);
    cairo_fill(cr);

    draw_text(cr, "WenQuanYi Micro Hei 10", "Fcitx5 · 碧月青 · 输入 / 唤起工具箱",
              x + 48, y + 16, w - 110, 0.55, 0.67, 0.63, 0.9, PANGO_ALIGN_LEFT);

    /* Subtle divider */
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.07);
    cairo_rectangle(cr, x + 14, y + 44, w - 28, 1.0);
    cairo_fill(cr);

    /* Active candidate #1 pill */
    double py = y + 54;
    double ph = 40;
    rounded_rect(cr, x + 14, py, 224, ph, 9.0);
    cairo_pattern_t *hi = cairo_pattern_create_linear(x + 14, py, x + 238, py + ph);
    cairo_pattern_add_color_stop_rgba(hi, 0.0, 0.14, 0.84, 0.55, 1.0);
    cairo_pattern_add_color_stop_rgba(hi, 1.0, 0.09, 0.69, 0.45, 1.0);
    cairo_set_source(cr, hi);
    cairo_fill(cr);
    cairo_pattern_destroy(hi);

    draw_text(cr, "WenQuanYi Micro Hei Bold 12.5", "1. 🧰 打开薄荷工具箱",
              x + 26, py + 9, 205, 0.04, 0.14, 0.10, 1.0, PANGO_ALIGN_LEFT);

    /* Candidate #2, #3, #4 */
    draw_text(cr, "WenQuanYi Micro Hei 12.5", "2. /",
              x + 256, py + 9, 60, 0.80, 0.85, 0.84, 0.85, PANGO_ALIGN_LEFT);
    draw_text(cr, "WenQuanYi Micro Hei 12.5", "3. ÷",
              x + 318, py + 9, 60, 0.80, 0.85, 0.84, 0.85, PANGO_ALIGN_LEFT);
    draw_text(cr, "WenQuanYi Micro Hei 12.5", "4. 、",
              x + 382, py + 9, 60, 0.80, 0.85, 0.84, 0.85, PANGO_ALIGN_LEFT);
    draw_text(cr, "WenQuanYi Micro Hei 12.5", "5. ╱",
              x + 444, py + 9, 55, 0.80, 0.85, 0.84, 0.70, PANGO_ALIGN_LEFT);
}

static void draw_stat_card(cairo_t *cr, double x, double y, double w, double h,
                           const char *value, const char *label) {
    rounded_rect(cr, x, y, w, h, 13.0);
    cairo_pattern_t *bg = cairo_pattern_create_linear(x, y, x, y + h);
    cairo_pattern_add_color_stop_rgba(bg, 0.0, 1.0, 1.0, 1.0, 0.065);
    cairo_pattern_add_color_stop_rgba(bg, 1.0, 1.0, 1.0, 1.0, 0.025);
    cairo_set_source(cr, bg);
    cairo_fill(cr);
    cairo_pattern_destroy(bg);

    rounded_rect(cr, x + 0.5, y + 0.5, w - 1.0, h - 1.0, 12.5);
    cairo_pattern_t *rim = cairo_pattern_create_linear(x, y, x, y + h);
    cairo_pattern_add_color_stop_rgba(rim, 0.0, 1.0, 1.0, 1.0, 0.16);
    cairo_pattern_add_color_stop_rgba(rim, 1.0, 1.0, 1.0, 1.0, 0.03);
    cairo_set_source(cr, rim);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
    cairo_pattern_destroy(rim);

    /* Subtle left mint bar */
    rounded_rect(cr, x + 12, y + 16, 3.0, h - 32, 1.5);
    cairo_set_source_rgba(cr, 0.17, 0.85, 0.57, 0.85);
    cairo_fill(cr);

    draw_text(cr, "Liberation Sans Bold 19", value,
              x + 26, y + 12, w - 36, 0.35, 0.94, 0.69, 1.0, PANGO_ALIGN_LEFT);
    draw_text(cr, "WenQuanYi Micro Hei 10.5", label,
              x + 26, y + 46, w - 36, 0.72, 0.80, 0.78, 0.92, PANGO_ALIGN_LEFT);
}

static void draw_pill(cairo_t *cr, double x, double y, double w, double h,
                      const char *text, double accent_alpha, int show_dot) {
    rounded_rect(cr, x, y, w, h, h * 0.5);
    cairo_set_source_rgba(cr, 0.11, 0.78, 0.51, accent_alpha);
    cairo_fill(cr);

    rounded_rect(cr, x + 0.5, y + 0.5, w - 1.0, h - 1.0, (h - 1.0) * 0.5);
    cairo_set_source_rgba(cr, 0.30, 0.92, 0.66, accent_alpha > 0.12 ? 0.48 : 0.26);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    if (show_dot) {
        double dx = x + 15.0;
        double dy = y + h * 0.5;
        cairo_set_source_rgba(cr, 0.25, 0.95, 0.67, 0.32);
        cairo_arc(cr, dx, dy, 6.0, 0, 2 * M_PI);
        cairo_fill(cr);
        cairo_set_source_rgba(cr, 0.32, 0.96, 0.70, 1.0);
        cairo_arc(cr, dx, dy, 3.0, 0, 2 * M_PI);
        cairo_fill(cr);
        draw_text(cr, "WenQuanYi Micro Hei Bold 9.5", text,
                  x + 26, y + (h - 15) * 0.5 - 1, w - 34,
                  0.88, 0.99, 0.94, 0.98, PANGO_ALIGN_LEFT);
    } else {
        draw_text(cr, "WenQuanYi Micro Hei Bold 9.5", text,
                  x, y + (h - 15) * 0.5 - 1, w,
                  0.84, 0.98, 0.92, 0.95, PANGO_ALIGN_CENTER);
    }
}

static void draw_window_png(cairo_t *cr, const char *path,
                            double x, double y, double scale,
                            double shadow_alpha, double rim_alpha) {
    cairo_surface_t *img = cairo_image_surface_create_from_png(path);
    if (cairo_surface_status(img) != CAIRO_STATUS_SUCCESS) {
        fprintf(stderr, "Failed to load %s\n", path);
        cairo_surface_destroy(img);
        return;
    }
    int iw = cairo_image_surface_get_width(img);
    int ih = cairo_image_surface_get_height(img);
    /* The rendered preview PNG already has 14px shadow padding around the 620x456 panel */
    double pad = 14.0 * scale;
    double pw = (iw - 28.0) * scale;
    double ph = (ih - 28.0) * scale;

    draw_soft_shadow(cr, x + pad, y + pad, pw, ph, 16.0 * scale, 28.0 * scale, 18.0 * scale, shadow_alpha);

    if (rim_alpha > 0.0) {
        cairo_pattern_t *aura = cairo_pattern_create_radial(
            x + pad + pw * 0.5, y + pad + ph * 0.45, pw * 0.15,
            x + pad + pw * 0.5, y + pad + ph * 0.45, pw * 0.72);
        cairo_pattern_add_color_stop_rgba(aura, 0.0, 0.15, 0.85, 0.56, rim_alpha);
        cairo_pattern_add_color_stop_rgba(aura, 1.0, 0.15, 0.85, 0.56, 0.0);
        cairo_set_source(cr, aura);
        cairo_rectangle(cr, x - 60, y - 60, iw * scale + 120, ih * scale + 120);
        cairo_fill(cr);
        cairo_pattern_destroy(aura);
    }

    cairo_save(cr);
    cairo_translate(cr, x, y);
    cairo_scale(cr, scale, scale);
    cairo_set_source_surface(cr, img, 0, 0);
    cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_BEST);
    cairo_paint(cr);
    cairo_restore(cr);

    cairo_surface_destroy(img);
}

static void draw_search_spotlight_card(cairo_t *cr, const char *search_png,
                                       double x, double y, double w, double h) {
    draw_soft_shadow(cr, x, y, w, h, 14.0, 22.0, 12.0, 0.85);

    cairo_surface_t *img = cairo_image_surface_create_from_png(search_png);
    if (cairo_surface_status(img) != CAIRO_STATUS_SUCCESS) {
        cairo_surface_destroy(img);
        return;
    }

    /* Clip cleanly to show the search bar + rocket search results (Emoji + Nerd Font!) */
    cairo_save(cr);
    rounded_rect(cr, x, y, w, h, 14.0);
    cairo_clip(cr);

    /* Fill card base */
    cairo_set_source_rgba(cr, 0.11, 0.13, 0.14, 1.0);
    cairo_paint(cr);

    /* Scale & offset so the flush top search bar (y≈14 in PNG) and rocket results sit neatly in the card */
    double s = w / 620.0;
    cairo_save(cr);
    cairo_translate(cr, x - 14.0 * s, y - 14.0 * s);
    cairo_scale(cr, s, s);
    cairo_set_source_surface(cr, img, 0, 0);
    cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_BEST);
    cairo_paint(cr);
    cairo_restore(cr);

    /* Bottom gradient fade + sleek caption bar */
    cairo_pattern_t *fade = cairo_pattern_create_linear(x, y + h - 52, x, y + h);
    cairo_pattern_add_color_stop_rgba(fade, 0.0, 0.08, 0.11, 0.11, 0.0);
    cairo_pattern_add_color_stop_rgba(fade, 0.55, 0.08, 0.11, 0.11, 0.88);
    cairo_pattern_add_color_stop_rgba(fade, 1.0, 0.07, 0.10, 0.10, 0.98);
    cairo_set_source(cr, fade);
    cairo_rectangle(cr, x, y + h - 52, w, 52);
    cairo_fill(cr);
    cairo_pattern_destroy(fade);

    draw_text(cr, "WenQuanYi Micro Hei Bold 10", "🔍 跨分类中英文实时检索 · Emoji + Nerd Font",
              x + 14, y + h - 25, w - 28, 0.42, 0.94, 0.72, 0.98, PANGO_ALIGN_LEFT);
    cairo_restore(cr);

    /* Glass rim */
    rounded_rect(cr, x + 0.5, y + 0.5, w - 1.0, h - 1.0, 13.5);
    cairo_set_source_rgba(cr, 0.25, 0.90, 0.63, 0.35);
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);

    cairo_surface_destroy(img);
}

int main(void) {
    const int W = 1600;
    const int H = 900;

    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, W, H);
    cairo_t *cr = cairo_create(surface);
    cairo_set_antialias(cr, CAIRO_ANTIALIAS_BEST);

    /* Clip whole banner to sleek rounded canvas */
    rounded_rect(cr, 0, 0, W, H, 26.0);
    cairo_clip(cr);

    /* 1. Deep Obsidian-Emerald Studio Background */
    cairo_pattern_t *bg = cairo_pattern_create_linear(0, 0, W, H);
    cairo_pattern_add_color_stop_rgba(bg, 0.0, 0.043, 0.070, 0.067, 1.0);
    cairo_pattern_add_color_stop_rgba(bg, 0.5, 0.055, 0.094, 0.086, 1.0);
    cairo_pattern_add_color_stop_rgba(bg, 1.0, 0.035, 0.055, 0.068, 1.0);
    cairo_set_source(cr, bg);
    cairo_paint(cr);
    cairo_pattern_destroy(bg);

    /* 2. Multi-layered Aurora Blooms */
    struct { double cx, cy, rad, r, g, b, a; } orbs[] = {
        { 1180, 260, 560, 0.11, 0.80, 0.52, 0.22 },
        { 840,  420, 480, 0.08, 0.68, 0.55, 0.14 },
        { 180,  760, 460, 0.06, 0.58, 0.48, 0.16 },
        { 1420, 780, 400, 0.14, 0.82, 0.58, 0.15 },
        { 220,  140, 360, 0.12, 0.78, 0.52, 0.12 },
    };
    for (size_t i = 0; i < sizeof(orbs) / sizeof(orbs[0]); i++) {
        cairo_pattern_t *p = cairo_pattern_create_radial(
            orbs[i].cx, orbs[i].cy, 10.0, orbs[i].cx, orbs[i].cy, orbs[i].rad);
        cairo_pattern_add_color_stop_rgba(p, 0.0, orbs[i].r, orbs[i].g, orbs[i].b, orbs[i].a);
        cairo_pattern_add_color_stop_rgba(p, 1.0, orbs[i].r, orbs[i].g, orbs[i].b, 0.0);
        cairo_set_source(cr, p);
        cairo_paint(cr);
        cairo_pattern_destroy(p);
    }

    /* 3. Architectural Micro-Grid */
    cairo_save(cr);
    cairo_set_line_width(cr, 1.0);
    for (int gx = 40; gx < W; gx += 40) {
        cairo_set_source_rgba(cr, 0.65, 0.95, 0.82, 0.032);
        cairo_move_to(cr, gx + 0.5, 0);
        cairo_line_to(cr, gx + 0.5, H);
        cairo_stroke(cr);
    }
    for (int gy = 40; gy < H; gy += 40) {
        cairo_set_source_rgba(cr, 0.65, 0.95, 0.82, 0.032);
        cairo_move_to(cr, 0, gy + 0.5);
        cairo_line_to(cr, W, gy + 0.5);
        cairo_stroke(cr);
    }
    /* Subtle intersection dots */
    for (int gx = 80; gx < W; gx += 80) {
        for (int gy = 80; gy < H; gy += 80) {
            cairo_set_source_rgba(cr, 0.40, 0.95, 0.72, 0.085);
            cairo_arc(cr, gx + 0.5, gy + 0.5, 1.2, 0, 2 * M_PI);
            cairo_fill(cr);
        }
    }
    cairo_restore(cr);

    /* 4. Left Editorial Hero Column */
    double lx = 68.0;

    /* Top badge */
    draw_pill(cr, lx, 62, 224, 28, "v1.3 · OPEN SOURCE · MIT", 0.16, 1);

    /* Brand emblem + Wordmark */
    draw_mint_emblem(cr, lx, 114, 62);
    draw_text(cr, "Liberation Sans Bold 44", "Mint Toolbox",
              lx + 80, 110, 470, 0.96, 0.99, 0.98, 1.0, PANGO_ALIGN_LEFT);
    draw_text(cr, "WenQuanYi Micro Hei Bold 15", "薄荷工具箱 · Linux 极简原生浮窗扩展",
              lx + 82, 168, 460, 0.44, 0.92, 0.71, 0.95, PANGO_ALIGN_LEFT);

    /* Main editorial headline */
    draw_text(cr, "WenQuanYi Micro Hei Bold 24", "敲下 / 键，让 Fcitx5 + Rime",
              lx, 224, 540, 0.95, 0.98, 0.97, 1.0, PANGO_ALIGN_LEFT);
    draw_text(cr, "WenQuanYi Micro Hei Bold 24", "拥有原生级可视化点选体验",
              lx, 266, 540, 0.30, 0.92, 0.66, 1.0, PANGO_ALIGN_LEFT);

    draw_text(cr, "WenQuanYi Micro Hei 12.5",
              "不抢宿主焦点 · 零剪贴板原生上屏 · 支持中英文跨分类实时检索",
              lx, 322, 540, 0.68, 0.78, 0.75, 0.92, PANGO_ALIGN_LEFT);

    /* Fcitx5 Candidate Bar Mockup */
    draw_fcitx_mockup(cr, lx, 370, 512, 110);

    /* Glowing connector line from Fcitx5 candidate bar to Hero Main Window */
    cairo_save(cr);
    cairo_new_path(cr);
    cairo_move_to(cr, lx + 516, 444);
    cairo_curve_to(cr, lx + 558, 444, lx + 560, 392, 626, 392);
    cairo_set_source_rgba(cr, 0.22, 0.92, 0.63, 0.72);
    cairo_set_line_width(cr, 2.2);
    double dashes[] = { 6.0, 5.0 };
    cairo_set_dash(cr, dashes, 2, 0);
    cairo_stroke(cr);
    /* Arrowhead */
    cairo_set_dash(cr, NULL, 0, 0);
    cairo_new_path(cr);
    cairo_move_to(cr, 628, 392);
    cairo_line_to(cr, 617, 385);
    cairo_line_to(cr, 617, 399);
    cairo_close_path(cr);
    cairo_fill(cr);
    cairo_restore(cr);

    /* 2x2 Feature Stat Bento */
    double by = 516;
    double cw = 248, ch = 80, cg = 16;
    draw_stat_card(cr, lx,          by,          cw, ch, "1,619",   "CLDR 中文命名 Emoji");
    draw_stat_card(cr, lx + cw + cg, by,         cw, ch, "192+",    "Nerd Font v3 · 颜文字 · 符号");
    draw_stat_card(cr, lx,          by + ch + cg, cw, ch, "~220 KB", "纯 C 原生 · 零剪贴板死锁");
    draw_stat_card(cr, lx + cw + cg, by + ch + cg, cw, ch, "6 Themes", "碧月青 / 浅色 / Nord 自由定制");

    /* Bottom Tech Stack Pills */
    double ty = 736;
    const char *chips[] = { "Pure C11", "X11 · Cairo", "Rime Lua", "Fcitx5", "WSLg Ready" };
    double chip_w[] = { 86, 102, 92, 76, 106 };
    double cx = lx;
    for (int i = 0; i < 5; i++) {
        draw_pill(cr, cx, ty, chip_w[i], 30, chips[i], 0.09, 0);
        cx += chip_w[i] + 10;
    }

    draw_text(cr, "Liberation Sans 10.5",
              "Works with oh-my-rime · rime-ice · wanxiang & any Fcitx5-Rime schema",
              lx, 796, 540, 0.50, 0.62, 0.59, 0.85, PANGO_ALIGN_LEFT);

    /* Subtle version / footer rule on left */
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.08);
    cairo_rectangle(cr, lx, 834, 512, 1.0);
    cairo_fill(cr);
    draw_text(cr, "WenQuanYi Micro Hei 10",
              "MIT License · 零 Electron / Python 运行时依赖 · 毫秒级浮窗响应",
              lx, 846, 512, 0.48, 0.59, 0.56, 0.80, PANGO_ALIGN_LEFT);

    /* 5. Right Layered Product Stage */
    /* Layer 1 (Back-Top-Right): Light Theme */
    draw_window_png(cr, "assets/preview-light.png", 1044, 54, 0.77, 0.75, 0.0);
    draw_pill(cr, 1344, 22, 184, 26, "☀  碧皓青 · 浅色主题", 0.22, 0);

    /* Layer 2 (Main Centerpiece): Dark Theme Emoji */
    draw_window_png(cr, "assets/preview-emoji.png", 618, 154, 0.94, 0.95, 0.16);
    draw_pill(cr, 634, 118, 188, 26, "碧月青 · 深色主界面", 0.24, 1);

    /* Layer 3 (Bottom-Left Stage): Cross-category Search + Nerd Font Spotlight */
    draw_search_spotlight_card(cr, "assets/preview-search.png", 634, 646, 362, 186);

    /* Layer 4 (Front-Bottom-Right): Dedicated Add-Phrase Modal */
    draw_window_png(cr, "assets/preview-modal.png", 1022, 464, 0.79, 0.95, 0.10);
    draw_pill(cr, 1292, 850, 232, 26, "独立添加短语弹窗 · Tab 切栏", 0.24, 1);

    /* Outer ultra-fine glass frame stroke */
    cairo_reset_clip(cr);
    rounded_rect(cr, 1.0, 1.0, W - 2.0, H - 2.0, 25.0);
    cairo_pattern_t *frame = cairo_pattern_create_linear(0, 0, W, H);
    cairo_pattern_add_color_stop_rgba(frame, 0.0, 0.35, 0.95, 0.70, 0.30);
    cairo_pattern_add_color_stop_rgba(frame, 0.5, 1.0, 1.0, 1.0, 0.08);
    cairo_pattern_add_color_stop_rgba(frame, 1.0, 0.20, 0.85, 0.58, 0.25);
    cairo_set_source(cr, frame);
    cairo_set_line_width(cr, 2.0);
    cairo_stroke(cr);
    cairo_pattern_destroy(frame);

    cairo_status_t st = cairo_surface_write_to_png(surface, "assets/hero-showcase.png");
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    if (st != CAIRO_STATUS_SUCCESS) {
        fprintf(stderr, "Failed to write assets/hero-showcase.png\n");
        return 1;
    }
    printf("Rendered assets/hero-showcase.png (%dx%d)\n", W, H);
    return 0;
}
