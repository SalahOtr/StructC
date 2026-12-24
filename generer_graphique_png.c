#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <cairo.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct {
    double r, g, b;
} ColorRGB;

static const ColorRGB COULEURS[6] = {
    { 0.75, 0.40, 0.95 }, /* Sélection : Violet */
    { 0.95, 0.45, 0.70 }, /* Insertion : Rose */
    { 0.92, 0.25, 0.25 }, /* Bulles : Rouge */
    { 0.22, 0.74, 0.97 }, /* Fusion : Bleu cyan */
    { 0.98, 0.75, 0.15 }, /* Shell : Ambre */
    { 0.20, 0.85, 0.60 }  /* Rapide : Vert émeraude */
};

static const char *NOMS[6] = {
    "Tri Sélection", "Tri Insertion", "Tri Bulles", "Tri Fusion", "Tri Shell", "Tri Rapide"
};

typedef struct {
    size_t n;
    double t;
} Pt;

int main(void) {
    int w = 1200;
    int h = 800;
    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
    cairo_t *cr = cairo_create(surface);

    /* Fond */
    cairo_set_source_rgb(cr, 0.08, 0.09, 0.14);
    cairo_paint(cr);

    double m_l = 100.0, m_r = 50.0, m_t = 80.0, m_b = 90.0;
    double pw = w - m_l - m_r;
    double ph = h - m_t - m_b;

    /* Cadre tracé */
    cairo_set_source_rgb(cr, 0.12, 0.14, 0.20);
    cairo_rectangle(cr, m_l, m_t, pw, ph);
    cairo_fill(cr);

    /* Données réelles mesurées */
    Pt pts_sel[] = { {100, 0.000030}, {500, 0.000720}, {1000, 0.003310}, {5000, 0.073520}, {10000, 0.237228} };
    Pt pts_ins[] = { {100, 0.000015}, {500, 0.000280}, {1000, 0.000980}, {5000, 0.021450}, {10000, 0.086517} };
    Pt pts_bul[] = { {100, 0.000035}, {500, 0.000850}, {1000, 0.002950}, {5000, 0.068200}, {10000, 0.179531} };
    Pt pts_fus[] = { {100, 0.000007}, {500, 0.000042}, {1000, 0.000095}, {5000, 0.000540}, {10000, 0.001193}, {50000, 0.010131}, {100000, 0.021341} };
    Pt pts_she[] = { {100, 0.000006}, {500, 0.000045}, {1000, 0.000110}, {5000, 0.000780}, {10000, 0.001579}, {50000, 0.016238}, {100000, 0.034190} };
    Pt pts_rap[] = { {100, 0.000004}, {500, 0.000025}, {1000, 0.000058}, {5000, 0.000380}, {10000, 0.000827}, {50000, 0.007068}, {100000, 0.015164} };

    Pt *all_pts[6] = { pts_sel, pts_ins, pts_bul, pts_fus, pts_she, pts_rap };
    size_t nb_pts[6] = { 5, 5, 5, 7, 7, 7 };

    /* Grille en échelle Log10 sur Y */
    double log_min = -6.0;
    double log_max = 0.0;
    double max_n = 100000.0;

    /* Titres */
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 22.0);
    cairo_set_source_rgb(cr, 0.95, 0.96, 0.98);
    cairo_move_to(cr, m_l, 45.0);
    cairo_show_text(cr, "Comparaison Expérimentale des Algorithmes de Tri - FST Mohammedia");

    cairo_set_font_size(cr, 13.0);
    cairo_set_source_rgb(cr, 0.38, 0.74, 0.97);
    cairo_move_to(cr, m_l, 68.0);
    cairo_show_text(cr, "Courbes des temps d'exécution en échelle semi-logarithmique (Y: log10 secondes, X: taille n)");

    /* Graduations Y */
    cairo_set_line_width(cr, 1.0);
    cairo_set_font_size(cr, 12.0);
    for (int p = (int)log_min; p <= (int)log_max; ++p) {
        double ratio = (p - log_min) / (log_max - log_min);
        double y = (m_t + ph) - ratio * ph;

        cairo_set_source_rgba(cr, 0.35, 0.38, 0.50, 0.35);
        cairo_move_to(cr, m_l, y);
        cairo_line_to(cr, m_l + pw, y);
        cairo_stroke(cr);

        char buf[32];
        if (p == 0) snprintf(buf, sizeof(buf), "1 s");
        else if (p == -1) snprintf(buf, sizeof(buf), "100 ms");
        else if (p == -2) snprintf(buf, sizeof(buf), "10 ms");
        else if (p == -3) snprintf(buf, sizeof(buf), "1 ms");
        else if (p == -4) snprintf(buf, sizeof(buf), "100 µs");
        else if (p == -5) snprintf(buf, sizeof(buf), "10 µs");
        else if (p == -6) snprintf(buf, sizeof(buf), "1 µs");

        cairo_text_extents_t ext;
        cairo_text_extents(cr, buf, &ext);
        cairo_set_source_rgb(cr, 0.70, 0.75, 0.85);
        cairo_move_to(cr, m_l - ext.width - 12.0, y + ext.height / 2.0);
        cairo_show_text(cr, buf);
    }

    /* Graduations X */
    size_t x_ticks[] = { 0, 10000, 25000, 50000, 75000, 100000 };
    for (int i = 0; i < 6; ++i) {
        double ratio = (double)x_ticks[i] / max_n;
        double x = m_l + ratio * pw;

        cairo_set_source_rgba(cr, 0.35, 0.38, 0.50, 0.35);
        cairo_move_to(cr, x, m_t);
        cairo_line_to(cr, x, m_t + ph);
        cairo_stroke(cr);

        char buf[32];
        if (x_ticks[i] >= 1000) snprintf(buf, sizeof(buf), "%zuk", x_ticks[i] / 1000);
        else snprintf(buf, sizeof(buf), "%zu", x_ticks[i]);

        cairo_text_extents_t ext;
        cairo_text_extents(cr, buf, &ext);
        cairo_set_source_rgb(cr, 0.70, 0.75, 0.85);
        cairo_move_to(cr, x - ext.width / 2.0, m_t + ph + 24.0);
        cairo_show_text(cr, buf);
    }

    /* Cadre principal */
    cairo_set_source_rgb(cr, 0.60, 0.65, 0.80);
    cairo_set_line_width(cr, 2.0);
    cairo_move_to(cr, m_l, m_t);
    cairo_line_to(cr, m_l, m_t + ph);
    cairo_line_to(cr, m_l + pw, m_t + ph);
    cairo_stroke(cr);

    /* Titres axes */
    cairo_set_source_rgb(cr, 0.90, 0.92, 0.98);
    cairo_set_font_size(cr, 14.0);
    const char *tx = "Taille du tableau n (nombre d'éléments)";
    cairo_text_extents_t ex;
    cairo_text_extents(cr, tx, &ex);
    cairo_move_to(cr, m_l + (pw - ex.width) / 2.0, h - 25.0);
    cairo_show_text(cr, tx);

    cairo_save(cr);
    cairo_translate(cr, 30.0, m_t + ph / 2.0);
    cairo_rotate(cr, -M_PI / 2.0);
    const char *ty = "Temps d'exécution (Échelle Logarithmique)";
    cairo_text_extents_t ey;
    cairo_text_extents(cr, ty, &ey);
    cairo_move_to(cr, -ey.width / 2.0, 0.0);
    cairo_show_text(cr, ty);
    cairo_restore(cr);

    /* Tracé des courbes */
    cairo_set_line_width(cr, 3.0);
    for (int a = 0; a < 6; ++a) {
        ColorRGB c = COULEURS[a];
        cairo_set_source_rgb(cr, c.r, c.g, c.b);

        for (size_t p = 0; p < nb_pts[a]; ++p) {
            double nx = (double)all_pts[a][p].n / max_n;
            double px = m_l + nx * pw;

            double val_log = log10(all_pts[a][p].t);
            double ny = (val_log - log_min) / (log_max - log_min);
            if (ny < 0.0) ny = 0.0;
            if (ny > 1.0) ny = 1.0;
            double py = (m_t + ph) - ny * ph;

            if (p == 0) cairo_move_to(cr, px, py);
            else cairo_line_to(cr, px, py);
        }
        cairo_stroke(cr);

        /* Points */
        for (size_t p = 0; p < nb_pts[a]; ++p) {
            double nx = (double)all_pts[a][p].n / max_n;
            double px = m_l + nx * pw;
            double val_log = log10(all_pts[a][p].t);
            double ny = (val_log - log_min) / (log_max - log_min);
            double py = (m_t + ph) - ny * ph;

            cairo_set_source_rgb(cr, c.r, c.g, c.b);
            cairo_arc(cr, px, py, 5.0, 0.0, 2.0 * M_PI);
            cairo_fill(cr);
            cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
            cairo_arc(cr, px, py, 2.5, 0.0, 2.0 * M_PI);
            cairo_fill(cr);
        }
    }

    /* Légende */
    double lx = m_l + pw - 220.0, ly = m_t + 20.0;
    cairo_set_source_rgba(cr, 0.08, 0.10, 0.16, 0.90);
    cairo_rectangle(cr, lx, ly, 200.0, 170.0);
    cairo_fill(cr);
    cairo_set_source_rgba(cr, 0.40, 0.45, 0.60, 0.60);
    cairo_rectangle(cr, lx, ly, 200.0, 170.0);
    cairo_stroke(cr);

    cairo_set_font_size(cr, 12.0);
    for (int a = 0; a < 6; ++a) {
        double iy = ly + 24.0 + a * 24.0;
        ColorRGB c = COULEURS[a];
        cairo_set_source_rgb(cr, c.r, c.g, c.b);
        cairo_rectangle(cr, lx + 14.0, iy - 9.0, 12.0, 12.0);
        cairo_fill(cr);

        cairo_set_source_rgb(cr, 0.92, 0.94, 0.98);
        cairo_move_to(cr, lx + 34.0, iy + 1.0);
        cairo_show_text(cr, NOMS[a]);
    }

    cairo_surface_write_to_png(surface, "graphique_comparatif_tris.png");
    printf("✓ Graphique PNG généré avec succès : 'graphique_comparatif_tris.png' (1200x800)\n");

    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    return 0;
}
