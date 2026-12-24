#include "gui_visualisation.h"
#include "donnees.h"
#include "export.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* Widgets */
static GtkWidget *drawing_area = NULL;
static GtkWidget *chk_vis_algos[6];
static GtkWidget *chk_log_scale = NULL;
static GtkWidget *lbl_vis_status = NULL;

/* Couleurs des 6 algorithmes (format RGB normalisé 0.0 - 1.0) */
typedef struct {
    double r, g, b;
} ColorRGB;

static const ColorRGB COULEURS_ALGOS[6] = {
    { 0.75, 0.40, 0.95 }, /* Tri Sélection : Violet */
    { 0.95, 0.45, 0.70 }, /* Tri Insertion : Rose vif */
    { 0.92, 0.25, 0.25 }, /* Tri à Bulles : Rouge */
    { 0.22, 0.74, 0.97 }, /* Tri Fusion : Bleu cyan */
    { 0.98, 0.75, 0.15 }, /* Tri Shell : Ambre doré */
    { 0.20, 0.85, 0.60 }  /* Tri Rapide : Vert émeraude */
};

static const char *NOMS_ALGOS[6] = {
    "Tri Sélection", "Tri Insertion", "Tri Bulles", "Tri Fusion", "Tri Shell", "Tri Rapide"
};

typedef struct {
    size_t n;
    double temps;
} PointMesure;

static int cmp_point(const void *a, const void *b) {
    const PointMesure *pa = (const PointMesure *)a;
    const PointMesure *pb = (const PointMesure *)b;
    return (pa->n > pb->n) - (pa->n < pb->n);
}

/* Fonction de rendu graphique Cairo universelle (partagée entre écran et export image PNG) */
static void dessiner_graphique_cairo(cairo_t *cr, int width, int height, int log_scale, const int visible_algos[6]) {
    /* Fond sombre élégant */
    cairo_set_source_rgb(cr, 0.11, 0.12, 0.18);
    cairo_paint(cr);

    /* Marges */
    double m_left = 90.0;
    double m_right = 40.0;
    double m_top = 60.0;
    double m_bottom = 70.0;

    double plot_w = width - m_left - m_right;
    double plot_h = height - m_top - m_bottom;

    if (plot_w <= 50.0 || plot_h <= 50.0) return;

    /* Cadre de la zone de tracé */
    cairo_set_source_rgb(cr, 0.15, 0.16, 0.24);
    cairo_rectangle(cr, m_left, m_top, plot_w, plot_h);
    cairo_fill(cr);

    /* Récupération des résultats */
    size_t nb_res = 0;
    const ResultatMesure *res = donnees_get_resultats(&nb_res);

    /* Points par algorithme */
    PointMesure points[6][256];
    size_t nb_pts[6] = {0};

    size_t max_n = 1000;
    double max_t = 0.001;
    double min_t = 1e-6;

    if (res && nb_res > 0) {
        for (size_t i = 0; i < nb_res; ++i) {
            AlgoType a = res[i].algo;
            if (a < 6 && nb_pts[a] < 256) {
                points[a][nb_pts[a]].n = res[i].n;
                points[a][nb_pts[a]].temps = res[i].temps_sec;
                nb_pts[a]++;

                if (res[i].n > max_n) max_n = res[i].n;
                if (res[i].temps_sec > max_t) max_t = res[i].temps_sec;
            }
        }

        /* Trier les points par taille croissante pour chaque algo */
        for (int a = 0; a < 6; ++a) {
            if (nb_pts[a] > 1) {
                qsort(points[a], nb_pts[a], sizeof(PointMesure), cmp_point);
            }
        }
    }

    /* Titre principal du graphique */
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 16.0);
    cairo_set_source_rgb(cr, 0.95, 0.95, 0.98);
    cairo_move_to(cr, m_left + 10.0, 35.0);
    cairo_show_text(cr, "Temps d'Exécution en fonction de la Taille du Tableau (n)");

    /* Grille et graduations */
    cairo_set_line_width(cr, 1.0);
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 11.0);

    /* Axe horizontal X : 5 subdivisions */
    int nb_div_x = 5;
    for (int i = 0; i <= nb_div_x; ++i) {
        double ratio = (double)i / (double)nb_div_x;
        double x = m_left + ratio * plot_w;
        size_t val_n = (size_t)(ratio * (double)max_n);

        /* Ligne de grille */
        cairo_set_source_rgba(cr, 0.35, 0.38, 0.50, 0.35);
        cairo_move_to(cr, x, m_top);
        cairo_line_to(cr, x, m_top + plot_h);
        cairo_stroke(cr);

        /* Graduation texte */
        char buf[32];
        if (val_n >= 1000000) {
            snprintf(buf, sizeof(buf), "%zuM", val_n / 1000000);
        } else if (val_n >= 1000) {
            snprintf(buf, sizeof(buf), "%zuk", val_n / 1000);
        } else {
            snprintf(buf, sizeof(buf), "%zu", val_n);
        }

        cairo_text_extents_t ext;
        cairo_text_extents(cr, buf, &ext);
        cairo_set_source_rgb(cr, 0.70, 0.73, 0.85);
        cairo_move_to(cr, x - ext.width / 2.0, m_top + plot_h + 18.0);
        cairo_show_text(cr, buf);
    }

    /* Axe vertical Y */
    int nb_div_y = 5;
    double log_min = -6.0; /* 10^-6 = 1 µs */
    double log_max = (max_t > 0.0) ? ceil(log10(max_t)) : 0.0;
    if (log_max <= log_min) log_max = log_min + 4.0;

    for (int i = 0; i <= nb_div_y; ++i) {
        double ratio = (double)i / (double)nb_div_y;
        double y = (m_top + plot_h) - ratio * plot_h;

        /* Ligne de grille */
        cairo_set_source_rgba(cr, 0.35, 0.38, 0.50, 0.35);
        cairo_move_to(cr, m_left, y);
        cairo_line_to(cr, m_left + plot_w, y);
        cairo_stroke(cr);

        /* Texte */
        char buf[32];
        if (log_scale) {
            double p = log_min + ratio * (log_max - log_min);
            snprintf(buf, sizeof(buf), "10^%.0f s", p);
        } else {
            double v = ratio * max_t;
            if (v < 0.01) {
                snprintf(buf, sizeof(buf), "%.1f ms", v * 1000.0);
            } else {
                snprintf(buf, sizeof(buf), "%.3f s", v);
            }
        }

        cairo_text_extents_t ext;
        cairo_text_extents(cr, buf, &ext);
        cairo_set_source_rgb(cr, 0.70, 0.73, 0.85);
        cairo_move_to(cr, m_left - ext.width - 10.0, y + ext.height / 2.0);
        cairo_show_text(cr, buf);
    }

    /* Lignes des axes principaux */
    cairo_set_source_rgb(cr, 0.60, 0.65, 0.80);
    cairo_set_line_width(cr, 2.0);
    cairo_move_to(cr, m_left, m_top);
    cairo_line_to(cr, m_left, m_top + plot_h);
    cairo_line_to(cr, m_left + plot_w, m_top + plot_h);
    cairo_stroke(cr);

    /* Titres des axes */
    cairo_set_source_rgb(cr, 0.85, 0.88, 0.95);
    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 12.0);

    /* Titre X */
    const char *titre_x = "Taille du tableau n (nombre d'éléments)";
    cairo_text_extents_t ext_x;
    cairo_text_extents(cr, titre_x, &ext_x);
    cairo_move_to(cr, m_left + (plot_w - ext_x.width) / 2.0, height - 15.0);
    cairo_show_text(cr, titre_x);

    /* Titre Y (orienté verticalement) */
    cairo_save(cr);
    cairo_translate(cr, 25.0, m_top + plot_h / 2.0);
    cairo_rotate(cr, -M_PI / 2.0);
    const char *titre_y = log_scale ? "Temps d'exécution (Échelle Logarithmique en secondes)"
                                    : "Temps d'exécution moyen (secondes)";
    cairo_text_extents_t ext_y;
    cairo_text_extents(cr, titre_y, &ext_y);
    cairo_move_to(cr, -ext_y.width / 2.0, 0.0);
    cairo_show_text(cr, titre_y);
    cairo_restore(cr);

    /* Si aucune donnée n'est présente */
    if (nb_res == 0) {
        cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_ITALIC, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr, 14.0);
        cairo_set_source_rgb(cr, 0.60, 0.63, 0.75);
        const char *msg = "Aucun benchmark enregistré. Lancez des tris dans l'onglet Exécution pour visualiser les courbes.";
        cairo_text_extents_t ext_msg;
        cairo_text_extents(cr, msg, &ext_msg);
        cairo_move_to(cr, m_left + (plot_w - ext_msg.width) / 2.0, m_top + plot_h / 2.0);
        cairo_show_text(cr, msg);
        return;
    }

    /* Tracé des courbes pour chaque algorithme */
    cairo_set_line_width(cr, 2.5);

    for (int a = 0; a < 6; ++a) {
        if (!visible_algos[a] || nb_pts[a] == 0) continue;

        ColorRGB col = COULEURS_ALGOS[a];
        cairo_set_source_rgb(cr, col.r, col.g, col.b);

        /* Tracé de la ligne continue */
        for (size_t p = 0; p < nb_pts[a]; ++p) {
            double norm_x = (double)points[a][p].n / (double)max_n;
            double px = m_left + norm_x * plot_w;

            double norm_y;
            if (log_scale) {
                double val_log = log10((points[a][p].temps > min_t) ? points[a][p].temps : min_t);
                norm_y = (val_log - log_min) / (log_max - log_min);
                if (norm_y < 0.0) norm_y = 0.0;
                if (norm_y > 1.0) norm_y = 1.0;
            } else {
                norm_y = points[a][p].temps / max_t;
                if (norm_y > 1.0) norm_y = 1.0;
            }
            double py = (m_top + plot_h) - norm_y * plot_h;

            if (p == 0) {
                cairo_move_to(cr, px, py);
            } else {
                cairo_line_to(cr, px, py);
            }
        }
        cairo_stroke(cr);

        /* Tracé des points de mesure (cercles pleins) */
        for (size_t p = 0; p < nb_pts[a]; ++p) {
            double norm_x = (double)points[a][p].n / (double)max_n;
            double px = m_left + norm_x * plot_w;

            double norm_y;
            if (log_scale) {
                double val_log = log10((points[a][p].temps > min_t) ? points[a][p].temps : min_t);
                norm_y = (val_log - log_min) / (log_max - log_min);
                if (norm_y < 0.0) norm_y = 0.0;
                if (norm_y > 1.0) norm_y = 1.0;
            } else {
                norm_y = points[a][p].temps / max_t;
                if (norm_y > 1.0) norm_y = 1.0;
            }
            double py = (m_top + plot_h) - norm_y * plot_h;

            cairo_set_source_rgb(cr, col.r, col.g, col.b);
            cairo_arc(cr, px, py, 4.5, 0.0, 2.0 * M_PI);
            cairo_fill(cr);

            cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
            cairo_arc(cr, px, py, 2.0, 0.0, 2.0 * M_PI);
            cairo_fill(cr);
        }
    }

    /* Boîte de Légende interactive en haut à droite */
    double leg_x = m_left + plot_w - 180.0;
    double leg_y = m_top + 15.0;
    double leg_w = 165.0;
    double leg_h = 135.0;

    cairo_set_source_rgba(cr, 0.10, 0.11, 0.17, 0.85);
    cairo_rectangle(cr, leg_x, leg_y, leg_w, leg_h);
    cairo_fill(cr);
    cairo_set_source_rgba(cr, 0.40, 0.44, 0.58, 0.5);
    cairo_rectangle(cr, leg_x, leg_y, leg_w, leg_h);
    cairo_stroke(cr);

    cairo_select_font_face(cr, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 10.5);

    for (int a = 0; a < 6; ++a) {
        double item_y = leg_y + 18.0 + a * 19.0;
        ColorRGB col = COULEURS_ALGOS[a];

        /* Pastille couleur */
        cairo_set_source_rgb(cr, col.r, col.g, col.b);
        cairo_rectangle(cr, leg_x + 10.0, item_y - 8.0, 10.0, 10.0);
        cairo_fill(cr);

        /* Nom */
        if (visible_algos[a]) {
            cairo_set_source_rgb(cr, 0.90, 0.92, 0.96);
        } else {
            cairo_set_source_rgb(cr, 0.45, 0.48, 0.55);
        }
        cairo_move_to(cr, leg_x + 26.0, item_y);
        cairo_show_text(cr, NOMS_ALGOS[a]);
    }
}

/* Callback de tracé GTK4 */
static void on_draw_cairo(GtkDrawingArea *da, cairo_t *cr, int width, int height, gpointer user_data) {
    (void)da; (void)user_data;
    int visible[6];
    for (int i = 0; i < 6; ++i) {
        visible[i] = chk_vis_algos[i] ? gtk_check_button_get_active(GTK_CHECK_BUTTON(chk_vis_algos[i])) : 1;
    }
    int log_scale = chk_log_scale ? gtk_check_button_get_active(GTK_CHECK_BUTTON(chk_log_scale)) : 0;

    dessiner_graphique_cairo(cr, width, height, log_scale, visible);
}

void gui_visualisation_rafraichir(void) {
    if (drawing_area) {
        gtk_widget_queue_draw(drawing_area);
    }
}

static void on_option_changed(GtkCheckButton *chk, gpointer user_data) {
    (void)chk; (void)user_data;
    gui_visualisation_rafraichir();
}

static void on_btn_export_png_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn; (void)user_data;

    int visible[6];
    for (int i = 0; i < 6; ++i) {
        visible[i] = chk_vis_algos[i] ? gtk_check_button_get_active(GTK_CHECK_BUTTON(chk_vis_algos[i])) : 1;
    }
    int log_scale = chk_log_scale ? gtk_check_button_get_active(GTK_CHECK_BUTTON(chk_log_scale)) : 0;

    /* Export en haute résolution 1200x800 */
    int img_w = 1200;
    int img_h = 800;
    cairo_surface_t *surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, img_w, img_h);
    cairo_t *cr = cairo_create(surface);

    dessiner_graphique_cairo(cr, img_w, img_h, log_scale, visible);

    const char *png_path = "graphique_comparatif_tris.png";
    int ok = export_cairo_png(surface, png_path);

    cairo_destroy(cr);
    cairo_surface_destroy(surface);

    if (ok) {
        char msg[256];
        snprintf(msg, sizeof(msg), "✓ Image exportée avec succès sous '%s' (Résolution: 1200x800) !", png_path);
        gtk_widget_remove_css_class(lbl_vis_status, "msg-error");
        gtk_widget_add_css_class(lbl_vis_status, "msg-success");
        gtk_label_set_text(GTK_LABEL(lbl_vis_status), msg);
    } else {
        gtk_widget_remove_css_class(lbl_vis_status, "msg-success");
        gtk_widget_add_css_class(lbl_vis_status, "msg-error");
        gtk_label_set_text(GTK_LABEL(lbl_vis_status), "❌ Erreur lors de l'exportation de l'image PNG.");
    }
}

static void on_btn_export_csv_from_vis_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn; (void)user_data;
    const char *csv_file = "resultats_tri_benchmarks.csv";
    int ok = export_resultats_csv(csv_file);

    if (ok) {
        char msg[256];
        snprintf(msg, sizeof(msg), "✓ Données exportées en CSV dans '%s' !", csv_file);
        gtk_widget_remove_css_class(lbl_vis_status, "msg-error");
        gtk_widget_add_css_class(lbl_vis_status, "msg-success");
        gtk_label_set_text(GTK_LABEL(lbl_vis_status), msg);
    } else {
        gtk_widget_remove_css_class(lbl_vis_status, "msg-success");
        gtk_widget_add_css_class(lbl_vis_status, "msg-error");
        gtk_label_set_text(GTK_LABEL(lbl_vis_status), "❌ Aucune mesure disponible à exporter.");
    }
}

GtkWidget* gui_visualisation_creer_vue(void) {
    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_set_margin_start(vbox, 32);
    gtk_widget_set_margin_end(vbox, 32);
    gtk_widget_set_margin_top(vbox, 20);
    gtk_widget_set_margin_bottom(vbox, 32);

    /* En-tête */
    GtkWidget *lbl_sec = gtk_label_new("Visualisation Graphique Expérimentale (Cairo)");
    gtk_widget_add_css_class(lbl_sec, "section-title");
    gtk_widget_set_halign(lbl_sec, GTK_ALIGN_START);

    GtkWidget *lbl_desc = gtk_label_new("Courbes des temps d'exécution en fonction de la taille n. Vous pouvez activer l'échelle logarithmique pour mieux comparer O(n²) et O(n log n).");
    gtk_widget_add_css_class(lbl_desc, "section-desc");
    gtk_widget_set_halign(lbl_desc, GTK_ALIGN_START);

    gtk_box_append(GTK_BOX(vbox), lbl_sec);
    gtk_box_append(GTK_BOX(vbox), lbl_desc);

    /* Barre d'options de visualisation */
    GtkWidget *card_opts = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_widget_add_css_class(card_opts, "content-card");

    GtkWidget *lbl_flt = gtk_label_new("Afficher :");
    gtk_widget_add_css_class(lbl_flt, "card-header-title");
    gtk_box_append(GTK_BOX(card_opts), lbl_flt);

    for (int i = 0; i < 6; ++i) {
        chk_vis_algos[i] = gtk_check_button_new_with_label(NOMS_ALGOS[i]);
        gtk_check_button_set_active(GTK_CHECK_BUTTON(chk_vis_algos[i]), TRUE);
        g_signal_connect(chk_vis_algos[i], "toggled", G_CALLBACK(on_option_changed), NULL);
        gtk_box_append(GTK_BOX(card_opts), chk_vis_algos[i]);
    }

    /* Séparateur */
    GtkWidget *sep = gtk_separator_new(GTK_ORIENTATION_VERTICAL);
    gtk_box_append(GTK_BOX(card_opts), sep);

    /* Échelle logarithmique */
    chk_log_scale = gtk_check_button_new_with_label("📈 Échelle Logarithmique (log10)");
    g_signal_connect(chk_log_scale, "toggled", G_CALLBACK(on_option_changed), NULL);
    gtk_box_append(GTK_BOX(card_opts), chk_log_scale);

    gtk_box_append(GTK_BOX(vbox), card_opts);

    /* Zone de dessin Cairo */
    GtkWidget *card_drawing = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_add_css_class(card_drawing, "content-card");

    drawing_area = gtk_drawing_area_new();
    gtk_widget_set_size_request(drawing_area, -1, 460);
    gtk_widget_set_hexpand(drawing_area, TRUE);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(drawing_area), on_draw_cairo, NULL, NULL);
    gtk_box_append(GTK_BOX(card_drawing), drawing_area);

    gtk_box_append(GTK_BOX(vbox), card_drawing);

    /* Barre d'export */
    GtkWidget *box_export = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *btn_png = gtk_button_new_with_label("🖼️ Exporter le graphique en PNG");
    gtk_widget_add_css_class(btn_png, "btn-primary");
    g_signal_connect(btn_png, "clicked", G_CALLBACK(on_btn_export_png_clicked), NULL);

    GtkWidget *btn_csv = gtk_button_new_with_label("💾 Exporter les mesures en CSV");
    gtk_widget_add_css_class(btn_csv, "btn-secondary");
    g_signal_connect(btn_csv, "clicked", G_CALLBACK(on_btn_export_csv_from_vis_clicked), NULL);

    gtk_box_append(GTK_BOX(box_export), btn_png);
    gtk_box_append(GTK_BOX(box_export), btn_csv);
    gtk_box_append(GTK_BOX(vbox), box_export);

    /* Statut d'export */
    lbl_vis_status = gtk_label_new("");
    gtk_widget_add_css_class(lbl_vis_status, "msg-banner");
    gtk_widget_set_halign(lbl_vis_status, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(vbox), lbl_vis_status);

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), vbox);
    return scrolled;
}
