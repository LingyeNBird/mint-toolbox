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
        double layer_a = alpha * (1.0 - t) * (1.0 - t) * 0.34;
        rounded_rect(cr, x - pad * 0.65, y - pad * 0.20 + dy * t,
                     w + pad * 1.30, h + pad * 1.15, r + pad * 0.45);
        cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, layer_a);
        cairo_fill(cr);
    }
}

static void draw_mint_mark(cairo_t *cr, double x, double y, double size) {
    double r = size * 0.25;
    rounded_rect(cr, x, y, size, size, r);
    cairo_set_source_rgba(cr, 0.11, 0.78, 0.51, 1.0);
    cairo_fill(cr);

    /* Minimal geometric mint leaf */
    cairo_save(cr);
    cairo_translate(cr, x + size * 0.5, y + size * 0.52);
    double s = size * 0.30;
    cairo_new_path(cr);
    cairo_move_to(cr, -s * 0.72, s * 0.75);
    cairo_curve_to(cr, -s * 0.95, -s * 0.25, -s * 0.15, -s * 1.02, s * 0.88, -s * 0.85);
    cairo_curve_to(cr, s * 0.95, 0.18 * s, s * 0.22, s * 0.95, -s * 0.72, s * 0.75);
    cairo_close_path(cr);
    cairo_set_source_rgba(cr, 0.04, 0.14, 0.10, 0.96);
    cairo_fill(cr);

    cairo_new_path(cr);
    cairo_move_to(cr, -s * 0.72, s * 0.75);
    cairo_curve_to(cr, -s * 0.12, s * 0.12, s * 0.25, -s * 0.26, s * 0.65, -s * 0.62);
    cairo_set_source_rgba(cr, 0.11, 0.78, 0.51, 0.92);
    cairo_set_line_width(cr, size * 0.052);
    cairo_set_line_cap(cr, CAIRO_LINE_CAP_ROUND);
    cairo_stroke(cr);
    cairo_restore(cr);
}

static void draw_fcitx_bar(cairo_t *cr, double x, double y, double w, double h) {
    draw_soft_shadow(cr, x, y, w, h, 12.0, 20.0, 10.0, 0.75);

    /* Clean flat Fcitx5 碧月青 candidate bar */
    rounded_rect(cr, x, y, w, h, 12.0);
    cairo_set_source_rgba(cr, 0.114, 0.129, 0.125, 1.0);
    cairo_fill_preserve(cr);
    cairo_set_source_rgba(cr, 0.22, 0.26, 0.24, 1.0);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    /* Preedit row */
    draw_text(cr, "Liberation Sans Bold 13", "/", x + 18, y + 12, 24,
              0.17, 0.84, 0.57, 1.0, PANGO_ALIGN_LEFT);
    cairo_set_source_rgba(cr, 0.17, 0.84, 0.57, 0.85);
    cairo_rectangle(cr, x + 28, y + 14, 1.8, 17.0);
    cairo_fill(cr);

    draw_text(cr, "WenQuanYi Micro Hei 9.5", "Fcitx5 · Rime",
              x + 44, y + 15, 200, 0.48, 0.54, 0.51, 1.0, PANGO_ALIGN_LEFT);

    /* 1px divider */
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.06);
    cairo_rectangle(cr, x + 1, y + 41, w - 2, 1.0);
    cairo_fill(cr);

    /* Active candidate #1 (flat solid mint accent) */
    double py = y + 50, ph = 36;
    rounded_rect(cr, x + 12, py, 214, ph, 8.0);
    cairo_set_source_rgba(cr, 0.11, 0.78, 0.51, 1.0);
    cairo_fill(cr);

    draw_text(cr, "WenQuanYi Micro Hei Bold 12", "1. 🧰 打开薄荷工具箱",
              x + 24, py + 8, 196, 0.03, 0.13, 0.09, 1.0, PANGO_ALIGN_LEFT);

    /* Candidates #2..#4 */
    draw_text(cr, "WenQuanYi Micro Hei 12", "2. /",
              x + 246, py + 8, 56, 0.65, 0.70, 0.68, 0.90, PANGO_ALIGN_LEFT);
    draw_text(cr, "WenQuanYi Micro Hei 12", "3. ÷",
              x + 310, py + 8, 56, 0.65, 0.70, 0.68, 0.90, PANGO_ALIGN_LEFT);
    draw_text(cr, "WenQuanYi Micro Hei 12", "4. 、",
              x + 374, py + 8, 56, 0.65, 0.70, 0.68, 0.80, PANGO_ALIGN_LEFT);
}

static void draw_window_png(cairo_t *cr, const char *path,
                            double x, double y, double scale, double shadow_alpha) {
    cairo_surface_t *img = cairo_image_surface_create_from_png(path);
    if (cairo_surface_status(img) != CAIRO_STATUS_SUCCESS) {
        fprintf(stderr, "Failed to load %s\n", path);
        cairo_surface_destroy(img);
        return;
    }
    int iw = cairo_image_surface_get_width(img);
    int ih = cairo_image_surface_get_height(img);
    double pad = 14.0 * scale;
    double pw = (iw - 28.0) * scale;
    double ph = (ih - 28.0) * scale;

    draw_soft_shadow(cr, x + pad, y + pad, pw, ph, 14.0 * scale, 32.0 * scale, 22.0 * scale, shadow_alpha);

    cairo_save(cr);
    cairo_translate(cr, x, y);
    cairo_scale(cr, scale, scale);
    cairo_set_source_surface(cr, img, 0, 0);
    cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_BEST);
    cairo_paint(cr);
    cairo_restore(cr);

    cairo_surface_destroy(img);
}

int main(void) {
    const int W = 1600;
    const int H = 820;

    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, W, H);
    cairo_t *cr = cairo_create(surface);
    cairo_set_antialias(cr, CAIRO_ANTIALIAS_BEST);

    /* Sleek rounded canvas */
    rounded_rect(cr, 0, 0, W, H, 22.0);
    cairo_clip(cr);

    /* 1. Quiet flat charcoal-obsidian backdrop */
    cairo_set_source_rgba(cr, 0.067, 0.078, 0.075, 1.0);
    cairo_paint(cr);

    /* Single restrained ambient backlight behind the product stage */
    cairo_pattern_t *back = cairo_pattern_create_radial(1060, 410, 40, 1060, 410, 620);
    cairo_pattern_add_color_stop_rgba(back, 0.0, 0.11, 0.78, 0.51, 0.10);
    cairo_pattern_add_color_stop_rgba(back, 1.0, 0.11, 0.78, 0.51, 0.0);
    cairo_set_source(cr, back);
    cairo_paint(cr);
    cairo_pattern_destroy(back);

    /* 2. Left Editorial Column (3 restrained tiers + Fcitx5 trigger bar) */
    double lx = 80.0;

    draw_mint_mark(cr, lx, 144, 44);
    draw_text(cr, "Liberation Sans Bold 34", "Mint Toolbox",
              lx + 60, 140, 420, 0.95, 0.97, 0.96, 1.0, PANGO_ALIGN_LEFT);

    draw_text(cr, "WenQuanYi Micro Hei Bold 28", "为 Linux Fcitx5 + Rime 打造的",
              lx, 234, 520, 0.94, 0.96, 0.95, 1.0, PANGO_ALIGN_LEFT);
    draw_text(cr, "WenQuanYi Micro Hei Bold 28", "原生悬浮工具箱",
              lx, 282, 520, 0.17, 0.84, 0.57, 1.0, PANGO_ALIGN_LEFT);

    draw_text(cr, "WenQuanYi Micro Hei 13",
              "敲下 / 即刻唤起 · 不抢焦点连点 · 零剪贴板原生上屏",
              lx, 348, 520, 0.58, 0.65, 0.62, 1.0, PANGO_ALIGN_LEFT);

    /* Fcitx5 trigger bar mockup */
    draw_fcitx_bar(cr, lx, 426, 456, 98);

    /* Quiet curved connector from candidate bar to main window */
    cairo_save(cr);
    cairo_new_path(cr);
    cairo_move_to(cr, lx + 464, 492);
    cairo_curve_to(cr, lx + 508, 492, lx + 516, 474, 624, 474);
    cairo_set_source_rgba(cr, 0.17, 0.84, 0.57, 0.55);
    cairo_set_line_width(cr, 1.8);
    double dashes[] = { 5.0, 5.0 };
    cairo_set_dash(cr, dashes, 2, 0);
    cairo_stroke(cr);
    cairo_set_dash(cr, NULL, 0, 0);
    cairo_new_path(cr);
    cairo_move_to(cr, 628, 474);
    cairo_line_to(cr, 618, 468);
    cairo_line_to(cr, 618, 480);
    cairo_close_path(cr);
    cairo_fill(cr);
    cairo_restore(cr);

    /* Minimal quiet footer capability list (no cards, no pill badges) */
    draw_text(cr, "WenQuanYi Micro Hei 11",
              "Emoji  ·  颜文字  ·  符号  ·  Nerd Font  ·  自定义短语  ·  实时时间",
              lx, 738, 520, 0.44, 0.50, 0.48, 1.0, PANGO_ALIGN_LEFT);

    /* 3. Right Product Stage: 2 large, crystal-clear windows (Light back + Dark hero front) */
    /* Back window: Light Theme (碧皓青) positioned so row 1 emojis sit cleanly above dark edge */
    draw_window_png(cr, "assets/preview-light.png", 968, 56, 0.90, 0.72);

    /* Foreground centerpiece: Dark Theme (碧月青) at crisp 1.12x scale */
    draw_window_png(cr, "assets/preview-emoji.png", 624, 224, 1.12, 0.96);

    /* Subtle 1px outer frame hairline */
    cairo_reset_clip(cr);
    rounded_rect(cr, 0.5, 0.5, W - 1.0, H - 1.0, 21.5);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.08);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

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
