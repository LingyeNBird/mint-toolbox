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

static void draw_text(cairo_t *cr, const char *font, const char *txt,
                      double x, double y, double w,
                      double r, double g, double b, double a,
                      PangoAlignment align) {
    PangoLayout *layout = pango_cairo_create_layout(cr);
    PangoFontDescription *desc = pango_font_description_from_string(font);
    pango_layout_set_font_description(layout, desc);
    pango_layout_set_text(layout, txt, -1);
    if (w > 0) {
        pango_layout_set_width(layout, (int)(w * PANGO_SCALE));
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

static void draw_deck_shadow(cairo_t *cr, double x, double y, double w, double h, double r) {
    /* Directional leftward + downward studio shadow so each overlapping card lifts cleanly */
    for (int i = 10; i >= 1; i--) {
        double t = (double)i / 10.0;
        double pad = 26.0 * t;
        double alpha = 0.42 * (1.0 - t) * (1.0 - t);
        rounded_rect(cr, x - pad * 0.95, y - pad * 0.15 + 14.0 * t,
                     w + pad * 1.15, h + pad * 0.95, r + pad * 0.4);
        cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, alpha);
        cairo_fill(cr);
    }
}

int main(void) {
    const int W = 1600;
    const int H = 772;

    /* Alternating Light / Dark order for razor-sharp edge contrast, ending on flagship 碧月青 in front */
    struct {
        const char *png;
        const char *zh;
        const char *id;
        double ar, ag, ab;
    } deck[6] = {
        { "/tmp/mint-th-nord.png",             "远山",   "nord",             0x5e/255.0, 0x81/255.0, 0xac/255.0 },
        { "/tmp/mint-th-mojave-dark.png",      "沙漠夜", "mojave-dark",      0x0a/255.0, 0x84/255.0, 0xff/255.0 },
        { "/tmp/mint-th-mint-light-blue.png",  "蓝水鸭", "mint-light-blue",  0x4a/255.0, 0x82/255.0, 0xe8/255.0 },
        { "/tmp/mint-th-mint-dark-blue.png",   "黑水鸭", "mint-dark-blue",   0x1a/255.0, 0xc0/255.0, 0xc6/255.0 },
        { "/tmp/mint-th-mint-light-green.png", "碧皓青", "mint-light-green", 0x1e/255.0, 0xa8/255.0, 0x71/255.0 },
        { "/tmp/mint-th-mint-dark-green.png",  "碧月青", "mint-dark-green",  0x1c/255.0, 0xc8/255.0, 0x83/255.0 },
    };

    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, W, H);
    cairo_t *cr = cairo_create(surface);
    cairo_set_antialias(cr, CAIRO_ANTIALIAS_BEST);

    rounded_rect(cr, 0, 0, W, H, 22.0);
    cairo_clip(cr);

    /* Matching quiet charcoal-obsidian studio backdrop */
    cairo_set_source_rgba(cr, 0.067, 0.078, 0.075, 1.0);
    cairo_paint(cr);

    /* Very subtle emerald ambient backlight behind front-right flagship card */
    cairo_pattern_t *back = cairo_pattern_create_radial(1220, 440, 40, 1220, 440, 560);
    cairo_pattern_add_color_stop_rgba(back, 0.0, 0.11, 0.78, 0.51, 0.09);
    cairo_pattern_add_color_stop_rgba(back, 1.0, 0.11, 0.78, 0.51, 0.0);
    cairo_set_source(cr, back);
    cairo_paint(cr);
    cairo_pattern_destroy(back);

    /* Clean header */
    draw_text(cr, "WenQuanYi Micro Hei Bold 19", "内置 6 套深浅主题", 52, 34, 340, 0.94, 0.96, 0.95, 1.0, PANGO_ALIGN_LEFT);
    draw_text(cr, "WenQuanYi Micro Hei 11", "面板内一键实时切换 · 支持 config.ini 自由覆写色值与字体",
              52, 68, 620, 0.54, 0.61, 0.58, 1.0, PANGO_ALIGN_LEFT);

    /* Cascading deck: huge 1.06x scale so every card's left 168px slice shows its full solid accent tab & hovered emoji */
    double scale = 1.06; /* 648*1.06 = 686.9 x 513.0 */
    double start_x = 42.0;
    double step_x  = 166.0;
    double start_y = 110.0;
    double step_y  = 16.0;

    for (int i = 0; i < 6; i++) {
        double x = start_x + i * step_x;
        double y = start_y + i * step_y;

        cairo_surface_t *img = cairo_image_surface_create_from_png(deck[i].png);
        if (cairo_surface_status(img) != CAIRO_STATUS_SUCCESS) {
            fprintf(stderr, "Failed to load %s\n", deck[i].png);
            cairo_surface_destroy(img);
            continue;
        }

        int iw = cairo_image_surface_get_width(img);
        int ih = cairo_image_surface_get_height(img);
        double pad = 14.0 * scale;
        double pw = (iw - 28.0) * scale;
        double ph = (ih - 28.0) * scale;

        /* Directional depth shadow cast onto the card behind it */
        draw_deck_shadow(cr, x + pad, y + pad, pw, ph, 14.0 * scale);

        /* Draw crisp window */
        cairo_save(cr);
        cairo_translate(cr, x, y);
        cairo_scale(cr, scale, scale);
        cairo_set_source_surface(cr, img, 0, 0);
        cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_BEST);
        cairo_paint(cr);
        cairo_restore(cr);
        cairo_surface_destroy(img);

        /* Clean label anchored directly under each card's exposed left strip */
        double lx = x + pad + 4.0;
        double ly = y + pad + ph + 16.0;
        cairo_set_source_rgba(cr, deck[i].ar, deck[i].ag, deck[i].ab, 1.0);
        cairo_arc(cr, lx + 4.5, ly + 8.5, 4.2, 0, 2 * M_PI);
        cairo_fill(cr);

        draw_text(cr, "WenQuanYi Micro Hei Bold 11", deck[i].zh,
                  lx + 15.0, ly, 130, 0.90, 0.93, 0.92, 1.0, PANGO_ALIGN_LEFT);
        draw_text(cr, "Liberation Sans 8.8", deck[i].id,
                  lx + 15.0, ly + 20.0, 142, 0.48, 0.55, 0.52, 1.0, PANGO_ALIGN_LEFT);
    }

    /* Subtle 1px outer frame hairline */
    cairo_reset_clip(cr);
    rounded_rect(cr, 0.5, 0.5, W - 1.0, H - 1.0, 21.5);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.08);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    cairo_status_t st = cairo_surface_write_to_png(surface, "assets/themes-gallery.png");
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    if (st != CAIRO_STATUS_SUCCESS) return 1;
    printf("Rendered assets/themes-gallery.png (%dx%d)\n", W, H);
    return 0;
}
