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

int main(void) {
    const int W = 1600;
    const int H = 888;

    struct {
        const char *png;
        const char *zh;
        const char *id;
        double ar, ag, ab;
    } items[6] = {
        { "/tmp/mint-th-mint-dark-green.png",  "碧月青", "mint-dark-green",  0x1c/255.0, 0xc8/255.0, 0x83/255.0 },
        { "/tmp/mint-th-mint-dark-blue.png",   "黑水鸭", "mint-dark-blue",   0x1a/255.0, 0xc0/255.0, 0xc6/255.0 },
        { "/tmp/mint-th-mojave-dark.png",      "沙漠夜", "mojave-dark",      0x0a/255.0, 0x84/255.0, 0xff/255.0 },
        { "/tmp/mint-th-mint-light-green.png", "碧皓青", "mint-light-green", 0x1e/255.0, 0xa8/255.0, 0x71/255.0 },
        { "/tmp/mint-th-mint-light-blue.png",  "蓝水鸭", "mint-light-blue",  0x4a/255.0, 0x82/255.0, 0xe8/255.0 },
        { "/tmp/mint-th-nord.png",             "远山",   "nord",             0x5e/255.0, 0x81/255.0, 0xac/255.0 },
    };

    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, W, H);
    cairo_t *cr = cairo_create(surface);
    cairo_set_antialias(cr, CAIRO_ANTIALIAS_BEST);

    rounded_rect(cr, 0, 0, W, H, 20.0);
    cairo_clip(cr);

    /* Matching calm flat charcoal studio backdrop */
    cairo_set_source_rgba(cr, 0.067, 0.078, 0.075, 1.0);
    cairo_paint(cr);

    /* Minimal header */
    draw_text(cr, "WenQuanYi Micro Hei Bold 17", "内置 6 套主题配色", 52, 34, 340, 0.94, 0.96, 0.95, 1.0, PANGO_ALIGN_LEFT);
    draw_text(cr, "WenQuanYi Micro Hei 11", "面板内一键实时切换，或在 config.ini 中自定义任意色值",
              52, 64, 620, 0.54, 0.61, 0.58, 1.0, PANGO_ALIGN_LEFT);

    /* 3x2 gallery grid */
    double scale = 0.74; /* 648*0.74 = 479.5 x 358.2 */
    double cell_w = 480.0;
    double gap_x = 28.0;
    double start_x = (W - (cell_w * 3.0 + gap_x * 2.0)) * 0.5;
    double row_y[2] = { 102.0, 480.0 };

    for (int i = 0; i < 6; i++) {
        int r = i / 3;
        int c = i % 3;
        double x = start_x + c * (cell_w + gap_x);
        double y = row_y[r];

        cairo_surface_t *img = cairo_image_surface_create_from_png(items[i].png);
        if (cairo_surface_status(img) == CAIRO_STATUS_SUCCESS) {
            cairo_save(cr);
            cairo_translate(cr, x, y);
            cairo_scale(cr, scale, scale);
            cairo_set_source_surface(cr, img, 0, 0);
            cairo_pattern_set_filter(cairo_get_source(cr), CAIRO_FILTER_BEST);
            cairo_paint(cr);
            cairo_restore(cr);
        } else {
            fprintf(stderr, "Failed to load %s\n", items[i].png);
        }
        cairo_surface_destroy(img);

        /* Clean caption line directly below each window */
        double cy = y + 354.0;
        cairo_set_source_rgba(cr, items[i].ar, items[i].ag, items[i].ab, 1.0);
        cairo_arc(cr, x + 20.0, cy + 9.0, 4.5, 0, 2 * M_PI);
        cairo_fill(cr);

        draw_text(cr, "WenQuanYi Micro Hei Bold 11.5", items[i].zh,
                  x + 32.0, cy, 120, 0.90, 0.93, 0.92, 1.0, PANGO_ALIGN_LEFT);
        draw_text(cr, "Liberation Sans 10", items[i].id,
                  x + 110.0, cy + 2.0, 340, 0.50, 0.56, 0.54, 1.0, PANGO_ALIGN_RIGHT);
    }

    cairo_reset_clip(cr);
    rounded_rect(cr, 0.5, 0.5, W - 1.0, H - 1.0, 19.5);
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
