/*
 * gui_trilab.c — Interface StructC Centralisée (GTK4 + Cairo)
 *
 * Fonctionnalités complètes :
 * - Mode Clair Apple & Mode Sombre Dark Appearance
 * - Bouton d'exécution à haut contraste (Blanc sur Bleu Royal)
 * - Boutons de contrôle : Stopper (Pause/Reprise) & Réinitialiser (Annuler)
 * - Chronomètre dynamique en temps réel haute précision (sans blocage)
 * - Liste / Tableau d'historique complet des résultats des tris
 * - Exportations automatiques dans le sous-dossier 'export/'
 * - Localisation dynamique intégrale (Français, English, العربية)
 * - Dialogue d'aide complet et détaillé
 */

#include "gui_trilab.h"
#include "donnees.h"
#include "tris.h"
#include "export.h"
#include "i18n.h"
#include "validation.h"

#include <gtk/gtk.h>
#include <cairo.h>
#include <pango/pangocairo.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <glib.h>
#include <pthread.h>
#include <stdatomic.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <mmsystem.h>
#endif

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ══════════════════════════════════════════════════════════════════════
   MODES DE VISUALISATION (GRAPHIQUE BENCHMARK vs HISTOGRAMME SONORE)
   ══════════════════════════════════════════════════════════════════════ */
typedef enum {
    VIEW_MODE_GRAPH = 0,
    VIEW_MODE_HISTOGRAM = 1
} ViewMode;

static ViewMode current_view_mode = VIEW_MODE_HISTOGRAM; /* Actif par défaut */
static int sound_enabled = 1;

static GtkWidget *btn_mode_graph = NULL;
static GtkWidget *btn_mode_histo = NULL;
static GtkWidget *btn_sound_toggle = NULL;
static GtkWidget *dd_sound_timbre = NULL;
static GtkWidget *dd_anim_speed = NULL;
static GtkWidget *chk_theoretical = NULL;

static int current_anim_speed_level = 1; /* 0=1x, 1=2x, 2=5x, 3=10x */
static int current_sound_timbre_idx = 0; /* 0=Marimba, 1=Synth, 2=Cloches, 3=Piano */

#ifdef _WIN32
static HMIDIOUT h_midi_device = NULL;
static int midi_initialized = 0;
#endif
static const int MIDI_PATCHES[4] = { 12, 80, 14, 0 };

static double *histo_data = NULL;
static double *histo_data_initial = NULL;
static size_t histo_n = 0;
static int histo_current_algo = 0;
static int histo_compare_i = -1;
static int histo_compare_j = -1;
static int histo_swap_i = -1;
static int histo_sweep_idx = -1;

/* ══════════════════════════════════════════════════════════════════════
   CONSTANTES & CONFIGURATIONS
   ══════════════════════════════════════════════════════════════════════ */

static const size_t TAILLES_PRESETS[] = {
    30, 60, 100, 1000, 5000, 10000, 50000, 100000, 500000, 1000000, 10000000, 100000000
};
#define NB_TAILLES_PRESETS (sizeof(TAILLES_PRESETS) / sizeof(TAILLES_PRESETS[0]))
static const char *TAILLES_LABELS[] = {
    "30 (Visuel)", "60 (Visuel)", "100", "1 000", "5 000", "10 000",
    "50 000", "100 000", "500 000", "1 000 000", "10 000 000", "100 000 000",
    "Personnalisé", NULL
};

/* Palette Okabe-Ito (accessible daltonisme) */
static const char *ALGO_HEX_COLORS[6] = {
    "#0072B2", /* Sélection : Bleu Okabe-Ito */
    "#E69F00", /* Insertion : Orange Okabe-Ito */
    "#CC79A7", /* Bulles    : Rose/Violet Okabe-Ito */
    "#009E73", /* Fusion    : Vert bleuté Okabe-Ito */
    "#56B4E9", /* Shell     : Bleu ciel Okabe-Ito */
    "#D55E00"  /* Rapide    : Vermillon Okabe-Ito */
};

typedef void (*SortRoutine)(void *base, size_t n, size_t elem_size, CompareFunc cmp);
typedef void (*SortStatsRoutine)(void *base, size_t n, size_t elem_size, CompareFunc cmp, SortStats *stats);

typedef struct {
    AlgoType type;
    StringId str_id;
    StringId comp_id;
    SortRoutine fn;
    SortStatsRoutine fn_stats;
    double r, g, b; /* Couleurs Okabe-Ito */
    int is_n2;
} AlgoInfo;

static const AlgoInfo ALGOS[6] = {
    { ALGO_SELECTION, STR_ALGO_SELECTION, STR_COMPLEXITY_N2,    tri_selection, tri_selection_stats, 0.00, 0.45, 0.70, 1 },
    { ALGO_INSERTION, STR_ALGO_INSERTION, STR_COMPLEXITY_N2,    tri_insertion, tri_insertion_stats, 0.90, 0.62, 0.00, 1 },
    { ALGO_BULLES,    STR_ALGO_BULLES,    STR_COMPLEXITY_N2,    tri_bulles,    tri_bulles_stats,    0.80, 0.47, 0.65, 1 },
    { ALGO_FUSION,    STR_ALGO_FUSION,    STR_COMPLEXITY_NLOGN, tri_fusion,    tri_fusion_stats,    0.00, 0.62, 0.45, 0 },
    { ALGO_SHELL,     STR_ALGO_SHELL,     STR_COMPLEXITY_NSHELL,tri_shell,     tri_shell_stats,     0.34, 0.71, 0.91, 0 },
    { ALGO_RAPIDE,    STR_ALGO_RAPIDE,    STR_COMPLEXITY_NLOGN, tri_rapide,    tri_rapide_stats,    0.84, 0.37, 0.00, 0 }
};

/* ══════════════════════════════════════════════════════════════════════
   WIDGETS GLOBAUX POUR MISE À JOUR MULTILINGUE ET CONTRÔLE
   ══════════════════════════════════════════════════════════════════════ */

static GtkWidget *root_main_box = NULL;
static int current_theme_dark = 0;

/* Volet Gauche */
static GtkWidget *lbl_sec1 = NULL;
static GtkWidget *lbl_type_t = NULL;
static GtkWidget *dd_type_val = NULL;
static GtkWidget *lbl_size_t = NULL;
static GtkWidget *dd_nb_val = NULL;
static GtkWidget *entry_custom_n = NULL;
static GtkWidget *lbl_order_t = NULL;
static GtkWidget *dd_ordre = NULL;
static GtkWidget *btn_generer = NULL;
static GtkWidget *lbl_manual_t = NULL;
static GtkWidget *entry_manual_vals = NULL;
static GtkWidget *btn_manual_apply = NULL;
static GtkWidget *lbl_gen_status = NULL;
static gboolean suppress_size_sync = FALSE;

static GtkWidget *lbl_sec2 = NULL;
static GtkWidget *card_sort_box = NULL;
static GtkWidget *chk_algos[6];
static GtkWidget *lbl_algo_names[6];
static GtkWidget *btn_algo_solos[6];
static GtkWidget *lbl_rep_t = NULL;
static GtkWidget *spin_rep = NULL;
static GtkWidget *btn_lancer_all = NULL;
static GtkWidget *btn_stop = NULL;
static GtkWidget *btn_cancel = NULL;
static GtkWidget *prog_bar = NULL;
static GtkWidget *lbl_timer_box = NULL;
static GtkWidget *lbl_lancer_status = NULL;

static const char *tp_opts_fr[] = { "Entier (int)", "Flottant (float)", "Caractère (char)", "Double (double)", NULL };
static const char *tp_opts_en[] = { "Integer (int)", "Float (float)", "Character (char)", "Double (double)", NULL };
static const char *tp_opts_ar[] = { "عدد صحيح (int)", "عدد عشري (float)", "محرف (char)", "دقة مضاعفة (double)", NULL };

static const char *ord_opts_fr[] = { "Aléatoire", "Trié croissant", "Inversé (décroissant)", NULL };
static const char *ord_opts_en[] = { "Random", "Sorted Ascending", "Reversed (Descending)", NULL };
static const char *ord_opts_ar[] = { "عشوائي", "مرتب تصاعدياً", "معكوس تنازلياً", NULL };

static const char* get_localized_type_name(DataType type) {
    LangId l = i18n_get_lang();
    if (l == LANG_AR) {
        switch (type) {
            case TYPE_INT:    return "عدد صحيح (int)";
            case TYPE_FLOAT:  return "عدد عشري (float)";
            case TYPE_CHAR:   return "محرف (char)";
            case TYPE_DOUBLE: return "دقة مضاعفة (double)";
            default:          return "غير محدد";
        }
    } else if (l == LANG_EN) {
        switch (type) {
            case TYPE_INT:    return "Integer (int)";
            case TYPE_FLOAT:  return "Float (float)";
            case TYPE_CHAR:   return "Character (char)";
            case TYPE_DOUBLE: return "Double (double)";
            default:          return "Unknown";
        }
    } else {
        switch (type) {
            case TYPE_INT:    return "Entier (int)";
            case TYPE_FLOAT:  return "Flottant (float)";
            case TYPE_CHAR:   return "Caractère (char)";
            case TYPE_DOUBLE: return "Double (double)";
            default:          return "Inconnu";
        }
    }
}

static const char* get_localized_order_name(OrdreType ordre) {
    if (ordre == ORDRE_ALEATOIRE) return t(STR_ORDER_RANDOM);
    if (ordre == ORDRE_TRIE)      return t(STR_ORDER_SORTED);
    return t(STR_ORDER_REVERSED);
}

/* Volet Central */
static GtkWidget *lbl_sec3 = NULL;
static GtkWidget *lbl_echelle_t = NULL;
static GtkWidget *dd_echelle = NULL;
static GtkWidget *btn_export_csv = NULL;
static GtkWidget *btn_export_png = NULL;
static GtkWidget *drawing_area = NULL;
static GtkWidget *box_time_pills = NULL;
static GtkWidget *box_results_list = NULL;
static GtkWidget *th_algo_lbl = NULL;
static GtkWidget *th_n_lbl = NULL;
static GtkWidget *th_ord_lbl = NULL;
static GtkWidget *th_time_lbl = NULL;
static GtkWidget *th_ratio_lbl = NULL;
static GtkWidget *th_comps_lbl = NULL;
static GtkWidget *th_assigns_lbl = NULL;
static GtkWidget *th_stat_lbl = NULL;
static GtkWidget *lbl_hint = NULL;

/* Volet Droit */
static GtkWidget *lbl_sec4 = NULL;
static GtkWidget *lbl_explore_subtitle = NULL;
static GtkWidget *lbl_tree_card = NULL;
static GtkWidget *lbl_start_idx_t = NULL;
static GtkWidget *entry_index = NULL;
static GtkWidget *btn_go = NULL;
static GtkWidget *chk_show_sorted = NULL;
static GtkWidget *l_col_i = NULL;
static GtkWidget *l_col_v = NULL;
static GtkWidget *box_explorer_rows = NULL;
static GtkWidget *btn_nav_first = NULL;
static GtkWidget *btn_nav_p10k = NULL;
static GtkWidget *btn_nav_p100 = NULL;
static GtkWidget *btn_nav_n100 = NULL;
static GtkWidget *btn_nav_n10k = NULL;
static GtkWidget *btn_nav_last = NULL;
static GtkWidget *lbl_explorer_info = NULL;

/* Données graphiques & chrono */
typedef struct { size_t n; double t; } Pt;
static Pt graph_pts[6][512];
static size_t graph_nb_pts[6];

static size_t explorer_start = 0;
static void  *explorer_sorted_data = NULL;
static int    explorer_sorted_valid = 0;

/* Contrôle d'exécution (atomique + pthread + mutex) */
static atomic_int  is_sorting_active = 0;
static atomic_bool is_sorting_cancelled = false;
static atomic_bool is_sorting_paused = false;
static atomic_bool app_closing = false;
static pthread_t   worker_thread;
static int         worker_thread_started = 0;

static pthread_mutex_t histo_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t graph_mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_mutex_t midi_mutex  = PTHREAD_MUTEX_INITIALIZER;

static gint64   paused_elapsed = 0;
static double   anim_angle = 0.0;
static guint    anim_timer_id = 0;
static gint64   sort_start_time = 0;
static double   dernieres_durees[6] = { -1, -1, -1, -1, -1, -1 };

/* Prototypes */
static void rebuild_explorer_rows(void);
static void actualiser_badges_horizontaux(void);
static void actualiser_liste_resultats(void);

static void format_u64_thousands(uint64_t val, char *buf, size_t sz) {
    char raw[32];
    snprintf(raw, sizeof(raw), "%llu", (unsigned long long)val);
    size_t len = strlen(raw);
    size_t out_i = 0;
    for (size_t i = 0; i < len && out_i + 2 < sz; ++i) {
        if (i > 0 && ((len - i) % 3) == 0) {
            buf[out_i++] = ' ';
        }
        buf[out_i++] = raw[i];
    }
    buf[out_i] = '\0';
}

static void set_btn_symbolic_icon_text(GtkWidget *btn, const char *icon_name, const char *fallback_prefix, const char *text) {
    if (!btn) return;
    GdkDisplay *disp = gdk_display_get_default();
    GtkIconTheme *theme = disp ? gtk_icon_theme_get_for_display(disp) : NULL;
    gboolean has_icon = (theme && icon_name && gtk_icon_theme_has_icon(theme, icon_name));

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 5);
    gtk_widget_set_valign(box, GTK_ALIGN_CENTER);
    gtk_widget_set_halign(box, GTK_ALIGN_CENTER);

    if (has_icon) {
        GtkWidget *img = gtk_image_new_from_icon_name(icon_name);
        gtk_image_set_pixel_size(GTK_IMAGE(img), 14);
        gtk_widget_set_valign(img, GTK_ALIGN_CENTER);
        gtk_box_append(GTK_BOX(box), img);
        GtkWidget *lbl = gtk_label_new(text);
        gtk_widget_set_valign(lbl, GTK_ALIGN_CENTER);
        gtk_box_append(GTK_BOX(box), lbl);
    } else {
        char buf[96];
        if (fallback_prefix && fallback_prefix[0]) {
            snprintf(buf, sizeof(buf), "%s %s", fallback_prefix, text);
        } else {
            snprintf(buf, sizeof(buf), "%s", text);
        }
        GtkWidget *lbl = gtk_label_new(buf);
        gtk_widget_set_valign(lbl, GTK_ALIGN_CENTER);
        gtk_box_append(GTK_BOX(box), lbl);
    }
    gtk_button_set_child(GTK_BUTTON(btn), box);
}

static void sync_sound_toggle_button(void) {
    if (!btn_sound_toggle) return;
    if (sound_enabled) {
        set_btn_symbolic_icon_text(btn_sound_toggle, "audio-volume-high-symbolic", "[ON]", t(STR_SOUND_ON));
        gtk_widget_remove_css_class(btn_sound_toggle, "sound-muted");
        gtk_widget_add_css_class(btn_sound_toggle, "sound-active");
    } else {
        set_btn_symbolic_icon_text(btn_sound_toggle, "audio-volume-muted-symbolic", "[OFF]", t(STR_SOUND_OFF));
        gtk_widget_remove_css_class(btn_sound_toggle, "sound-active");
        gtk_widget_add_css_class(btn_sound_toggle, "sound-muted");
    }
}

static void sync_size_controls(size_t n) {
    suppress_size_sync = TRUE;
    int matched = -1;
    for (size_t i = 0; i < NB_TAILLES_PRESETS; ++i) {
        if (TAILLES_PRESETS[i] == n) {
            matched = (int)i;
            break;
        }
    }
    if (matched >= 0) {
        if (dd_nb_val) gtk_drop_down_set_selected(GTK_DROP_DOWN(dd_nb_val), (guint)matched);
        if (entry_custom_n) gtk_editable_set_text(GTK_EDITABLE(entry_custom_n), "");
    } else {
        if (dd_nb_val) gtk_drop_down_set_selected(GTK_DROP_DOWN(dd_nb_val), (guint)NB_TAILLES_PRESETS);
        if (entry_custom_n) {
            char buf[32];
            snprintf(buf, sizeof(buf), "%zu", n);
            gtk_editable_set_text(GTK_EDITABLE(entry_custom_n), buf);
        }
    }
    suppress_size_sync = FALSE;
}

/* ══════════════════════════════════════════════════════════════════════
   GESTION DU THÈME SOMBRE / CLAIR
   ══════════════════════════════════════════════════════════════════════ */

void gui_trilab_toggle_theme(void) {
    current_theme_dark = !current_theme_dark;
    if (root_main_box) {
        if (current_theme_dark) {
            gtk_widget_add_css_class(root_main_box, "theme-dark");
        } else {
            gtk_widget_remove_css_class(root_main_box, "theme-dark");
        }
    }
    gui_trilab_rafraichir_graphique();
}

int gui_trilab_get_theme(void) {
    return current_theme_dark;
}

/* ══════════════════════════════════════════════════════════════════════
   TRACÉ DU GRAPHIQUE CAIRO
   ══════════════════════════════════════════════════════════════════════ */

static void graph_ajouter_point(AlgoType a, size_t n, double t) {
    pthread_mutex_lock(&graph_mutex);
    if (a < 6 && graph_nb_pts[a] < 512) {
        graph_pts[a][graph_nb_pts[a]].n = n;
        graph_pts[a][graph_nb_pts[a]].t = t;
        graph_nb_pts[a]++;
    }
    pthread_mutex_unlock(&graph_mutex);
}

static int cmp_pt_n(const void *a, const void *b) {
    return (int)((long long)((Pt*)a)->n - (long long)((Pt*)b)->n);
}

static void draw_algo_marker(cairo_t *cr, int algo, double x, double y, double sz, int dark) {
    cairo_save(cr);
    cairo_set_source_rgb(cr, ALGOS[algo].r, ALGOS[algo].g, ALGOS[algo].b);
    cairo_set_line_width(cr, 1.8);

    switch (algo) {
        case 0: /* Cercle */
            cairo_arc(cr, x, y, sz, 0.0, 2.0 * M_PI);
            cairo_fill_preserve(cr);
            break;
        case 1: /* Carré */
            cairo_rectangle(cr, x - sz * 0.85, y - sz * 0.85, sz * 1.7, sz * 1.7);
            cairo_fill_preserve(cr);
            break;
        case 2: /* Losange */
            cairo_move_to(cr, x, y - sz * 1.15);
            cairo_line_to(cr, x + sz * 1.15, y);
            cairo_line_to(cr, x, y + sz * 1.15);
            cairo_line_to(cr, x - sz * 1.15, y);
            cairo_close_path(cr);
            cairo_fill_preserve(cr);
            break;
        case 3: /* Triangle haut */
            cairo_move_to(cr, x, y - sz * 1.15);
            cairo_line_to(cr, x + sz * 1.05, y + sz * 0.85);
            cairo_line_to(cr, x - sz * 1.05, y + sz * 0.85);
            cairo_close_path(cr);
            cairo_fill_preserve(cr);
            break;
        case 4: /* Triangle bas */
            cairo_move_to(cr, x - sz * 1.05, y - sz * 0.85);
            cairo_line_to(cr, x + sz * 1.05, y - sz * 0.85);
            cairo_line_to(cr, x, y + sz * 1.15);
            cairo_close_path(cr);
            cairo_fill_preserve(cr);
            break;
        case 5: /* Croix X */
        default:
            cairo_set_line_width(cr, 2.2);
            cairo_move_to(cr, x - sz * 0.85, y - sz * 0.85);
            cairo_line_to(cr, x + sz * 0.85, y + sz * 0.85);
            cairo_move_to(cr, x + sz * 0.85, y - sz * 0.85);
            cairo_line_to(cr, x - sz * 0.85, y + sz * 0.85);
            cairo_stroke(cr);
            cairo_restore(cr);
            return;
    }

    if (dark) cairo_set_source_rgb(cr, 0.14, 0.14, 0.15);
    else      cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);
    cairo_restore(cr);
}

static void format_pow10_time_label(int p, char *buf, size_t sz) {
    if (p >= 0) {
        snprintf(buf, sz, "%.0f s", pow(10.0, p));
    } else if (p >= -3) {
        snprintf(buf, sz, "%.0f ms", pow(10.0, p + 3));
    } else {
        snprintf(buf, sz, "%.0f µs", pow(10.0, p + 6));
    }
}

static void format_n_tick_label(size_t val_n, char *buf, size_t sz) {
    if (val_n >= 1000000) {
        double m = (double)val_n / 1000000.0;
        if (fabs(m - round(m)) < 1e-6) snprintf(buf, sz, "%.0fM", m);
        else snprintf(buf, sz, "%.1fM", m);
    } else if (val_n >= 1000) {
        double k = (double)val_n / 1000.0;
        if (fabs(k - round(k)) < 1e-6) snprintf(buf, sz, "%.0fk", k);
        else snprintf(buf, sz, "%.1fk", k);
    } else {
        snprintf(buf, sz, "%zu", val_n);
    }
}

static void dessiner_graphique(cairo_t *cr, int W, int H) {
    int dark = current_theme_dark;

    if (dark) {
        cairo_set_source_rgb(cr, 0.14, 0.14, 0.15); /* #242426 */
    } else {
        cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);    /* #FFFFFF Blanc pur */
    }
    cairo_paint(cr);

    double m_l = 88.0, m_r = 25.0, m_t = 38.0, m_b = 64.0;
    double pw = W - m_l - m_r;
    double ph = H - m_t - m_b;
    if (pw < 40 || ph < 40) return;

    int scale_mode = dd_echelle
        ? (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(dd_echelle)) : 1;
    int log_y = (scale_mode == 1 || scale_mode == 2);
    int log_x = (scale_mode == 2);

    size_t max_n = 100;
    size_t min_n = SIZE_MAX;
    double max_t = 0.0001, min_t_nonzero = 1e-6;
    int has_data = 0;

    Pt local_pts[6][512];
    size_t local_nb_pts[6];

    pthread_mutex_lock(&graph_mutex);
    for (int a = 0; a < 6; ++a) {
        local_nb_pts[a] = graph_nb_pts[a];
        if (local_nb_pts[a] > 0) {
            has_data = 1;
            memcpy(local_pts[a], graph_pts[a], local_nb_pts[a] * sizeof(Pt));
            for (size_t p = 0; p < local_nb_pts[a]; ++p) {
                if (local_pts[a][p].n > max_n) max_n = local_pts[a][p].n;
                if (local_pts[a][p].n > 0 && local_pts[a][p].n < min_n) min_n = local_pts[a][p].n;
                if (local_pts[a][p].t > max_t) max_t = local_pts[a][p].t;
            }
        }
    }
    pthread_mutex_unlock(&graph_mutex);
    if (min_n == SIZE_MAX || min_n < 1) min_n = 10;
    if (max_n <= min_n) max_n = min_n * 10;

    double plot_max_t = (max_t > 0.0) ? max_t * 1.15 : 0.001;

    if (dark) cairo_set_source_rgb(cr, 0.96, 0.96, 0.97);
    else      cairo_set_source_rgb(cr, 0.11, 0.11, 0.12);

    PangoLayout *layout_title = pango_cairo_create_layout(cr);
    PangoFontDescription *desc_title = pango_font_description_from_string("Segoe UI, Tahoma, Arial, sans-serif Bold 11");
    pango_layout_set_font_description(layout_title, desc_title);
    pango_font_description_free(desc_title);
    pango_layout_set_auto_dir(layout_title, TRUE);
    pango_layout_set_text(layout_title, t(STR_GRAPH_TITLE), -1);
    int tw, th;
    pango_layout_get_pixel_size(layout_title, &tw, &th);
    if (i18n_get_lang() == LANG_AR) {
        cairo_move_to(cr, m_l + pw - tw, m_t - 24.0);
    } else {
        cairo_move_to(cr, m_l, m_t - 24.0);
    }
    pango_cairo_show_layout(cr, layout_title);
    g_object_unref(layout_title);

    if (dark) cairo_set_source_rgb(cr, 0.11, 0.11, 0.12);
    else      cairo_set_source_rgb(cr, 0.98, 0.98, 0.99);
    cairo_rectangle(cr, m_l, m_t, pw, ph);
    cairo_fill(cr);

    int p_y_min = -6;
    int p_y_max = (max_t > 1e-6) ? (int)ceil(log10(max_t)) : 0;
    if (p_y_max < p_y_min + 3) p_y_max = p_y_min + 3;
    double log_min = (double)p_y_min;
    double log_max = (double)p_y_max;

    int p_x_min = (int)floor(log10((double)min_n));
    int p_x_max = (int)ceil(log10((double)max_n));
    if (p_x_max <= p_x_min) p_x_max = p_x_min + 1;
    double log_xmin = (double)p_x_min;
    double log_xmax = (double)p_x_max;

    cairo_select_font_face(cr, "SF Mono", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 9.5);

    /* Axe Y (Temps) — graduations aux puissances de 10 en mode log */
    if (log_y) {
        for (int p = p_y_min; p <= p_y_max; ++p) {
            double ratio = (double)(p - p_y_min) / (double)(p_y_max - p_y_min);
            double y = (m_t + ph) - ratio * ph;

            if (dark) cairo_set_source_rgba(cr, 0.35, 0.35, 0.38, 0.5);
            else      cairo_set_source_rgba(cr, 0.90, 0.90, 0.92, 0.8);
            cairo_set_line_width(cr, 0.8);
            cairo_move_to(cr, m_l, y);
            cairo_line_to(cr, m_l + pw, y);
            cairo_stroke(cr);

            char buf[32];
            format_pow10_time_label(p, buf, sizeof(buf));
            cairo_text_extents_t ext;
            cairo_text_extents(cr, buf, &ext);
            if (dark) cairo_set_source_rgb(cr, 0.60, 0.60, 0.65);
            else      cairo_set_source_rgb(cr, 0.52, 0.52, 0.56);
            cairo_move_to(cr, m_l - ext.width - 8, y + ext.height / 2.0);
            cairo_show_text(cr, buf);
        }
    } else {
        int nb_y = 5;
        for (int i = 0; i <= nb_y; ++i) {
            double ratio = (double)i / nb_y;
            double y = (m_t + ph) - ratio * ph;

            if (dark) cairo_set_source_rgba(cr, 0.35, 0.35, 0.38, 0.5);
            else      cairo_set_source_rgba(cr, 0.90, 0.90, 0.92, 0.8);
            cairo_set_line_width(cr, 0.8);
            cairo_move_to(cr, m_l, y);
            cairo_line_to(cr, m_l + pw, y);
            cairo_stroke(cr);

            double v = ratio * plot_max_t;
            char buf[32];
            if      (v < 0.0001) snprintf(buf, sizeof(buf), "%.1f µs", v * 1e6);
            else if (v < 1.0)    snprintf(buf, sizeof(buf), "%.2f ms", v * 1000.0);
            else                 snprintf(buf, sizeof(buf), "%.2f s", v);

            cairo_text_extents_t ext;
            cairo_text_extents(cr, buf, &ext);
            if (dark) cairo_set_source_rgb(cr, 0.60, 0.60, 0.65);
            else      cairo_set_source_rgb(cr, 0.52, 0.52, 0.56);
            cairo_move_to(cr, m_l - ext.width - 8, y + ext.height / 2.0);
            cairo_show_text(cr, buf);
        }
    }

    /* Axe X (Taille N) */
    if (log_x) {
        for (int p = p_x_min; p <= p_x_max; ++p) {
            double ratio = (double)(p - p_x_min) / (double)(p_x_max - p_x_min);
            double x = m_l + ratio * pw;
            size_t val_n = (size_t)llround(pow(10.0, p));

            if (dark) cairo_set_source_rgba(cr, 0.35, 0.35, 0.38, 0.5);
            else      cairo_set_source_rgba(cr, 0.90, 0.90, 0.92, 0.8);
            cairo_set_line_width(cr, 0.8);
            cairo_move_to(cr, x, m_t);
            cairo_line_to(cr, x, m_t + ph);
            cairo_stroke(cr);

            char buf[32];
            format_n_tick_label(val_n, buf, sizeof(buf));
            cairo_text_extents_t ext;
            cairo_text_extents(cr, buf, &ext);
            if (dark) cairo_set_source_rgb(cr, 0.60, 0.60, 0.65);
            else      cairo_set_source_rgb(cr, 0.52, 0.52, 0.56);
            cairo_move_to(cr, x - ext.width / 2.0, m_t + ph + 15.0);
            cairo_show_text(cr, buf);
        }
    } else {
        int nb_x = 5;
        for (int i = 0; i <= nb_x; ++i) {
            double ratio = (double)i / nb_x;
            double x = m_l + ratio * pw;
            size_t val_n = (size_t)(ratio * (double)max_n);

            if (dark) cairo_set_source_rgba(cr, 0.35, 0.35, 0.38, 0.5);
            else      cairo_set_source_rgba(cr, 0.90, 0.90, 0.92, 0.8);
            cairo_set_line_width(cr, 0.8);
            cairo_move_to(cr, x, m_t);
            cairo_line_to(cr, x, m_t + ph);
            cairo_stroke(cr);

            char buf[32];
            format_n_tick_label(val_n, buf, sizeof(buf));
            cairo_text_extents_t ext;
            cairo_text_extents(cr, buf, &ext);
            if (dark) cairo_set_source_rgb(cr, 0.60, 0.60, 0.65);
            else      cairo_set_source_rgb(cr, 0.52, 0.52, 0.56);
            cairo_move_to(cr, x - ext.width / 2.0, m_t + ph + 15.0);
            cairo_show_text(cr, buf);
        }
    }

    if (dark) cairo_set_source_rgb(cr, 0.28, 0.28, 0.30);
    else      cairo_set_source_rgb(cr, 0.88, 0.88, 0.90);
    cairo_set_line_width(cr, 1.0);
    cairo_rectangle(cr, m_l, m_t, pw, ph);
    cairo_stroke(cr);

    /* Titres des axes X et Y */
    {
        if (dark) cairo_set_source_rgb(cr, 0.72, 0.72, 0.78);
        else      cairo_set_source_rgb(cr, 0.32, 0.32, 0.36);

        PangoLayout *lx = pango_cairo_create_layout(cr);
        PangoFontDescription *dx = pango_font_description_from_string("Segoe UI, Tahoma, Arial, sans-serif Bold 9.5");
        pango_layout_set_font_description(lx, dx);
        pango_layout_set_auto_dir(lx, TRUE);
        pango_layout_set_text(lx, t(STR_AXIS_SIZE_N), -1);
        int xtw, xth;
        pango_layout_get_pixel_size(lx, &xtw, &xth);
        cairo_move_to(cr, m_l + (pw - xtw) / 2.0, m_t + ph + 28.0);
        pango_cairo_show_layout(cr, lx);
        g_object_unref(lx);

        cairo_save(cr);
        PangoLayout *ly = pango_cairo_create_layout(cr);
        pango_layout_set_font_description(ly, dx);
        pango_layout_set_auto_dir(ly, TRUE);
        pango_layout_set_text(ly, t(STR_AXIS_TIME_S), -1);
        int ytw, yth;
        pango_layout_get_pixel_size(ly, &ytw, &yth);
        cairo_translate(cr, 16.0, m_t + (ph + ytw) / 2.0);
        cairo_rotate(cr, -M_PI / 2.0);
        cairo_move_to(cr, 0.0, 0.0);
        pango_cairo_show_layout(cr, ly);
        g_object_unref(ly);
        cairo_restore(cr);

        pango_font_description_free(dx);
    }

    /* Spinner animé Apple */
    if (atomic_load(&is_sorting_active) && !atomic_load(&is_sorting_paused)) {
        double cx = m_l + pw / 2.0;
        double cy = m_t + ph / 2.0;
        double rad = 24.0;

        cairo_set_line_width(cr, 3.2);
        cairo_set_source_rgba(cr, 0.00, 0.48, 1.00, 0.9);
        cairo_arc(cr, cx, cy, rad, anim_angle, anim_angle + 1.2 * M_PI);
        cairo_stroke(cr);

        cairo_set_source_rgb(cr, 0.00, 0.48, 1.00);
        PangoLayout *layout_busy = pango_cairo_create_layout(cr);
        PangoFontDescription *desc_busy = pango_font_description_from_string("Segoe UI, Tahoma, Arial, sans-serif Bold 11");
        pango_layout_set_font_description(layout_busy, desc_busy);
        pango_font_description_free(desc_busy);
        pango_layout_set_auto_dir(layout_busy, TRUE);
        pango_layout_set_text(layout_busy, t(STR_STATUS_SORTING), -1);
        int btw, bth;
        pango_layout_get_pixel_size(layout_busy, &btw, &bth);
        cairo_move_to(cr, cx - btw / 2.0, cy + rad + 14.0);
        pango_cairo_show_layout(cr, layout_busy);
        g_object_unref(layout_busy);
    }

    if (!has_data && !atomic_load(&is_sorting_active)) {
        if (dark) cairo_set_source_rgb(cr, 0.55, 0.55, 0.60);
        else      cairo_set_source_rgb(cr, 0.55, 0.55, 0.58);
        PangoLayout *layout_empty = pango_cairo_create_layout(cr);
        PangoFontDescription *desc_empty = pango_font_description_from_string("Segoe UI, Tahoma, Arial, sans-serif Italic 11");
        pango_layout_set_font_description(layout_empty, desc_empty);
        pango_font_description_free(desc_empty);
        pango_layout_set_auto_dir(layout_empty, TRUE);
        pango_layout_set_text(layout_empty, t(STR_GRAPH_EMPTY), -1);
        int etw, eth;
        pango_layout_get_pixel_size(layout_empty, &etw, &eth);
        cairo_move_to(cr, m_l + (pw - etw) / 2.0, m_t + (ph - eth) / 2.0);
        pango_cairo_show_layout(cr, layout_empty);
        g_object_unref(layout_empty);
        return;
    }

    cairo_save(cr);
    cairo_rectangle(cr, m_l, m_t, pw, ph);
    cairo_clip(cr);

    /* Courbes théoriques pointillées c·n·log n et c·n² calées sur le dernier point mesuré */
    if (chk_theoretical && gtk_check_button_get_active(GTK_CHECK_BUTTON(chk_theoretical)) && has_data) {
        size_t ref_nlogn_n = 0; double ref_nlogn_t = 0.0;
        size_t ref_n2_n = 0;    double ref_n2_t = 0.0;

        for (int a = 0; a < 6; ++a) {
            if (local_nb_pts[a] == 0) continue;
            if (chk_algos[a] && !gtk_check_button_get_active(GTK_CHECK_BUTTON(chk_algos[a]))) continue;
            qsort(local_pts[a], local_nb_pts[a], sizeof(Pt), cmp_pt_n);
            Pt last = local_pts[a][local_nb_pts[a] - 1];
            if (last.n < 2 || last.t <= 0.0) continue;
            if (ALGOS[a].is_n2) {
                if (last.n >= ref_n2_n) { ref_n2_n = last.n; ref_n2_t = last.t; }
            } else if (a == ALGO_FUSION || a == ALGO_RAPIDE) {
                if (last.n >= ref_nlogn_n) { ref_nlogn_n = last.n; ref_nlogn_t = last.t; }
            }
        }
        if (ref_nlogn_n == 0 && local_nb_pts[ALGO_SHELL] > 0) {
            Pt last = local_pts[ALGO_SHELL][local_nb_pts[ALGO_SHELL] - 1];
            if (last.n >= 2 && last.t > 0.0) { ref_nlogn_n = last.n; ref_nlogn_t = last.t; }
        }

        double x_start_n = log_x ? pow(10.0, log_xmin) : (double)(max_n / 100 > 2 ? max_n / 100 : 2);
        if (x_start_n < 2.0) x_start_n = 2.0;
        double x_end_n = (double)max_n;
        double dashes[2] = { 6.0, 5.0 };
        cairo_set_dash(cr, dashes, 2, 0.0);
        cairo_set_line_width(cr, 1.6);

        if (ref_nlogn_n >= 2 && ref_nlogn_t > 0.0) {
            double c1 = ref_nlogn_t / ((double)ref_nlogn_n * log2((double)ref_nlogn_n));
            cairo_set_source_rgba(cr, 0.00, 0.62, 0.45, 0.72);
            for (int s = 0; s <= 48; ++s) {
                double frac = (double)s / 48.0;
                double nv = log_x
                    ? pow(10.0, log_xmin + frac * (log_xmax - log_xmin))
                    : (x_start_n + frac * (x_end_n - x_start_n));
                if (nv < 2.0) nv = 2.0;
                double tv = c1 * nv * log2(nv);
                double nx = log_x ? ((log10(nv) - log_xmin) / (log_xmax - log_xmin)) : (nv / (double)max_n);
                double ny = log_y ? ((log10(tv > min_t_nonzero ? tv : min_t_nonzero) - log_min) / (log_max - log_min))
                                  : (tv / plot_max_t);
                double px = m_l + nx * pw;
                double py = (m_t + ph) - ny * ph;
                if (s == 0) cairo_move_to(cr, px, py);
                else        cairo_line_to(cr, px, py);
            }
            cairo_stroke(cr);
        }

        if (ref_n2_n >= 2 && ref_n2_t > 0.0) {
            double c2 = ref_n2_t / ((double)ref_n2_n * (double)ref_n2_n);
            cairo_set_source_rgba(cr, 0.84, 0.37, 0.00, 0.72);
            for (int s = 0; s <= 48; ++s) {
                double frac = (double)s / 48.0;
                double nv = log_x
                    ? pow(10.0, log_xmin + frac * (log_xmax - log_xmin))
                    : (x_start_n + frac * (x_end_n - x_start_n));
                if (nv < 2.0) nv = 2.0;
                double tv = c2 * nv * nv;
                double nx = log_x ? ((log10(nv) - log_xmin) / (log_xmax - log_xmin)) : (nv / (double)max_n);
                double ny = log_y ? ((log10(tv > min_t_nonzero ? tv : min_t_nonzero) - log_min) / (log_max - log_min))
                                  : (tv / plot_max_t);
                double px = m_l + nx * pw;
                double py = (m_t + ph) - ny * ph;
                if (s == 0) cairo_move_to(cr, px, py);
                else        cairo_line_to(cr, px, py);
            }
            cairo_stroke(cr);
        }

        cairo_set_dash(cr, NULL, 0, 0.0);

        /* Légende compacte en haut à gauche */
        double lx0 = m_l + 10.0, ly0 = m_t + 14.0;
        cairo_select_font_face(cr, "SF Mono", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, 9.5);
        if (ref_nlogn_n >= 2) {
            cairo_set_source_rgba(cr, 0.00, 0.62, 0.45, 0.90);
            cairo_move_to(cr, lx0, ly0);
            cairo_show_text(cr, "-- c·n·log n");
            ly0 += 14.0;
        }
        if (ref_n2_n >= 2) {
            cairo_set_source_rgba(cr, 0.84, 0.37, 0.00, 0.90);
            cairo_move_to(cr, lx0, ly0);
            cairo_show_text(cr, "-- c·n²");
        }
    }

    for (int a = 0; a < 6; ++a) {
        if (local_nb_pts[a] == 0) continue;
        if (chk_algos[a] && !gtk_check_button_get_active(GTK_CHECK_BUTTON(chk_algos[a])))
            continue;

        qsort(local_pts[a], local_nb_pts[a], sizeof(Pt), cmp_pt_n);

        /* ── Calcul des coordonnées pixel ── */
        size_t npts = local_nb_pts[a];
        double *xs = (double*)malloc(npts * sizeof(double));
        double *ys = (double*)malloc(npts * sizeof(double));
        if (!xs || !ys) {
            free(xs);
            free(ys);
            continue;
        }

        for (size_t p = 0; p < npts; ++p) {
            double nx = 0.0;
            if (log_x) {
                double nv = (local_pts[a][p].n >= 1) ? (double)local_pts[a][p].n : 1.0;
                nx = (log10(nv) - log_xmin) / (log_xmax - log_xmin);
            } else {
                nx = (double)local_pts[a][p].n / (double)max_n;
            }
            if (nx < 0.0) nx = 0.0;
            if (nx > 1.0) nx = 1.0;
            xs[p] = m_l + nx * pw;

            double ny = 0.0;
            if (log_y) {
                double t_val = local_pts[a][p].t > min_t_nonzero ? local_pts[a][p].t : min_t_nonzero;
                double lv = log10(t_val);
                ny = (lv - log_min) / (log_max - log_min);
                if (ny < 0.0) ny = 0.0;
                if (ny > 1.0) ny = 1.0;
            } else {
                ny = (plot_max_t > 0.0) ? local_pts[a][p].t / plot_max_t : 0.0;
                if (ny < 0.0) ny = 0.0;
                if (ny > 1.0) ny = 1.0;
            }
            ys[p] = (m_t + ph) - ny * ph;
        }

        cairo_set_source_rgb(cr, ALGOS[a].r, ALGOS[a].g, ALGOS[a].b);
        cairo_set_line_width(cr, 2.3);

        if (npts == 1) {
            draw_algo_marker(cr, a, xs[0], ys[0], 5.5, dark);
            cairo_set_source_rgb(cr, ALGOS[a].r, ALGOS[a].g, ALGOS[a].b);
            cairo_select_font_face(cr, "SF Mono", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
            cairo_set_font_size(cr, 10.0);
            char lbl[48];
            if (local_pts[a][0].t < 0.001)
                snprintf(lbl, sizeof(lbl), "%.1f µs", local_pts[a][0].t * 1e6);
            else if (local_pts[a][0].t < 1.0)
                snprintf(lbl, sizeof(lbl), "%.2f ms", local_pts[a][0].t * 1000.0);
            else
                snprintf(lbl, sizeof(lbl), "%.3f s", local_pts[a][0].t);
            cairo_text_extents_t te;
            cairo_text_extents(cr, lbl, &te);
            cairo_move_to(cr, xs[0] - te.width / 2.0, ys[0] - 12.0);
            cairo_show_text(cr, lbl);
        } else {
            /* Segments droits entre points mesurés (pas de spline) */
            cairo_move_to(cr, xs[0], ys[0]);
            for (size_t p = 1; p < npts; ++p) {
                cairo_line_to(cr, xs[p], ys[p]);
            }
            cairo_stroke(cr);

            for (size_t p = 0; p < npts; ++p) {
                draw_algo_marker(cr, a, xs[p], ys[p], 4.2, dark);
            }
        }

        free(xs);
        free(ys);
    }
    cairo_restore(cr);
}

static void init_midi_audio(void) {
#ifdef _WIN32
    if (!midi_initialized) {
        MMRESULT res = midiOutOpen(&h_midi_device, (UINT)-1, 0, 0, CALLBACK_NULL);
        if (res == MMSYSERR_NOERROR) {
            midi_initialized = 1;
            int patch = MIDI_PATCHES[current_sound_timbre_idx % 4];
            midiOutShortMsg(h_midi_device, 0x0000C0 | (patch << 8));
        }
    }
#endif
}

static void update_midi_instrument(int idx) {
    pthread_mutex_lock(&midi_mutex);
    current_sound_timbre_idx = idx;
#ifdef _WIN32
    init_midi_audio();
    if (midi_initialized && h_midi_device) {
        int patch = MIDI_PATCHES[idx % 4];
        midiOutShortMsg(h_midi_device, 0x0000C0 | (patch << 8));
    }
#endif
    pthread_mutex_unlock(&midi_mutex);
}

static void play_sound_tone(double norm_val) {
    if (!sound_enabled) return;
    if (norm_val < 0.0) norm_val = 0.0;
    if (norm_val > 1.0) norm_val = 1.0;
#ifdef _WIN32
    pthread_mutex_lock(&midi_mutex);
    init_midi_audio();
    if (midi_initialized && h_midi_device) {
        int note = 40 + (int)(norm_val * 58.0);
        if (note < 36) note = 36;
        if (note > 108) note = 108;
        midiOutShortMsg(h_midi_device, 0x90 | (note << 8) | (85 << 16));
    }
    pthread_mutex_unlock(&midi_mutex);
#else
    (void)norm_val;
#endif
}

static int get_anim_delay_us(void) {
    int base_us = 1600;
    switch (current_anim_speed_level) {
        case 0: base_us = 3500; break; /* 1x (Fluide) */
        case 1: base_us = 1500; break; /* 2x (Rapide) */
        case 2: base_us = 550;  break; /* 5x (Turbo) */
        case 3: base_us = 150;  break; /* 10x (Ultra) */
        default: base_us = 1500; break;
    }
    if (histo_n > 60) {
        base_us = base_us * 60 / (int)histo_n;
    }
    if (base_us < 60) base_us = 60;
    return base_us;
}

static gint64 last_canvas_refresh_time = 0;

static gboolean idle_refresh_canvas(gpointer ud) {
    (void)ud;
    if (atomic_load(&app_closing)) return G_SOURCE_REMOVE;
    gui_trilab_rafraichir_graphique();
    return G_SOURCE_REMOVE;
}

static void anim_step_yield(double sound_val) {
    if (atomic_load(&is_sorting_cancelled)) return;
    if (sound_enabled) play_sound_tone(sound_val);

    gint64 now = g_get_monotonic_time();
    /* Cadence de rafraîchissement d'affichage ~60 FPS (toutes les 15 ms) pour éviter d'engorger la boucle GTK */
    if (now - last_canvas_refresh_time >= 15000) {
        last_canvas_refresh_time = now;
        g_idle_add(idle_refresh_canvas, NULL);
    }

    int delay = get_anim_delay_us();
    g_usleep(delay);
}

static void sync_histo_data_from_master(void) {
    const TableauMaitre *tab = donnees_get_tableau_maitre();
    pthread_mutex_lock(&histo_mutex);
    if (!tab || tab->n == 0 || !tab->data) {
        if (histo_data) { free(histo_data); histo_data = NULL; }
        if (histo_data_initial) { free(histo_data_initial); histo_data_initial = NULL; }
        histo_n = 0;
        pthread_mutex_unlock(&histo_mutex);
        return;
    }

    /* Adapter le nombre de barres fidèlement jusqu'à 120, ou échantillonner 100 barres pour les très grands N */
    size_t target_n = tab->n;
    if (target_n > 120) target_n = 100;
    if (target_n < 5) target_n = tab->n;

    if (histo_data) { free(histo_data); histo_data = NULL; }
    if (histo_data_initial) { free(histo_data_initial); histo_data_initial = NULL; }

    histo_data = (double*)malloc(target_n * sizeof(double));
    histo_data_initial = (double*)malloc(target_n * sizeof(double));
    if (!histo_data || !histo_data_initial) {
        free(histo_data); histo_data = NULL;
        free(histo_data_initial); histo_data_initial = NULL;
        histo_n = 0;
        pthread_mutex_unlock(&histo_mutex);
        return;
    }
    histo_n = target_n;

    double min_v = 1e18, max_v = -1e18;
    for (size_t i = 0; i < target_n; ++i) {
        size_t src_idx = (target_n == tab->n) ? i : (i * tab->n / target_n);
        double val = 0.0;
        switch (tab->type) {
            case TYPE_INT:    val = (double)((int*)tab->data)[src_idx]; break;
            case TYPE_FLOAT:  val = (double)((float*)tab->data)[src_idx]; break;
            case TYPE_CHAR:   val = (double)((char*)tab->data)[src_idx]; break;
            case TYPE_DOUBLE: val = ((double*)tab->data)[src_idx]; break;
            default: break;
        }
        histo_data[i] = val;
        if (val < min_v) min_v = val;
        if (val > max_v) max_v = val;
    }

    double range = max_v - min_v;
    if (range <= 0.0) range = 1.0;
    for (size_t i = 0; i < target_n; ++i) {
        histo_data[i] = 0.06 + 0.94 * ((histo_data[i] - min_v) / range);
        histo_data_initial[i] = histo_data[i];
    }

    histo_compare_i = -1;
    histo_compare_j = -1;
    histo_swap_i = -1;
    histo_sweep_idx = -1;
    pthread_mutex_unlock(&histo_mutex);
}

static void dessiner_histogramme(cairo_t *cr, int w, int h) {
    int dark = gui_trilab_get_theme();

    if (dark) cairo_set_source_rgb(cr, 0.14, 0.14, 0.15);
    else      cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
    cairo_paint(cr);

    double local_bars[128];
    size_t local_n = 0;
    int a = 0, cmp_i = -1, cmp_j = -1, swp_i = -1, swp_idx = -1;

    pthread_mutex_lock(&histo_mutex);
    if (histo_data && histo_n > 0) {
        local_n = (histo_n <= 128) ? histo_n : 128;
        memcpy(local_bars, histo_data, local_n * sizeof(double));
        a = histo_current_algo;
        cmp_i = histo_compare_i;
        cmp_j = histo_compare_j;
        swp_i = histo_swap_i;
        swp_idx = histo_sweep_idx;
    }
    pthread_mutex_unlock(&histo_mutex);

    if (local_n == 0) {
        cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, 14);
        if (dark) cairo_set_source_rgb(cr, 0.6, 0.6, 0.63);
        else cairo_set_source_rgb(cr, 0.45, 0.45, 0.48);

        const char *msg = t(STR_TRILAB_HISTO_CLICK);
        cairo_text_extents_t te;
        cairo_text_extents(cr, msg, &te);
        cairo_move_to(cr, (w - te.width) / 2.0, (h + te.height) / 2.0);
        cairo_show_text(cr, msg);
        return;
    }

    if (a < 0 || a >= 6) a = 0;

    double base_r = ALGOS[a].r;
    double base_g = ALGOS[a].g;
    double base_b = ALGOS[a].b;

    /* Badge algo en haut à gauche */
    cairo_save(cr);
    double badge_x = 16.0;
    double badge_y = 12.0;
    double badge_w = 210.0;
    double badge_h = 26.0;

    cairo_new_sub_path(cr);
    cairo_arc(cr, badge_x + badge_w - 6, badge_y + 6, 6, -M_PI/2, 0);
    cairo_arc(cr, badge_x + badge_w - 6, badge_y + badge_h - 6, 6, 0, M_PI/2);
    cairo_arc(cr, badge_x + 6, badge_y + badge_h - 6, 6, M_PI/2, M_PI);
    cairo_arc(cr, badge_x + 6, badge_y + 6, 6, M_PI, 3*M_PI/2);
    cairo_close_path(cr);

    cairo_set_source_rgba(cr, base_r, base_g, base_b, dark ? 0.25 : 0.12);
    cairo_fill_preserve(cr);
    cairo_set_source_rgba(cr, base_r, base_g, base_b, 0.85);
    cairo_set_line_width(cr, 1.2);
    cairo_stroke(cr);

    cairo_rectangle(cr, badge_x + 10, badge_y + 7, 12, 12);
    cairo_set_source_rgb(cr, base_r, base_g, base_b);
    cairo_fill(cr);

    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
    cairo_set_font_size(cr, 12);
    if (dark) cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
    else cairo_set_source_rgb(cr, 0.1, 0.1, 0.12);
    cairo_move_to(cr, badge_x + 28, badge_y + 18);
    cairo_show_text(cr, t(ALGOS[a].str_id));

    const TableauMaitre *mt = donnees_get_tableau_maitre();
    size_t master_n = (mt) ? mt->n : local_n;

    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, 11);
    if (dark) cairo_set_source_rgb(cr, 0.6, 0.6, 0.65);
    else cairo_set_source_rgb(cr, 0.45, 0.45, 0.5);
    char bars_lbl[64];
    if (master_n > local_n) {
        snprintf(bars_lbl, sizeof(bars_lbl), t(STR_HISTO_SAMPLE_FMT), local_n);
    } else {
        snprintf(bars_lbl, sizeof(bars_lbl), t(STR_HISTO_BARS_FMT), local_n);
    }
    char hint[128];
    snprintf(hint, sizeof(hint), "%s • %s", bars_lbl,
             sound_enabled ? t(STR_SOUND_ON) : t(STR_SOUND_OFF));
    cairo_text_extents_t hte;
    cairo_text_extents(cr, hint, &hte);
    cairo_move_to(cr, w - hte.width - 20, badge_y + 18);
    cairo_show_text(cr, hint);
    cairo_restore(cr);

    double top_margin = 48.0;
    double bottom_margin = 16.0;
    double side_margin = 16.0;

    double avail_w = (double)w - 2.0 * side_margin;
    double avail_h = (double)h - top_margin - bottom_margin;
    if (avail_w < 50.0 || avail_h < 50.0) return;

    double bar_total_slot = avail_w / (double)local_n;
    double bar_gap = (bar_total_slot > 6.0) ? 2.5 : ((bar_total_slot > 3.0) ? 1.5 : 0.0);
    double bar_w = bar_total_slot - bar_gap;
    if (bar_w < 1.0) bar_w = 1.0;

    for (size_t i = 0; i < local_n; ++i) {
        double val = local_bars[i];
        if (val < 0.05) val = 0.05;
        if (val > 1.0) val = 1.0;

        double bar_h = val * (avail_h - 10.0) + 6.0;
        double bx = side_margin + (double)i * bar_total_slot;
        double by = (double)h - bottom_margin - bar_h;

        int is_sweep = (swp_idx >= 0 && (int)i <= swp_idx);
        int is_compare = ((int)i == cmp_i || (int)i == cmp_j);
        int is_swap = ((int)i == swp_i);

        if (is_sweep) {
            cairo_set_source_rgb(cr, 0.20, 0.78, 0.35); /* Vert célébration #34C759 */
        } else if (is_swap) {
            cairo_set_source_rgb(cr, 1.00, 0.80, 0.00); /* Or/Jaune #FFCC00 */
        } else if (is_compare) {
            if (dark) cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
            else cairo_set_source_rgb(cr, 0.0, 0.75, 1.0);
        } else {
            cairo_set_source_rgb(cr, base_r, base_g, base_b);
        }

        if (bar_w >= 4.0) {
            double r = 2.5;
            if (r > bar_w / 2.0) r = bar_w / 2.0;
            cairo_new_sub_path(cr);
            cairo_arc(cr, bx + bar_w - r, by + r, r, -M_PI/2, 0);
            cairo_line_to(cr, bx + bar_w, by + bar_h);
            cairo_line_to(cr, bx, by + bar_h);
            cairo_arc(cr, bx + r, by + r, r, M_PI, 3*M_PI/2);
            cairo_close_path(cr);
            cairo_fill(cr);
        } else {
            cairo_rectangle(cr, bx, by, bar_w, bar_h);
            cairo_fill(cr);
        }

        if (is_compare || is_swap) {
            cairo_save(cr);
            cairo_arc(cr, bx + bar_w / 2.0, by - 5.0, 3.0, 0, 2*M_PI);
            if (is_swap) cairo_set_source_rgb(cr, 1.0, 0.8, 0.0);
            else cairo_set_source_rgb(cr, 0.0, 0.48, 1.0);
            cairo_fill(cr);
            cairo_restore(cr);
        }
    }
}

/* ─── Algorithmes de tri animés pas-à-pas avec son ─── */

static void animated_selection_sort(double *arr, size_t n) {
    if (!arr || n <= 1) return;
    for (size_t i = 0; i < n - 1 && !atomic_load(&is_sorting_cancelled); ++i) {
        size_t min_idx = i;
        for (size_t j = i + 1; j < n && !atomic_load(&is_sorting_cancelled); ++j) {
            while (atomic_load(&is_sorting_paused) && !atomic_load(&is_sorting_cancelled)) g_usleep(50000);
            if (atomic_load(&is_sorting_cancelled)) break;

            pthread_mutex_lock(&histo_mutex);
            histo_compare_i = (int)j;
            histo_compare_j = (int)min_idx;
            double sv = arr[j];
            pthread_mutex_unlock(&histo_mutex);
            anim_step_yield(sv);

            if (arr[j] < arr[min_idx]) {
                min_idx = j;
            }
        }
        if (atomic_load(&is_sorting_cancelled)) break;
        if (min_idx != i) {
            pthread_mutex_lock(&histo_mutex);
            double tmp = arr[i];
            arr[i] = arr[min_idx];
            arr[min_idx] = tmp;
            histo_swap_i = (int)i;
            double sv = arr[i];
            pthread_mutex_unlock(&histo_mutex);
            g_idle_add(idle_refresh_canvas, NULL);
            anim_step_yield(sv);
        }
    }
}

static void animated_insertion_sort(double *arr, size_t n) {
    if (!arr || n <= 1) return;
    for (size_t i = 1; i < n && !atomic_load(&is_sorting_cancelled); ++i) {
        double key = arr[i];
        int j = (int)i - 1;
        while (j >= 0 && arr[j] > key && !atomic_load(&is_sorting_cancelled)) {
            while (atomic_load(&is_sorting_paused) && !atomic_load(&is_sorting_cancelled)) g_usleep(50000);
            if (atomic_load(&is_sorting_cancelled)) break;

            pthread_mutex_lock(&histo_mutex);
            histo_compare_i = j;
            histo_compare_j = j + 1;
            arr[j + 1] = arr[j];
            histo_swap_i = j + 1;
            double sv = arr[j];
            pthread_mutex_unlock(&histo_mutex);
            anim_step_yield(sv);
            j--;
        }
        if (atomic_load(&is_sorting_cancelled)) break;
        pthread_mutex_lock(&histo_mutex);
        arr[j + 1] = key;
        histo_swap_i = j + 1;
        pthread_mutex_unlock(&histo_mutex);
        g_idle_add(idle_refresh_canvas, NULL);
    }
}

static void animated_bubble_sort(double *arr, size_t n) {
    if (!arr || n <= 1) return;
    for (size_t i = 0; i < n - 1 && !atomic_load(&is_sorting_cancelled); ++i) {
        int swapped = 0;
        for (size_t j = 0; j < n - 1 - i && !atomic_load(&is_sorting_cancelled); ++j) {
            while (atomic_load(&is_sorting_paused) && !atomic_load(&is_sorting_cancelled)) g_usleep(50000);
            if (atomic_load(&is_sorting_cancelled)) break;

            pthread_mutex_lock(&histo_mutex);
            histo_compare_i = (int)j;
            histo_compare_j = (int)(j + 1);
            double sv = arr[j];
            pthread_mutex_unlock(&histo_mutex);
            anim_step_yield(sv);

            if (arr[j] > arr[j + 1]) {
                pthread_mutex_lock(&histo_mutex);
                double tmp = arr[j];
                arr[j] = arr[j + 1];
                arr[j + 1] = tmp;
                histo_swap_i = (int)(j + 1);
                pthread_mutex_unlock(&histo_mutex);
                swapped = 1;
            }
        }
        if (!swapped) break;
    }
}

static void animated_quicksort_internal(double *arr, int low, int high) {
    if (low >= high || atomic_load(&is_sorting_cancelled)) return;
    while (atomic_load(&is_sorting_paused) && !atomic_load(&is_sorting_cancelled)) g_usleep(50000);
    if (atomic_load(&is_sorting_cancelled)) return;

    double pivot = arr[high];
    int i = low - 1;
    for (int j = low; j < high && !atomic_load(&is_sorting_cancelled); ++j) {
        while (atomic_load(&is_sorting_paused) && !atomic_load(&is_sorting_cancelled)) g_usleep(50000);
        if (atomic_load(&is_sorting_cancelled)) return;

        pthread_mutex_lock(&histo_mutex);
        histo_compare_i = j;
        histo_compare_j = high;
        double sv = arr[j];
        pthread_mutex_unlock(&histo_mutex);
        anim_step_yield(sv);

        if (arr[j] <= pivot) {
            i++;
            pthread_mutex_lock(&histo_mutex);
            double tmp = arr[i];
            arr[i] = arr[j];
            arr[j] = tmp;
            histo_swap_i = i;
            pthread_mutex_unlock(&histo_mutex);
            g_idle_add(idle_refresh_canvas, NULL);
        }
    }
    if (atomic_load(&is_sorting_cancelled)) return;

    pthread_mutex_lock(&histo_mutex);
    double tmp = arr[i + 1];
    arr[i + 1] = arr[high];
    arr[high] = tmp;
    histo_swap_i = i + 1;
    pthread_mutex_unlock(&histo_mutex);
    g_idle_add(idle_refresh_canvas, NULL);

    int pi = i + 1;
    animated_quicksort_internal(arr, low, pi - 1);
    animated_quicksort_internal(arr, pi + 1, high);
}

static void animated_quick_sort(double *arr, size_t n) {
    if (arr && n > 1) {
        animated_quicksort_internal(arr, 0, (int)n - 1);
    }
}

static void animated_shell_sort(double *arr, size_t n) {
    if (!arr || n <= 1) return;
    for (size_t gap = n / 2; gap > 0 && !atomic_load(&is_sorting_cancelled); gap /= 2) {
        for (size_t i = gap; i < n && !atomic_load(&is_sorting_cancelled); ++i) {
            double temp = arr[i];
            size_t j = i;
            while (j >= gap && arr[j - gap] > temp && !atomic_load(&is_sorting_cancelled)) {
                while (atomic_load(&is_sorting_paused) && !atomic_load(&is_sorting_cancelled)) g_usleep(50000);
                if (atomic_load(&is_sorting_cancelled)) break;

                pthread_mutex_lock(&histo_mutex);
                histo_compare_i = (int)j;
                histo_compare_j = (int)(j - gap);
                arr[j] = arr[j - gap];
                histo_swap_i = (int)j;
                double sv = arr[j];
                pthread_mutex_unlock(&histo_mutex);
                anim_step_yield(sv);
                j -= gap;
            }
            if (atomic_load(&is_sorting_cancelled)) break;
            pthread_mutex_lock(&histo_mutex);
            arr[j] = temp;
            histo_swap_i = (int)j;
            pthread_mutex_unlock(&histo_mutex);
            g_idle_add(idle_refresh_canvas, NULL);
        }
    }
}

static void animated_mergesort_internal(double *arr, double *aux, int l, int r) {
    if (l >= r || atomic_load(&is_sorting_cancelled)) return;
    int m = l + (r - l) / 2;
    animated_mergesort_internal(arr, aux, l, m);
    animated_mergesort_internal(arr, aux, m + 1, r);
    if (atomic_load(&is_sorting_cancelled)) return;

    int i = l, j = m + 1, k = l;
    while (i <= m && j <= r && !atomic_load(&is_sorting_cancelled)) {
        while (atomic_load(&is_sorting_paused) && !atomic_load(&is_sorting_cancelled)) g_usleep(50000);
        if (atomic_load(&is_sorting_cancelled)) break;

        pthread_mutex_lock(&histo_mutex);
        histo_compare_i = i;
        histo_compare_j = j;
        double sv = arr[i];
        pthread_mutex_unlock(&histo_mutex);
        anim_step_yield(sv);

        if (arr[i] <= arr[j]) {
            aux[k++] = arr[i++];
        } else {
            aux[k++] = arr[j++];
        }
    }
    while (i <= m && !atomic_load(&is_sorting_cancelled)) aux[k++] = arr[i++];
    while (j <= r && !atomic_load(&is_sorting_cancelled)) aux[k++] = arr[j++];

    for (i = l; i <= r && !atomic_load(&is_sorting_cancelled); ++i) {
        pthread_mutex_lock(&histo_mutex);
        arr[i] = aux[i];
        histo_swap_i = i;
        double sv = arr[i];
        pthread_mutex_unlock(&histo_mutex);
        anim_step_yield(sv);
    }
    g_idle_add(idle_refresh_canvas, NULL);
}

static void animated_merge_sort(double *arr, size_t n) {
    if (arr && n > 1) {
        double *aux = (double*)malloc(n * sizeof(double));
        if (aux) {
            animated_mergesort_internal(arr, aux, 0, (int)n - 1);
            free(aux);
        }
    }
}

static void run_celebratory_sweep(size_t n) {
    pthread_mutex_lock(&histo_mutex);
    histo_compare_i = -1;
    histo_compare_j = -1;
    histo_swap_i = -1;
    pthread_mutex_unlock(&histo_mutex);
    for (size_t k = 0; k < n && !atomic_load(&is_sorting_cancelled); ++k) {
        pthread_mutex_lock(&histo_mutex);
        histo_sweep_idx = (int)k;
        pthread_mutex_unlock(&histo_mutex);
        g_idle_add(idle_refresh_canvas, NULL);
        if (sound_enabled) {
            double norm = (double)k / (double)(n > 1 ? n - 1 : 1);
            play_sound_tone(norm);
        }
        g_usleep(8000);
    }
    pthread_mutex_lock(&histo_mutex);
    histo_sweep_idx = (int)n;
    pthread_mutex_unlock(&histo_mutex);
    g_idle_add(idle_refresh_canvas, NULL);

#ifdef _WIN32
    pthread_mutex_lock(&midi_mutex);
    if (sound_enabled && midi_initialized && h_midi_device) {
        midiOutShortMsg(h_midi_device, 0x90 | (60 << 8) | (75 << 16));
        midiOutShortMsg(h_midi_device, 0x90 | (67 << 8) | (80 << 16));
        midiOutShortMsg(h_midi_device, 0x90 | (72 << 8) | (85 << 16));
        midiOutShortMsg(h_midi_device, 0x90 | (76 << 8) | (90 << 16));
    }
    pthread_mutex_unlock(&midi_mutex);
#endif
}

static void on_anim_speed_changed(GtkDropDown *dd, GParamSpec *ps, gpointer ud) {
    (void)ps; (void)ud;
    current_anim_speed_level = (int)gtk_drop_down_get_selected(dd);
}

static void on_sound_timbre_changed(GtkDropDown *dd, GParamSpec *ps, gpointer ud) {
    (void)ps; (void)ud;
    int sel = (int)gtk_drop_down_get_selected(dd);
    update_midi_instrument(sel);
    if (sound_enabled) {
        play_sound_tone(0.65);
    }
}

static void on_mode_graph_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    current_view_mode = VIEW_MODE_GRAPH;
    if (btn_mode_histo) gtk_widget_remove_css_class(btn_mode_histo, "segmented-btn-active");
    if (btn_mode_graph) gtk_widget_add_css_class(btn_mode_graph, "segmented-btn-active");
    if (dd_echelle) gtk_widget_set_visible(dd_echelle, TRUE);
    if (chk_theoretical) gtk_widget_set_visible(chk_theoretical, TRUE);
    if (btn_export_csv) gtk_widget_set_visible(btn_export_csv, TRUE);
    if (btn_export_png) gtk_widget_set_visible(btn_export_png, TRUE);
    if (btn_sound_toggle) gtk_widget_set_visible(btn_sound_toggle, FALSE);
    if (dd_sound_timbre) gtk_widget_set_visible(dd_sound_timbre, FALSE);
    if (dd_anim_speed) gtk_widget_set_visible(dd_anim_speed, FALSE);
    if (box_time_pills) gtk_widget_set_visible(box_time_pills, TRUE);
    if (lbl_timer_box) gtk_widget_set_visible(lbl_timer_box, TRUE);
    if (lbl_hint) gtk_label_set_text(GTK_LABEL(lbl_hint), t(STR_GRAPH_HINT));
    gui_trilab_rafraichir_graphique();
}

static void on_mode_histo_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    current_view_mode = VIEW_MODE_HISTOGRAM;
    if (btn_mode_graph) gtk_widget_remove_css_class(btn_mode_graph, "segmented-btn-active");
    if (btn_mode_histo) gtk_widget_add_css_class(btn_mode_histo, "segmented-btn-active");
    if (dd_echelle) gtk_widget_set_visible(dd_echelle, FALSE);
    if (chk_theoretical) gtk_widget_set_visible(chk_theoretical, FALSE);
    if (btn_export_csv) gtk_widget_set_visible(btn_export_csv, FALSE);
    if (btn_export_png) gtk_widget_set_visible(btn_export_png, FALSE);
    if (btn_sound_toggle) gtk_widget_set_visible(btn_sound_toggle, TRUE);
    if (dd_sound_timbre) gtk_widget_set_visible(dd_sound_timbre, TRUE);
    if (dd_anim_speed) gtk_widget_set_visible(dd_anim_speed, TRUE);
    if (box_time_pills) gtk_widget_set_visible(box_time_pills, FALSE);
    if (lbl_timer_box) gtk_widget_set_visible(lbl_timer_box, TRUE);
    if (lbl_hint) gtk_label_set_text(GTK_LABEL(lbl_hint), t(STR_HISTO_HINT));
    sync_histo_data_from_master();
    gui_trilab_rafraichir_graphique();
}

static void on_sound_toggle_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    sound_enabled = !sound_enabled;
    sync_sound_toggle_button();
    if (sound_enabled) {
        play_sound_tone(0.65);
    }
    gui_trilab_rafraichir_graphique();
}

static void on_draw_cairo(GtkDrawingArea *da, cairo_t *cr, int w, int h, gpointer data) {
    (void)da; (void)data;
    if (current_view_mode == VIEW_MODE_GRAPH) {
        dessiner_graphique(cr, w, h);
    } else {
        dessiner_histogramme(cr, w, h);
    }
}

void gui_trilab_rafraichir_graphique(void) {
    if (drawing_area) gtk_widget_queue_draw(drawing_area);
}

/* ══════════════════════════════════════════════════════════════════════
   LISTE / TABLEAU COMPLET DES RÉSULTATS DES TRIS & BADGES
   ══════════════════════════════════════════════════════════════════════ */

static void actualiser_liste_resultats(void) {
    if (!box_results_list) return;

    GtkWidget *child = gtk_widget_get_first_child(box_results_list);
    while (child) {
        GtkWidget *next = gtk_widget_get_next_sibling(child);
        gtk_box_remove(GTK_BOX(box_results_list), child);
        child = next;
    }

    size_t nb_res = 0;
    const ResultatMesure *res_array = donnees_get_resultats(&nb_res);

    if (nb_res == 0) {
        GtkWidget *empty = gtk_label_new(t(STR_STATUS_READY));
        gtk_widget_add_css_class(empty, "results-cell");
        gtk_widget_set_margin_top(empty, 8);
        gtk_widget_set_margin_bottom(empty, 8);
        gtk_box_append(GTK_BOX(box_results_list), empty);
        return;
    }

    for (int i = (int)nb_res - 1; i >= 0; --i) {
        const ResultatMesure *r = &res_array[i];

        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
        gtk_widget_add_css_class(row, "results-row");

        int a_idx = (int)r->algo;
        const char *hex = (a_idx >= 0 && a_idx < 6) ? ALGO_HEX_COLORS[a_idx] : "#8E8E93";
        char sq_buf[64];
        snprintf(sq_buf, sizeof(sq_buf), "<span color='%s' font_weight='bold'>■</span>", hex);
        GtkWidget *l_sq = gtk_label_new(NULL);
        gtk_label_set_markup(GTK_LABEL(l_sq), sq_buf);
        gtk_widget_set_margin_end(l_sq, 4);

        const char *algo_name = (a_idx >= 0 && a_idx < 6) ? t(ALGOS[a_idx].str_id) : r->algo_nom;
        GtkWidget *l_nom = gtk_label_new(algo_name);
        gtk_widget_add_css_class(l_nom, "results-cell");
        gtk_widget_set_size_request(l_nom, 78, -1);
        gtk_widget_set_halign(l_nom, GTK_ALIGN_START);

        char n_fmt[32], n_buf[40];
        format_u64_thousands((uint64_t)r->n, n_fmt, sizeof(n_fmt));
        snprintf(n_buf, sizeof(n_buf), "%s", n_fmt);
        GtkWidget *l_n = gtk_label_new(n_buf);
        gtk_widget_add_css_class(l_n, "results-cell");
        gtk_widget_set_size_request(l_n, 70, -1);
        gtk_widget_set_halign(l_n, GTK_ALIGN_START);

        const char *ord_name = (r->ordre == ORDRE_ALEATOIRE) ? t(STR_ORDER_RANDOM)
                             : ((r->ordre == ORDRE_TRIE) ? t(STR_ORDER_SORTED) : t(STR_ORDER_REVERSED));
        GtkWidget *l_ord = gtk_label_new(ord_name);
        gtk_widget_add_css_class(l_ord, "results-cell");
        gtk_widget_set_size_request(l_ord, 78, -1);
        gtk_widget_set_halign(l_ord, GTK_ALIGN_START);

        char time_buf[32];
        if (r->temps_sec < 0.001)
            snprintf(time_buf, sizeof(time_buf), "%.2f µs", r->temps_sec * 1e6);
        else if (r->temps_sec < 1.0)
            snprintf(time_buf, sizeof(time_buf), "%.2f ms", r->temps_sec * 1000.0);
        else
            snprintf(time_buf, sizeof(time_buf), "%.3f s", r->temps_sec);

        GtkWidget *l_time = gtk_label_new(time_buf);
        gtk_widget_add_css_class(l_time, "results-cell");
        gtk_widget_add_css_class(l_time, "results-cell-time");
        gtk_widget_set_size_request(l_time, 72, -1);
        gtk_widget_set_halign(l_time, GTK_ALIGN_START);

        char ratio_buf[24];
        if (r->ratio_t2n_tn > 0.0) {
            snprintf(ratio_buf, sizeof(ratio_buf), "%.2f×", r->ratio_t2n_tn);
        } else {
            snprintf(ratio_buf, sizeof(ratio_buf), "—");
        }
        GtkWidget *l_ratio = gtk_label_new(ratio_buf);
        gtk_widget_add_css_class(l_ratio, "results-cell");
        gtk_widget_set_size_request(l_ratio, 62, -1);
        gtk_widget_set_halign(l_ratio, GTK_ALIGN_START);

        char cmp_buf[32], asg_buf[32];
        if (r->has_stats) {
            format_u64_thousands(r->comparisons, cmp_buf, sizeof(cmp_buf));
            format_u64_thousands(r->assignments, asg_buf, sizeof(asg_buf));
        } else {
            snprintf(cmp_buf, sizeof(cmp_buf), "—");
            snprintf(asg_buf, sizeof(asg_buf), "—");
        }
        GtkWidget *l_cmp = gtk_label_new(cmp_buf);
        gtk_widget_add_css_class(l_cmp, "results-cell");
        gtk_widget_set_size_request(l_cmp, 72, -1);
        gtk_widget_set_halign(l_cmp, GTK_ALIGN_END);

        GtkWidget *l_asg = gtk_label_new(asg_buf);
        gtk_widget_add_css_class(l_asg, "results-cell");
        gtk_widget_set_size_request(l_asg, 72, -1);
        gtk_widget_set_halign(l_asg, GTK_ALIGN_END);

        const char *stat_str = r->est_trie ? t(STR_TRILAB_SORTED) : t(STR_TRILAB_ERROR);
        GtkWidget *l_stat = gtk_label_new(stat_str);
        gtk_widget_add_css_class(l_stat, "results-cell");
        if (r->est_trie) gtk_widget_add_css_class(l_stat, "results-cell-ok");
        gtk_widget_set_hexpand(l_stat, TRUE);
        gtk_widget_set_halign(l_stat, GTK_ALIGN_END);

        gtk_box_append(GTK_BOX(row), l_sq);
        gtk_box_append(GTK_BOX(row), l_nom);
        gtk_box_append(GTK_BOX(row), l_n);
        gtk_box_append(GTK_BOX(row), l_ord);
        gtk_box_append(GTK_BOX(row), l_time);
        gtk_box_append(GTK_BOX(row), l_ratio);
        gtk_box_append(GTK_BOX(row), l_cmp);
        gtk_box_append(GTK_BOX(row), l_asg);
        gtk_box_append(GTK_BOX(row), l_stat);

        gtk_box_append(GTK_BOX(box_results_list), row);
    }
}

static void actualiser_badges_horizontaux(void) {
    if (!box_time_pills) return;

    if (current_view_mode == VIEW_MODE_HISTOGRAM) {
        gtk_widget_set_visible(box_time_pills, FALSE);
        return;
    }
    gtk_widget_set_visible(box_time_pills, TRUE);

    GtkWidget *child = gtk_widget_get_first_child(box_time_pills);
    while (child) {
        GtkWidget *next = gtk_widget_get_next_sibling(child);
        gtk_box_remove(GTK_BOX(box_time_pills), child);
        child = next;
    }

    pthread_mutex_lock(&graph_mutex);
    double local_durees[6];
    memcpy(local_durees, dernieres_durees, sizeof(local_durees));
    pthread_mutex_unlock(&graph_mutex);

    for (int a = 0; a < 6; ++a) {
        if (local_durees[a] < 0) continue;

        GtkWidget *pill = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 3);
        gtk_widget_add_css_class(pill, "time-pill");

        char sq_buf[64];
        snprintf(sq_buf, sizeof(sq_buf), "<span color='%s' font_weight='bold'>■</span>", ALGO_HEX_COLORS[a]);
        GtkWidget *l_sq = gtk_label_new(NULL);
        gtk_label_set_markup(GTK_LABEL(l_sq), sq_buf);
        gtk_widget_set_margin_end(l_sq, 3);

        GtkWidget *l_nom = gtk_label_new(t(ALGOS[a].str_id));
        gtk_widget_add_css_class(l_nom, "time-pill-name");

        char time_buf[32];
        if (local_durees[a] < 0.001)
            snprintf(time_buf, sizeof(time_buf), ": %.2f µs", local_durees[a] * 1e6);
        else if (local_durees[a] < 1.0)
            snprintf(time_buf, sizeof(time_buf), ": %.2f ms", local_durees[a] * 1000.0);
        else
            snprintf(time_buf, sizeof(time_buf), ": %.3f s", local_durees[a]);

        GtkWidget *l_val = gtk_label_new(time_buf);
        gtk_widget_add_css_class(l_val, "time-pill-val");

        gtk_box_append(GTK_BOX(pill), l_sq);
        gtk_box_append(GTK_BOX(pill), l_nom);
        gtk_box_append(GTK_BOX(pill), l_val);
        gtk_box_append(GTK_BOX(box_time_pills), pill);
    }
}

/* ══════════════════════════════════════════════════════════════════════
   CHRONOMÈTRE DYNAMIQUE & EXÉCUTION DU THREAD
   ══════════════════════════════════════════════════════════════════════ */

typedef struct {
    int algos[6];
    int reps;
    TableauMaitre tab;
    ViewMode mode;
    char algo_names[6][64];
    char mem_err_msg[128];
} WorkTri;

static void join_worker_if_started(void) {
    if (worker_thread_started) {
        pthread_join(worker_thread, NULL);
        worker_thread_started = 0;
    }
}

static gboolean on_anim_tick(gpointer ud) {
    (void)ud;
    if (atomic_load(&app_closing) || !atomic_load(&is_sorting_active) || atomic_load(&is_sorting_cancelled)) {
        anim_timer_id = 0;
        return G_SOURCE_REMOVE;
    }

    if (!atomic_load(&is_sorting_paused)) {
        anim_angle += 0.22;
        if (anim_angle > 2.0 * M_PI) anim_angle -= 2.0 * M_PI;

        if (lbl_timer_box && sort_start_time > 0) {
            gint64 now = g_get_monotonic_time();
            double elapsed_sec = (double)(now - sort_start_time) / 1e6;
            char timestr[64];
            snprintf(timestr, sizeof(timestr), "⏱ %.3f s", elapsed_sec);
            gtk_label_set_text(GTK_LABEL(lbl_timer_box), timestr);
        }
    }

    gui_trilab_rafraichir_graphique();
    return G_SOURCE_CONTINUE;
}

static gboolean idle_progression(gpointer ud) {
    double *f = (double*)ud;
    if (!atomic_load(&app_closing) && prog_bar && f) {
        gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(prog_bar), *f);
    }
    g_free(f);
    return G_SOURCE_REMOVE;
}

static gboolean idle_statut(gpointer ud) {
    char *s = (char*)ud;
    if (!atomic_load(&app_closing) && lbl_lancer_status && s) {
        gtk_label_set_text(GTK_LABEL(lbl_lancer_status), s);
    }
    g_free(s);
    return G_SOURCE_REMOVE;
}

static gboolean idle_termine(gpointer ud) {
    (void)ud;
    join_worker_if_started();
    atomic_store(&is_sorting_active, 0);
    atomic_store(&is_sorting_paused, false);

    if (anim_timer_id != 0) {
        g_source_remove(anim_timer_id);
        anim_timer_id = 0;
    }

    if (atomic_load(&app_closing)) {
        return G_SOURCE_REMOVE;
    }

    bool cancelled = atomic_load(&is_sorting_cancelled);
    if (!cancelled) {
        gint64 total_time = g_get_monotonic_time() - sort_start_time;
        double total_sec = (double)total_time / 1e6;
        if (lbl_timer_box) {
            char timestr[64];
            snprintf(timestr, sizeof(timestr), "⏱ %.3f s", total_sec);
            gtk_label_set_text(GTK_LABEL(lbl_timer_box), timestr);
            gtk_widget_set_visible(lbl_timer_box, TRUE);
        }
        if (lbl_lancer_status) {
            gtk_widget_remove_css_class(lbl_lancer_status, "status-warn");
            gtk_widget_add_css_class(lbl_lancer_status, "status-ok");
            gtk_label_set_text(GTK_LABEL(lbl_lancer_status), t(STR_STATUS_DONE));
        }
    }

    if (btn_generer) gtk_widget_set_sensitive(btn_generer, TRUE);
    if (btn_manual_apply) gtk_widget_set_sensitive(btn_manual_apply, TRUE);
    if (btn_lancer_all) gtk_widget_set_sensitive(btn_lancer_all, TRUE);
    for (int a = 0; a < 6; ++a) {
        if (btn_algo_solos[a]) gtk_widget_set_sensitive(btn_algo_solos[a], TRUE);
    }
    if (btn_stop) gtk_widget_set_sensitive(btn_stop, FALSE);
    if (btn_stop) gtk_button_set_label(GTK_BUTTON(btn_stop), t(STR_BTN_STOP));

    if (!cancelled && prog_bar) {
        gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(prog_bar), 1.0);
    }

    actualiser_badges_horizontaux();
    actualiser_liste_resultats();
    gui_trilab_rafraichir_graphique();
    gui_trilab_rafraichir_explorateur();
    return G_SOURCE_REMOVE;
}

static void* thread_tri_worker(void *ud) {
    WorkTri *w = (WorkTri*)ud;
    const TableauMaitre *tab = &w->tab;
    CompareFunc cmp = cmp_func_for_type(tab->type);

    int total_algos = 0;
    for (int a = 0; a < 6; ++a) if (w->algos[a]) total_algos++;

    int effectues = 0;
    for (int a = 0; a < 6; ++a) {
        if (atomic_load(&is_sorting_cancelled)) break;
        if (!w->algos[a]) continue;

        char *msg = g_strdup_printf("⏳ %s...", w->algo_names[a]);
        g_idle_add(idle_statut, msg);

        if (w->mode == VIEW_MODE_HISTOGRAM) {
            /* ══════════════════════════════════════════════════════════
               MODE HISTOGRAMME ANIMÉ & SONORE (Sound of Sorting)
               ══════════════════════════════════════════════════════════ */
            size_t local_hn = 0;
            pthread_mutex_lock(&histo_mutex);
            if (histo_data && histo_data_initial && histo_n > 0) {
                memcpy(histo_data, histo_data_initial, histo_n * sizeof(double));
            }
            local_hn = histo_n;
            histo_current_algo = a;
            histo_sweep_idx = -1;
            histo_compare_i = -1;
            histo_compare_j = -1;
            histo_swap_i = -1;
            pthread_mutex_unlock(&histo_mutex);

            g_idle_add(idle_refresh_canvas, NULL);
            g_usleep(250000); /* Pause visuelle claire montrant le tableau initial */

            switch (a) {
                case 0: animated_selection_sort(histo_data, local_hn); break;
                case 1: animated_insertion_sort(histo_data, local_hn); break;
                case 2: animated_bubble_sort(histo_data, local_hn); break;
                case 3: animated_merge_sort(histo_data, local_hn); break;
                case 4: animated_shell_sort(histo_data, local_hn); break;
                case 5: animated_quick_sort(histo_data, local_hn); break;
            }

            if (!atomic_load(&is_sorting_cancelled)) {
                run_celebratory_sweep(local_hn);
            } else {
                pthread_mutex_lock(&histo_mutex);
                if (histo_data && histo_data_initial && histo_n > 0) {
                    memcpy(histo_data, histo_data_initial, histo_n * sizeof(double));
                }
                histo_compare_i = -1;
                histo_compare_j = -1;
                histo_swap_i = -1;
                histo_sweep_idx = -1;
                pthread_mutex_unlock(&histo_mutex);
            }

        } else {
            /* ══════════════════════════════════════════════════════════
               MODE BENCHMARK GRAPHIQUE T(N)
               ══════════════════════════════════════════════════════════ */
            pthread_mutex_lock(&graph_mutex);
            graph_nb_pts[a] = 0; /* Réinitialise pour tracer une courbe continue fraîche */
            pthread_mutex_unlock(&graph_mutex);

            /* Paliers de taille pour tracer une vraie courbe continue T(N) */
            size_t n_steps[5];
            int nb_steps = 1;
            if (tab->n >= 500) {
                nb_steps = 5;
                n_steps[0] = (tab->n >= 2000) ? 100 : tab->n / 5;
                n_steps[1] = tab->n / 4;
                n_steps[2] = tab->n / 2;
                n_steps[3] = (3 * tab->n) / 4;
                n_steps[4] = tab->n;
            } else if (tab->n >= 60) {
                nb_steps = 4;
                n_steps[0] = tab->n / 4;
                n_steps[1] = tab->n / 2;
                n_steps[2] = (3 * tab->n) / 4;
                n_steps[3] = tab->n;
            } else {
                nb_steps = 1;
                n_steps[0] = tab->n;
            }

            double moy_sec = 0.0;
            double t_half_sec = 0.0;
            int has_half = 0;
            int trie = 1;
            int alloc_failed = 0;

            for (int s = 0; s < nb_steps; ++s) {
                if (atomic_load(&is_sorting_cancelled)) break;
                size_t step_n = n_steps[s];

                double somme_sec = 0.0;
                int reps_done = 0;
                for (int r = 0; r < w->reps; ++r) {
                    if (atomic_load(&is_sorting_cancelled)) break;

                    /* Gestion de la pause */
                    while (atomic_load(&is_sorting_paused) && !atomic_load(&is_sorting_cancelled)) {
                        g_usleep(50000); /* 50ms */
                    }
                    if (atomic_load(&is_sorting_cancelled)) break;

                    if (tab->elem_size == 0 || step_n > SIZE_MAX / tab->elem_size) {
                        alloc_failed = 1;
                        break;
                    }
                    void *copie = malloc(step_n * tab->elem_size);
                    if (!copie) {
                        alloc_failed = 1;
                        break;
                    }
                    memcpy(copie, tab->data, step_n * tab->elem_size);

                    gint64 t0 = g_get_monotonic_time();
                    ALGOS[a].fn(copie, step_n, tab->elem_size, cmp);
                    gint64 t1 = g_get_monotonic_time();

                    somme_sec += (double)(t1 - t0) / 1e6;
                    reps_done++;
                    if (s == nb_steps - 1 && r == 0) {
                        trie = is_sorted(copie, step_n, tab->elem_size, cmp);
                    }
                    free(copie);
                }

                if (alloc_failed) {
                    g_idle_add(idle_statut, g_strdup(w->mem_err_msg));
                    break;
                }
                if (atomic_load(&is_sorting_cancelled)) break;

                double step_moy = (reps_done > 0) ? somme_sec / reps_done : 0.0;
                graph_ajouter_point(ALGOS[a].type, step_n, step_moy);

                if (step_n == tab->n / 2) {
                    t_half_sec = step_moy;
                    has_half = 1;
                }

                if (s == nb_steps - 1) {
                    moy_sec = step_moy;
                    pthread_mutex_lock(&graph_mutex);
                    dernieres_durees[a] = moy_sec;
                    pthread_mutex_unlock(&graph_mutex);
                }
            }

            if (alloc_failed || atomic_load(&is_sorting_cancelled)) {
                if (alloc_failed) continue;
                break;
            }

            /* Passe instrumentée SÉPARÉE (jamais incluse dans le chronométrage) */
            SortStats stats = {0, 0};
            int has_stats = 0;
            if (!atomic_load(&is_sorting_cancelled) && tab->elem_size > 0 && tab->n <= SIZE_MAX / tab->elem_size) {
                void *stat_copy = malloc(tab->n * tab->elem_size);
                if (stat_copy) {
                    memcpy(stat_copy, tab->data, tab->n * tab->elem_size);
                    ALGOS[a].fn_stats(stat_copy, tab->n, tab->elem_size, cmp, &stats);
                    free(stat_copy);
                    has_stats = 1;
                }
            }

            ResultatMesure res = {0};
            res.algo = ALGOS[a].type;
            strncpy(res.algo_nom, w->algo_names[a], sizeof(res.algo_nom) - 1);
            res.type = tab->type;
            res.n = tab->n;
            res.ordre = tab->ordre;
            res.temps_sec = moy_sec;
            res.est_trie = trie;
            res.repetitions = w->reps;
            res.comparisons = stats.comparisons;
            res.assignments = stats.assignments;
            res.has_stats = has_stats;
            res.ratio_t2n_tn = (has_half && t_half_sec > 1e-9) ? (moy_sec / t_half_sec) : 0.0;
            donnees_ajouter_resultat(res);
        }

        effectues++;
        double *frac = g_new(double, 1);
        *frac = (double)effectues / (double)total_algos;
        g_idle_add(idle_progression, frac);
    }

    if (!atomic_load(&app_closing)) {
        g_idle_add(idle_termine, NULL);
    }
    free(w);
    return NULL;
}

static void lancer_tris_direct(int algos_a_lancer[6]) {
    const TableauMaitre *tab = donnees_get_tableau_maitre();
    if (!tab || tab->n == 0 || !tab->data) {
        if (lbl_lancer_status) {
            gtk_widget_remove_css_class(lbl_lancer_status, "status-ok");
            gtk_widget_add_css_class(lbl_lancer_status, "status-warn");
            gtk_label_set_text(GTK_LABEL(lbl_lancer_status), t(STR_TRILAB_NEED_GEN));
        }
        return;
    }

    if (worker_thread_started) {
        atomic_store(&is_sorting_cancelled, true);
        atomic_store(&is_sorting_paused, false);
        join_worker_if_started();
    }

    if (tab->n > 50000) {
        for (int a = 0; a < 6; ++a) {
            if (algos_a_lancer[a] && ALGOS[a].is_n2) {
                if (lbl_lancer_status) {
                    gtk_widget_remove_css_class(lbl_lancer_status, "status-ok");
                    gtk_widget_add_css_class(lbl_lancer_status, "status-warn");
                    gtk_label_set_text(GTK_LABEL(lbl_lancer_status), t(STR_STATUS_WARN_SLOW));
                }
            }
        }
    }

    if (current_view_mode == VIEW_MODE_HISTOGRAM) {
        pthread_mutex_lock(&histo_mutex);
        int need_sync = (!histo_data || histo_n == 0);
        pthread_mutex_unlock(&histo_mutex);
        if (need_sync) {
            sync_histo_data_from_master();
        }
    }

    WorkTri *w = (WorkTri *)calloc(1, sizeof(WorkTri));
    if (!w) {
        if (lbl_lancer_status) gtk_label_set_text(GTK_LABEL(lbl_lancer_status), t(STR_STATUS_MEM_ERR));
        return;
    }
    w->tab = *tab;
    w->reps = spin_rep ? gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(spin_rep)) : 2;
    w->mode = current_view_mode;
    memcpy(w->algos, algos_a_lancer, sizeof(int) * 6);
    for (int a = 0; a < 6; ++a) {
        snprintf(w->algo_names[a], sizeof(w->algo_names[a]), "%s", t(ALGOS[a].str_id));
    }
    snprintf(w->mem_err_msg, sizeof(w->mem_err_msg), "%s", t(STR_STATUS_MEM_ERR));

    atomic_store(&is_sorting_active, 1);
    atomic_store(&is_sorting_cancelled, false);
    atomic_store(&is_sorting_paused, false);
    sort_start_time = g_get_monotonic_time();

    if (btn_generer) gtk_widget_set_sensitive(btn_generer, FALSE);
    if (btn_manual_apply) gtk_widget_set_sensitive(btn_manual_apply, FALSE);
    if (btn_lancer_all) gtk_widget_set_sensitive(btn_lancer_all, FALSE);
    for (int a = 0; a < 6; ++a) {
        if (btn_algo_solos[a]) gtk_widget_set_sensitive(btn_algo_solos[a], FALSE);
    }
    if (btn_stop) {
        gtk_widget_set_sensitive(btn_stop, TRUE);
        gtk_button_set_label(GTK_BUTTON(btn_stop), t(STR_BTN_STOP));
    }
    if (btn_cancel) gtk_widget_set_sensitive(btn_cancel, TRUE);

    if (prog_bar) gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(prog_bar), 0.0);

    if (anim_timer_id != 0) {
        g_source_remove(anim_timer_id);
        anim_timer_id = 0;
    }
    anim_timer_id = g_timeout_add(30, on_anim_tick, NULL);

    if (pthread_create(&worker_thread, NULL, thread_tri_worker, w) == 0) {
        worker_thread_started = 1;
    } else {
        free(w);
        atomic_store(&is_sorting_active, 0);
        if (btn_generer) gtk_widget_set_sensitive(btn_generer, TRUE);
        if (btn_manual_apply) gtk_widget_set_sensitive(btn_manual_apply, TRUE);
        if (btn_lancer_all) gtk_widget_set_sensitive(btn_lancer_all, TRUE);
        for (int a = 0; a < 6; ++a) {
            if (btn_algo_solos[a]) gtk_widget_set_sensitive(btn_algo_solos[a], TRUE);
        }
        if (btn_stop) gtk_widget_set_sensitive(btn_stop, FALSE);
        if (btn_cancel) gtk_widget_set_sensitive(btn_cancel, FALSE);
    }
}

typedef struct {
    int algos[6];
    GtkWidget *dialog;
    GtkWidget *chk_ignore;
} N2WarnCtx;

static void format_duration_est(double sec, char *buf, size_t sz) {
    if (sec < 60.0) {
        snprintf(buf, sz, "~%.0f s", sec < 1.0 ? 1.0 : sec);
    } else if (sec < 3600.0) {
        snprintf(buf, sz, "~%.1f min", sec / 60.0);
    } else if (sec < 86400.0) {
        snprintf(buf, sz, "~%.1f h", sec / 3600.0);
    } else {
        snprintf(buf, sz, "~%.1f j", sec / 86400.0);
    }
}

static void on_n2_warn_cancel(GtkButton *b, gpointer ud) {
    (void)b;
    N2WarnCtx *ctx = (N2WarnCtx*)ud;
    if (ctx->dialog) gtk_window_destroy(GTK_WINDOW(ctx->dialog));
    g_free(ctx);
}

static void on_n2_warn_continue(GtkButton *b, gpointer ud) {
    (void)b;
    N2WarnCtx *ctx = (N2WarnCtx*)ud;
    int algos[6];
    memcpy(algos, ctx->algos, sizeof(algos));
    gboolean ignore_n2 = ctx->chk_ignore ? gtk_check_button_get_active(GTK_CHECK_BUTTON(ctx->chk_ignore)) : TRUE;
    if (ctx->dialog) gtk_window_destroy(GTK_WINDOW(ctx->dialog));
    g_free(ctx);

    if (ignore_n2) {
        int remaining = 0;
        for (int a = 0; a < 6; ++a) {
            if (ALGOS[a].is_n2) algos[a] = 0;
            if (algos[a]) remaining++;
        }
        if (remaining == 0) {
            if (lbl_lancer_status) {
                gtk_widget_remove_css_class(lbl_lancer_status, "status-ok");
                gtk_widget_add_css_class(lbl_lancer_status, "status-warn");
                gtk_label_set_text(GTK_LABEL(lbl_lancer_status), t(STR_STATUS_N2_SKIPPED_ALL));
            }
            return;
        }
    }
    lancer_tris_direct(algos);
}

static void lancer_tris_configuration(int algos_a_lancer[6]) {
    const TableauMaitre *tab = donnees_get_tableau_maitre();
    if (!tab || tab->n == 0 || !tab->data) {
        lancer_tris_direct(algos_a_lancer);
        return;
    }

    int nb_n2 = 0;
    for (int a = 0; a < 6; ++a) {
        if (algos_a_lancer[a] && ALGOS[a].is_n2) nb_n2++;
    }

    if (current_view_mode != VIEW_MODE_HISTOGRAM && tab->n > 100000 && nb_n2 > 0) {
        int reps = spin_rep ? gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(spin_rep)) : 2;
        double ratio = (double)tab->n / 10000.0;
        double est_sec = ratio * ratio * 0.08 * (double)nb_n2 * (double)(reps > 0 ? reps : 1);

        char n_fmt[32], est_fmt[32], body_txt[512];
        format_u64_thousands((uint64_t)tab->n, n_fmt, sizeof(n_fmt));
        format_duration_est(est_sec, est_fmt, sizeof(est_fmt));
        snprintf(body_txt, sizeof(body_txt), t(STR_WARN_N2_BODY), n_fmt, est_fmt);

        N2WarnCtx *ctx = g_new0(N2WarnCtx, 1);
        memcpy(ctx->algos, algos_a_lancer, sizeof(ctx->algos));

        GtkWidget *dialog = gtk_window_new();
        gtk_window_set_title(GTK_WINDOW(dialog), t(STR_WARN_N2_TITLE));
        GtkRoot *root = root_main_box ? gtk_widget_get_root(root_main_box) : NULL;
        if (root && GTK_IS_WINDOW(root)) {
            gtk_window_set_transient_for(GTK_WINDOW(dialog), GTK_WINDOW(root));
        }
        gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
        gtk_window_set_destroy_with_parent(GTK_WINDOW(dialog), TRUE);
        gtk_window_set_default_size(GTK_WINDOW(dialog), 460, 210);
        gtk_widget_add_css_class(dialog, "modal-window");
        if (current_theme_dark) gtk_widget_add_css_class(dialog, "theme-dark");
        gtk_widget_set_direction(dialog, (i18n_get_lang() == LANG_AR) ? GTK_TEXT_DIR_RTL : GTK_TEXT_DIR_LTR);

        GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
        gtk_widget_add_css_class(box, "help-dialog");
        if (current_theme_dark) gtk_widget_add_css_class(box, "theme-dark");
        gtk_widget_set_margin_start(box, 18);
        gtk_widget_set_margin_end(box, 18);
        gtk_widget_set_margin_top(box, 16);
        gtk_widget_set_margin_bottom(box, 16);

        GtkWidget *lbl_title = gtk_label_new(t(STR_WARN_N2_TITLE));
        gtk_widget_add_css_class(lbl_title, "section-header");
        gtk_widget_set_halign(lbl_title, GTK_ALIGN_START);

        GtkWidget *lbl_msg = gtk_label_new(body_txt);
        gtk_label_set_wrap(GTK_LABEL(lbl_msg), TRUE);
        gtk_widget_add_css_class(lbl_msg, "help-text");
        gtk_widget_set_halign(lbl_msg, GTK_ALIGN_START);

        GtkWidget *chk_ignore = gtk_check_button_new_with_label(t(STR_WARN_N2_IGNORE_CHK));
        gtk_check_button_set_active(GTK_CHECK_BUTTON(chk_ignore), TRUE);

        GtkWidget *btn_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
        gtk_widget_set_halign(btn_row, GTK_ALIGN_END);
        GtkWidget *btn_cancel_d = gtk_button_new_with_label(t(STR_WARN_N2_CANCEL));
        gtk_widget_add_css_class(btn_cancel_d, "btn-action");
        GtkWidget *btn_cont_d = gtk_button_new_with_label(t(STR_WARN_N2_CONTINUE));
        gtk_widget_add_css_class(btn_cont_d, "btn-lancer");

        ctx->dialog = dialog;
        ctx->chk_ignore = chk_ignore;
        g_signal_connect(btn_cancel_d, "clicked", G_CALLBACK(on_n2_warn_cancel), ctx);
        g_signal_connect(btn_cont_d, "clicked", G_CALLBACK(on_n2_warn_continue), ctx);

        gtk_box_append(GTK_BOX(btn_row), btn_cancel_d);
        gtk_box_append(GTK_BOX(btn_row), btn_cont_d);
        gtk_box_append(GTK_BOX(box), lbl_title);
        gtk_box_append(GTK_BOX(box), lbl_msg);
        gtk_box_append(GTK_BOX(box), chk_ignore);
        gtk_box_append(GTK_BOX(box), btn_row);
        gtk_window_set_child(GTK_WINDOW(dialog), box);
        gtk_window_present(GTK_WINDOW(dialog));
        return;
    }

    lancer_tris_direct(algos_a_lancer);
}

/* Callbacks Stopper & Réinitialiser */
static void on_stop_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!atomic_load(&is_sorting_active)) return;

    if (!atomic_load(&is_sorting_paused)) {
        atomic_store(&is_sorting_paused, true);
        paused_elapsed = g_get_monotonic_time() - sort_start_time;
        if (btn_stop) gtk_button_set_label(GTK_BUTTON(btn_stop), t(STR_BTN_RESUME));
        if (lbl_lancer_status) gtk_label_set_text(GTK_LABEL(lbl_lancer_status), t(STR_STATUS_STOPPED));
    } else {
        atomic_store(&is_sorting_paused, false);
        sort_start_time = g_get_monotonic_time() - paused_elapsed;
        if (btn_stop) gtk_button_set_label(GTK_BUTTON(btn_stop), t(STR_BTN_STOP));
        if (lbl_lancer_status) gtk_label_set_text(GTK_LABEL(lbl_lancer_status), t(STR_STATUS_SORTING));
    }
}

static void on_cancel_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    atomic_store(&is_sorting_cancelled, true);
    atomic_store(&is_sorting_paused, false);
    atomic_store(&is_sorting_active, 0);

    if (anim_timer_id != 0) {
        g_source_remove(anim_timer_id);
        anim_timer_id = 0;
    }

    if (lbl_timer_box) gtk_label_set_text(GTK_LABEL(lbl_timer_box), "⏱ 0,000 s");
    if (prog_bar) gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(prog_bar), 0.0);
    if (lbl_lancer_status) gtk_label_set_text(GTK_LABEL(lbl_lancer_status), t(STR_STATUS_CANCELLED));

    if (btn_generer) gtk_widget_set_sensitive(btn_generer, TRUE);
    if (btn_manual_apply) gtk_widget_set_sensitive(btn_manual_apply, TRUE);
    if (btn_lancer_all) gtk_widget_set_sensitive(btn_lancer_all, TRUE);
    for (int a = 0; a < 6; ++a) {
        if (btn_algo_solos[a]) gtk_widget_set_sensitive(btn_algo_solos[a], TRUE);
    }
    if (btn_stop) {
        gtk_widget_set_sensitive(btn_stop, FALSE);
        gtk_button_set_label(GTK_BUTTON(btn_stop), t(STR_BTN_STOP));
    }
    if (btn_cancel) gtk_widget_set_sensitive(btn_cancel, FALSE);

    gui_trilab_rafraichir_graphique();
}

/* ══════════════════════════════════════════════════════════════════════
   EXPORTATIONS DANS 'export/'
   ══════════════════════════════════════════════════════════════════════ */

static void on_export_csv_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    g_mkdir_with_parents("export", 0755);

    const char *csv_path = "export/trilab_resultats.csv";
    if (sauvegarder_resultats_csv(csv_path)) {
        if (lbl_lancer_status) {
            gtk_label_set_text(GTK_LABEL(lbl_lancer_status), t(STR_TRILAB_EXPORT_CSV_OK));
        }
    }
}

static void on_export_png_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!drawing_area) return;

    g_mkdir_with_parents("export", 0755);

    int W = gtk_widget_get_width(drawing_area);
    int H = gtk_widget_get_height(drawing_area);
    if (W < 200) W = 1000;
    if (H < 200) H = 550;

    cairo_surface_t *surf = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, W, H);
    cairo_t *cr = cairo_create(surf);
    dessiner_graphique(cr, W, H);
    cairo_destroy(cr);

    const char *png_path = "export/trilab_graphique.png";
    export_cairo_png(surf, png_path);
    cairo_surface_destroy(surf);

    if (lbl_lancer_status) {
        gtk_label_set_text(GTK_LABEL(lbl_lancer_status), t(STR_TRILAB_EXPORT_PNG_OK));
    }
}

/* ══════════════════════════════════════════════════════════════════════
   EXPLORATEUR DE DONNÉES
   ══════════════════════════════════════════════════════════════════════ */

static void actualiser_info_structure(const TableauMaitre *tab) {
    if (!lbl_tree_card || !tab || tab->n == 0) return;
    char n_fmt[32], info[256];
    format_u64_thousands((uint64_t)tab->n, n_fmt, sizeof(n_fmt));
    snprintf(info, sizeof(info), "%s | N = %s | %s | %s",
             t(STR_STRUCT_ARRAY), n_fmt, get_localized_type_name(tab->type), get_localized_order_name(tab->ordre));
    gtk_label_set_text(GTK_LABEL(lbl_tree_card), info);
}

static void rebuild_explorer_rows(void) {
    if (!box_explorer_rows) return;

    GtkWidget *child = gtk_widget_get_first_child(box_explorer_rows);
    while (child) {
        GtkWidget *next = gtk_widget_get_next_sibling(child);
        gtk_box_remove(GTK_BOX(box_explorer_rows), child);
        child = next;
    }

    const TableauMaitre *tab = donnees_get_tableau_maitre();
    if (!tab || tab->n == 0 || !tab->data) {
        GtkWidget *empty = gtk_label_new(t(STR_STATUS_READY));
        gtk_widget_add_css_class(empty, "explorer-cell-idx");
        gtk_box_append(GTK_BOX(box_explorer_rows), empty);
        if (lbl_explorer_info) gtk_label_set_text(GTK_LABEL(lbl_explorer_info), "");
        return;
    }

    actualiser_info_structure(tab);

    if (explorer_start >= tab->n) {
        explorer_start = (tab->n > 100) ? tab->n - 100 : 0;
    }

    size_t page = 100;
    size_t end = explorer_start + page;
    if (end > tab->n) end = tab->n;

    int show_sorted = chk_show_sorted
        ? gtk_check_button_get_active(GTK_CHECK_BUTTON(chk_show_sorted)) : 0;

    if (show_sorted) {
        if (tab->n > 1000000) {
            /* Sécurité mémoire pour N massif : tri direct de la tranche affichée */
            if (!explorer_sorted_data) {
                explorer_sorted_data = malloc(page * tab->elem_size);
            }
            if (explorer_sorted_data) {
                size_t slice_count = (end > explorer_start) ? end - explorer_start : 0;
                memcpy(explorer_sorted_data, ((char*)tab->data) + explorer_start * tab->elem_size, slice_count * tab->elem_size);
                CompareFunc cmp = cmp_func_for_type(tab->type);
                tri_rapide(explorer_sorted_data, slice_count, tab->elem_size, cmp);
            }
        } else if (!explorer_sorted_valid || explorer_sorted_data == NULL) {
            if (explorer_sorted_data) { free(explorer_sorted_data); explorer_sorted_data = NULL; }
            explorer_sorted_data = donnees_copier_tableau(tab);
            if (explorer_sorted_data) {
                CompareFunc cmp = cmp_func_for_type(tab->type);
                tri_rapide(explorer_sorted_data, tab->n, tab->elem_size, cmp);
                explorer_sorted_valid = 1;
            }
        }
    }

    void *src = (show_sorted && explorer_sorted_data) ? explorer_sorted_data : tab->data;

    for (size_t i = explorer_start; i < end; ++i) {
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
        gtk_widget_add_css_class(row, "explorer-row");
        gtk_widget_set_hexpand(row, TRUE);

        char idx_str[32], val_str[48];
        snprintf(idx_str, sizeof(idx_str), "[%zu]", i);

        size_t idx = (show_sorted && tab->n > 1000000) ? (i - explorer_start) : i;

        switch (tab->type) {
            case TYPE_INT:    snprintf(val_str, sizeof(val_str), "%d",    ((int*)src)[idx]); break;
            case TYPE_FLOAT:  snprintf(val_str, sizeof(val_str), "%.4f",  ((float*)src)[idx]); break;
            case TYPE_CHAR:   snprintf(val_str, sizeof(val_str), "'%c'",  ((char*)src)[idx]); break;
            case TYPE_DOUBLE: snprintf(val_str, sizeof(val_str), "%.6lf", ((double*)src)[idx]); break;
            default:          snprintf(val_str, sizeof(val_str), "?"); break;
        }

        GtkWidget *l_idx = gtk_label_new(idx_str);
        gtk_widget_add_css_class(l_idx, "explorer-cell-idx");
        gtk_widget_set_size_request(l_idx, 80, -1);
        gtk_widget_set_halign(l_idx, GTK_ALIGN_END);

        GtkWidget *l_val = gtk_label_new(val_str);
        gtk_widget_add_css_class(l_val, "explorer-cell-val");
        if (show_sorted) gtk_widget_add_css_class(l_val, "explorer-cell-sorted");
        gtk_widget_set_hexpand(l_val, TRUE);
        gtk_widget_set_halign(l_val, GTK_ALIGN_START);
        gtk_widget_set_margin_start(l_val, 14);

        gtk_box_append(GTK_BOX(row), l_idx);
        gtk_box_append(GTK_BOX(row), l_val);
        gtk_box_append(GTK_BOX(box_explorer_rows), row);
    }

    if (lbl_explorer_info) {
        char start_fmt[32], end_fmt[32], tot_fmt[32], info[160];
        format_u64_thousands((uint64_t)explorer_start, start_fmt, sizeof(start_fmt));
        format_u64_thousands((uint64_t)(end > 0 ? end - 1 : 0), end_fmt, sizeof(end_fmt));
        format_u64_thousands((uint64_t)tab->n, tot_fmt, sizeof(tot_fmt));
        snprintf(info, sizeof(info), t(STR_TRILAB_INDEX_FMT),
                 start_fmt, end_fmt, tot_fmt);
        gtk_label_set_text(GTK_LABEL(lbl_explorer_info), info);
    }
}

void gui_trilab_rafraichir_explorateur(void) {
    if (explorer_sorted_data) { free(explorer_sorted_data); explorer_sorted_data = NULL; }
    explorer_sorted_valid = 0;
    rebuild_explorer_rows();
}

/* ══════════════════════════════════════════════════════════════════════
   CALLBACKS ET NAVIGATION
   ══════════════════════════════════════════════════════════════════════ */

static gboolean obtenir_taille_selectionnee(size_t *out_n) {
    if (entry_custom_n) {
        const char *txt = gtk_editable_get_text(GTK_EDITABLE(entry_custom_n));
        if (txt) {
            const char *p = txt;
            while (*p && (*p == ' ' || *p == '\t')) p++;
            if (*p != '\0') {
                return val_parse_size_range(txt, 1, 100000000ULL, out_n);
            }
        }
    }
    guint in = dd_nb_val ? gtk_drop_down_get_selected(GTK_DROP_DOWN(dd_nb_val)) : 3;
    if (in < sizeof(TAILLES_PRESETS)/sizeof(TAILLES_PRESETS[0])) {
        *out_n = TAILLES_PRESETS[in];
        return TRUE;
    }
    *out_n = 10000;
    return TRUE;
}

static void update_manual_placeholder(void) {
    if (!entry_manual_vals) return;
    guint it = dd_type_val ? gtk_drop_down_get_selected(GTK_DROP_DOWN(dd_type_val)) : 0;
    StringId ph_id = (it == TYPE_CHAR) ? STR_PH_MANUAL_CHAR
                   : ((it == TYPE_FLOAT || it == TYPE_DOUBLE) ? STR_PH_MANUAL_FLOAT : STR_PH_MANUAL_INT);
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_manual_vals), t(ph_id));
}

static void on_type_val_changed(GtkDropDown *dd, GParamSpec *ps, gpointer ud) {
    (void)dd; (void)ps; (void)ud;
    update_manual_placeholder();
}

static void on_nb_val_changed(GtkDropDown *dd, GParamSpec *ps, gpointer ud) {
    (void)ps; (void)ud;
    if (suppress_size_sync) return;
    guint sel = gtk_drop_down_get_selected(dd);
    if (sel < NB_TAILLES_PRESETS) {
        if (entry_custom_n) gtk_editable_set_text(GTK_EDITABLE(entry_custom_n), "");
    } else if (entry_custom_n) {
        gtk_widget_grab_focus(entry_custom_n);
    }
}

static void on_manual_apply_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (atomic_load(&is_sorting_active)) return;
    if (worker_thread_started) {
        atomic_store(&is_sorting_cancelled, true);
        atomic_store(&is_sorting_paused, false);
        join_worker_if_started();
    }

    guint it = dd_type_val ? gtk_drop_down_get_selected(GTK_DROP_DOWN(dd_type_val)) : 0;
    DataType type = (DataType)it;
    const char *txt = entry_manual_vals ? gtk_editable_get_text(GTK_EDITABLE(entry_manual_vals)) : "";
    char err_buf[128] = {0};
    ManualInputErr err_code = MANUAL_ERR_NONE;

    if (!donnees_saisie_manuelle_ex(type, txt, err_buf, sizeof(err_buf), &err_code)) {
        StringId msg_id = STR_MANUAL_ERR_INVALID;
        if (err_code == MANUAL_ERR_EMPTY) msg_id = STR_MANUAL_ERR_EMPTY;
        else if (err_code == MANUAL_ERR_TOO_FEW) msg_id = STR_MANUAL_ERR_TOO_FEW;
        else if (err_code == MANUAL_ERR_TOO_MANY) msg_id = STR_MANUAL_ERR_TOO_MANY;
        else if (err_code == MANUAL_ERR_MEM) msg_id = STR_STATUS_MEM_ERR;

        if (lbl_gen_status) {
            gtk_widget_remove_css_class(lbl_gen_status, "status-ok");
            gtk_widget_add_css_class(lbl_gen_status, "status-warn");
            gtk_label_set_text(GTK_LABEL(lbl_gen_status), t(msg_id));
        }
        return;
    }

    if (explorer_sorted_data) { free(explorer_sorted_data); explorer_sorted_data = NULL; }
    explorer_sorted_valid = 0;
    explorer_start = 0;

    const TableauMaitre *tab = donnees_get_tableau_maitre();
    size_t n = tab ? tab->n : 0;
    sync_size_controls(n);
    sync_histo_data_from_master();
    gui_trilab_rafraichir_graphique();

    if (lbl_gen_status) {
        gtk_widget_remove_css_class(lbl_gen_status, "status-warn");
        gtk_widget_add_css_class(lbl_gen_status, "status-ok");
        char msg[160];
        snprintf(msg, sizeof(msg), t(STR_MANUAL_OK), n, get_localized_type_name(type));
        gtk_label_set_text(GTK_LABEL(lbl_gen_status), msg);
    }

    if (entry_index) gtk_editable_set_text(GTK_EDITABLE(entry_index), "0");
    rebuild_explorer_rows();
}

static void on_generer_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (atomic_load(&is_sorting_active)) return;
    if (worker_thread_started) {
        atomic_store(&is_sorting_cancelled, true);
        atomic_store(&is_sorting_paused, false);
        join_worker_if_started();
    }

    size_t n = 0;
    if (!obtenir_taille_selectionnee(&n)) {
        if (lbl_gen_status) {
            gtk_widget_remove_css_class(lbl_gen_status, "status-ok");
            gtk_widget_add_css_class(lbl_gen_status, "status-warn");
            gtk_label_set_text(GTK_LABEL(lbl_gen_status), t(STR_ERR_INVALID_SIZE));
        }
        return;
    }

    guint it = dd_type_val ? gtk_drop_down_get_selected(GTK_DROP_DOWN(dd_type_val)) : 0;
    guint io = dd_ordre ? gtk_drop_down_get_selected(GTK_DROP_DOWN(dd_ordre)) : 0;

    DataType  type  = (DataType)it;
    OrdreType ordre = (OrdreType)io;

    if (explorer_sorted_data) { free(explorer_sorted_data); explorer_sorted_data = NULL; }
    explorer_sorted_valid = 0;
    explorer_start = 0;

    if (!donnees_generer(type, n, ordre)) {
        if (lbl_gen_status) {
            gtk_widget_remove_css_class(lbl_gen_status, "status-ok");
            gtk_widget_add_css_class(lbl_gen_status, "status-warn");
            gtk_label_set_text(GTK_LABEL(lbl_gen_status), t(STR_STATUS_MEM_ERR));
        }
        sync_histo_data_from_master();
        gui_trilab_rafraichir_graphique();
        rebuild_explorer_rows();
        return;
    }

    sync_size_controls(n);
    sync_histo_data_from_master();
    gui_trilab_rafraichir_graphique();

    if (lbl_gen_status) {
        gtk_widget_remove_css_class(lbl_gen_status, "status-warn");
        gtk_widget_add_css_class(lbl_gen_status, "status-ok");
        char n_fmt[32], msg[160];
        format_u64_thousands((uint64_t)n, n_fmt, sizeof(n_fmt));
        snprintf(msg, sizeof(msg), t(STR_TRILAB_GEN_STATUS_FMT),
                 n_fmt, get_localized_type_name(type));
        gtk_label_set_text(GTK_LABEL(lbl_gen_status), msg);
    }

    if (entry_index) gtk_editable_set_text(GTK_EDITABLE(entry_index), "0");
    rebuild_explorer_rows();
}

static void on_lancer_all_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    int algos[6] = {0};
    int au_moins_un = 0;
    for (int a = 0; a < 6; ++a) {
        if (chk_algos[a] && gtk_check_button_get_active(GTK_CHECK_BUTTON(chk_algos[a]))) {
            algos[a] = 1;
            au_moins_un = 1;
        }
    }
    if (!au_moins_un) {
        if (lbl_lancer_status) {
            gtk_label_set_text(GTK_LABEL(lbl_lancer_status), t(STR_TRILAB_SELECT_ALGO));
        }
        return;
    }
    lancer_tris_configuration(algos);
}

static void on_lancer_solo_clicked(GtkButton *b, gpointer d) {
    (void)b;
    int algo_idx = GPOINTER_TO_INT(d);
    if (algo_idx >= 0 && algo_idx < 6) {
        int algos[6] = {0};
        algos[algo_idx] = 1;
        lancer_tris_configuration(algos);
    }
}

static void on_nav_go(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!entry_index) return;
    const TableauMaitre *tab = donnees_get_tableau_maitre();
    size_t max_idx = (tab && tab->n > 0) ? (tab->n - 1) : 0;
    const char *txt = gtk_editable_get_text(GTK_EDITABLE(entry_index));
    size_t v = 0;
    if (!val_parse_size_range(txt, 0, max_idx, &v)) {
        if (lbl_explorer_info) gtk_label_set_text(GTK_LABEL(lbl_explorer_info), t(STR_ERR_INVALID_INDEX));
        return;
    }
    explorer_start = v;
    rebuild_explorer_rows();
}

static void on_nav_first(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    explorer_start = 0;
    if (entry_index) gtk_editable_set_text(GTK_EDITABLE(entry_index), "0");
    rebuild_explorer_rows();
}

static void on_nav_prev_10k(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (explorer_start >= 10000) explorer_start -= 10000;
    else explorer_start = 0;
    if (entry_index) {
        char buf[32]; snprintf(buf, sizeof(buf), "%zu", explorer_start);
        gtk_editable_set_text(GTK_EDITABLE(entry_index), buf);
    }
    rebuild_explorer_rows();
}

static void on_nav_prev_100(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (explorer_start >= 100) explorer_start -= 100;
    else explorer_start = 0;
    if (entry_index) {
        char buf[32]; snprintf(buf, sizeof(buf), "%zu", explorer_start);
        gtk_editable_set_text(GTK_EDITABLE(entry_index), buf);
    }
    rebuild_explorer_rows();
}

static void on_nav_next_100(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    const TableauMaitre *tab = donnees_get_tableau_maitre();
    if (!tab) return;
    if (explorer_start + 100 < tab->n) explorer_start += 100;
    if (entry_index) {
        char buf[32]; snprintf(buf, sizeof(buf), "%zu", explorer_start);
        gtk_editable_set_text(GTK_EDITABLE(entry_index), buf);
    }
    rebuild_explorer_rows();
}

static void on_nav_next_10k(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    const TableauMaitre *tab = donnees_get_tableau_maitre();
    if (!tab) return;
    if (explorer_start + 10000 < tab->n) explorer_start += 10000;
    else if (tab->n > 100) explorer_start = tab->n - 100;
    if (entry_index) {
        char buf[32]; snprintf(buf, sizeof(buf), "%zu", explorer_start);
        gtk_editable_set_text(GTK_EDITABLE(entry_index), buf);
    }
    rebuild_explorer_rows();
}

static void on_nav_last(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    const TableauMaitre *tab = donnees_get_tableau_maitre();
    if (!tab) return;
    explorer_start = (tab->n > 100) ? tab->n - 100 : 0;
    if (entry_index) {
        char buf[32]; snprintf(buf, sizeof(buf), "%zu", explorer_start);
        gtk_editable_set_text(GTK_EDITABLE(entry_index), buf);
    }
    rebuild_explorer_rows();
}

static void on_chk_sorted_toggled(GtkCheckButton *c, gpointer d) {
    (void)c; (void)d;
    if (explorer_sorted_data) { free(explorer_sorted_data); explorer_sorted_data = NULL; }
    explorer_sorted_valid = 0;
    rebuild_explorer_rows();
}

/* ══════════════════════════════════════════════════════════════════════
   MANUEL / DIALOGUE D'AIDE
   ══════════════════════════════════════════════════════════════════════ */

void gui_trilab_afficher_aide(GtkWindow *parent) {
    GtkTextDirection dir = (i18n_get_lang() == LANG_AR) ? GTK_TEXT_DIR_RTL : GTK_TEXT_DIR_LTR;

    GtkWidget *dialog = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(dialog), t(STR_HELP_TITLE));
    if (parent) gtk_window_set_transient_for(GTK_WINDOW(dialog), parent);
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_destroy_with_parent(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_default_size(GTK_WINDOW(dialog), 780, 560);
    gtk_widget_add_css_class(dialog, "modal-window");
    if (current_theme_dark) gtk_widget_add_css_class(dialog, "theme-dark");
    gtk_widget_set_direction(dialog, dir);

    GtkWidget *hdr_bar = gtk_header_bar_new();
    gtk_header_bar_set_show_title_buttons(GTK_HEADER_BAR(hdr_bar), FALSE);
    GtkWidget *hdr_title = gtk_label_new(t(STR_HELP_TITLE));
    gtk_widget_add_css_class(hdr_title, "app-name");
    gtk_header_bar_set_title_widget(GTK_HEADER_BAR(hdr_bar), hdr_title);
    GtkWidget *hdr_close = gtk_button_new_with_label("✕");
    gtk_widget_add_css_class(hdr_close, "win-btn");
    gtk_widget_add_css_class(hdr_close, "win-btn-close");
    g_signal_connect_swapped(hdr_close, "clicked", G_CALLBACK(gtk_window_destroy), dialog);
    gtk_header_bar_pack_end(GTK_HEADER_BAR(hdr_bar), hdr_close);
    gtk_window_set_titlebar(GTK_WINDOW(dialog), hdr_bar);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_add_css_class(box, "help-dialog");
    if (current_theme_dark) gtk_widget_add_css_class(box, "theme-dark");
    gtk_widget_set_margin_start(box, 18);
    gtk_widget_set_margin_end(box, 18);
    gtk_widget_set_margin_top(box, 16);
    gtk_widget_set_margin_bottom(box, 16);

    GtkWidget *title_lbl = gtk_label_new(NULL);
    char t_markup[256];
    snprintf(t_markup, sizeof(t_markup), "<span size='larger' weight='bold' color='%s'>%s</span>",
             current_theme_dark ? "#4DA3FF" : "#007AFF", t(STR_HELP_TITLE));
    gtk_label_set_markup(GTK_LABEL(title_lbl), t_markup);
    gtk_widget_set_halign(title_lbl, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(box), title_lbl);

    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_vexpand(scrolled, TRUE);

    GtkWidget *body_lbl = gtk_label_new(NULL);
    GError *err = NULL;
    char *parsed_text = NULL;
    if (pango_parse_markup(t(STR_HELP_BODY), -1, 0, NULL, &parsed_text, NULL, &err)) {
        gtk_label_set_markup(GTK_LABEL(body_lbl), t(STR_HELP_BODY));
        g_free(parsed_text);
    } else {
        gtk_label_set_text(GTK_LABEL(body_lbl), t(STR_HELP_BODY));
        if (err) g_error_free(err);
    }
    gtk_label_set_wrap(GTK_LABEL(body_lbl), TRUE);
    gtk_widget_add_css_class(body_lbl, "help-text");
    gtk_widget_set_halign(body_lbl, GTK_ALIGN_START);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), body_lbl);
    gtk_box_append(GTK_BOX(box), scrolled);

    GtkWidget *btn_close = gtk_button_new_with_label(t(STR_BTN_CLOSE));
    gtk_widget_add_css_class(btn_close, "btn-action");
    gtk_widget_set_halign(btn_close, GTK_ALIGN_END);
    g_signal_connect_swapped(btn_close, "clicked", G_CALLBACK(gtk_window_destroy), dialog);
    gtk_box_append(GTK_BOX(box), btn_close);

    gtk_window_set_child(GTK_WINDOW(dialog), box);
    gtk_window_present(GTK_WINDOW(dialog));
}

/* ══════════════════════════════════════════════════════════════════════
   LOCALISATION DYNAMIQUE INTÉGRALE
   ══════════════════════════════════════════════════════════════════════ */

void gui_trilab_changer_langue(LangId lang) {
    i18n_set_lang(lang);

    /* En-têtes */
    if (lbl_sec1) gtk_label_set_text(GTK_LABEL(lbl_sec1), t(STR_SEC_PREPARE));
    if (lbl_type_t) gtk_label_set_text(GTK_LABEL(lbl_type_t), t(STR_LBL_TYPE));
    if (lbl_size_t) gtk_label_set_text(GTK_LABEL(lbl_size_t), t(STR_LBL_SIZE));
    if (lbl_order_t) gtk_label_set_text(GTK_LABEL(lbl_order_t), t(STR_LBL_ORDER));
    if (btn_generer) gtk_button_set_label(GTK_BUTTON(btn_generer), t(STR_BTN_GENERATE));
    if (lbl_manual_t) gtk_label_set_text(GTK_LABEL(lbl_manual_t), t(STR_LBL_MANUAL_INPUT));
    if (btn_manual_apply) gtk_button_set_label(GTK_BUTTON(btn_manual_apply), t(STR_BTN_MANUAL_APPLY));
    update_manual_placeholder();

    if (lbl_sec2) gtk_label_set_text(GTK_LABEL(lbl_sec2), t(STR_SEC_CHOOSE));
    for (int a = 0; a < 6; ++a) {
        if (lbl_algo_names[a]) gtk_label_set_text(GTK_LABEL(lbl_algo_names[a]), t(ALGOS[a].str_id));
        if (btn_algo_solos[a]) gtk_button_set_label(GTK_BUTTON(btn_algo_solos[a]), t(STR_BTN_RUN_SINGLE));
    }
    if (lbl_rep_t) gtk_label_set_text(GTK_LABEL(lbl_rep_t), t(STR_LBL_REPETITIONS));
    if (btn_lancer_all) gtk_button_set_label(GTK_BUTTON(btn_lancer_all), t(STR_BTN_RUN));
    if (btn_stop && !is_sorting_paused) gtk_button_set_label(GTK_BUTTON(btn_stop), t(STR_BTN_STOP));
    if (btn_cancel) gtk_button_set_label(GTK_BUTTON(btn_cancel), t(STR_BTN_CANCEL));

    if (lbl_sec3) gtk_label_set_text(GTK_LABEL(lbl_sec3), t(STR_SEC_COMPARE));
    if (lbl_echelle_t) gtk_label_set_text(GTK_LABEL(lbl_echelle_t), t(STR_LBL_SCALE));
    if (chk_theoretical) gtk_check_button_set_label(GTK_CHECK_BUTTON(chk_theoretical), t(STR_CHK_THEORETICAL));
    if (btn_export_csv) gtk_button_set_label(GTK_BUTTON(btn_export_csv), t(STR_BTN_EXPORT_CSV));
    if (btn_export_png) gtk_button_set_label(GTK_BUTTON(btn_export_png), t(STR_BTN_EXPORT_PNG));
    if (btn_mode_graph) gtk_button_set_label(GTK_BUTTON(btn_mode_graph), t(STR_MODE_PERF_GRAPH));
    if (btn_mode_histo) gtk_button_set_label(GTK_BUTTON(btn_mode_histo), t(STR_MODE_SOUND_HISTO));
    sync_sound_toggle_button();
    if (lbl_hint) {
        if (current_view_mode == VIEW_MODE_HISTOGRAM)
            gtk_label_set_text(GTK_LABEL(lbl_hint), t(STR_HISTO_HINT));
        else
            gtk_label_set_text(GTK_LABEL(lbl_hint), t(STR_GRAPH_HINT));
    }

    /* Tableau des résultats */
    if (th_algo_lbl)    gtk_label_set_text(GTK_LABEL(th_algo_lbl),    t(STR_TH_ALGO));
    if (th_n_lbl)       gtk_label_set_text(GTK_LABEL(th_n_lbl),       t(STR_TH_SIZE));
    if (th_ord_lbl)     gtk_label_set_text(GTK_LABEL(th_ord_lbl),     t(STR_TH_ORDER));
    if (th_time_lbl)    gtk_label_set_text(GTK_LABEL(th_time_lbl),    t(STR_TH_TIME));
    if (th_ratio_lbl)   gtk_label_set_text(GTK_LABEL(th_ratio_lbl),   t(STR_TH_RATIO));
    if (th_comps_lbl)   gtk_label_set_text(GTK_LABEL(th_comps_lbl),   t(STR_TH_COMPS));
    if (th_assigns_lbl) gtk_label_set_text(GTK_LABEL(th_assigns_lbl), t(STR_TH_ASSIGNS));
    if (th_stat_lbl)    gtk_label_set_text(GTK_LABEL(th_stat_lbl),    t(STR_TH_STATUS));

    /* Explorateur */
    if (lbl_sec4) gtk_label_set_text(GTK_LABEL(lbl_sec4), t(STR_SEC_EXPLORE));
    if (lbl_explore_subtitle) gtk_label_set_text(GTK_LABEL(lbl_explore_subtitle), t(STR_EXPLORE_SUBTITLE));
    if (lbl_start_idx_t) gtk_label_set_text(GTK_LABEL(lbl_start_idx_t), t(STR_LBL_START_INDEX));
    if (btn_go) gtk_button_set_label(GTK_BUTTON(btn_go), t(STR_BTN_GO));
    if (chk_show_sorted) gtk_check_button_set_label(GTK_CHECK_BUTTON(chk_show_sorted), t(STR_CHK_SHOW_SORTED));
    if (l_col_i) gtk_label_set_text(GTK_LABEL(l_col_i), t(STR_COL_INDEX));
    if (l_col_v) gtk_label_set_text(GTK_LABEL(l_col_v), t(STR_COL_VALUE));

    if (btn_nav_first) gtk_button_set_label(GTK_BUTTON(btn_nav_first), t(STR_BTN_FIRST));
    if (btn_nav_p10k)  gtk_button_set_label(GTK_BUTTON(btn_nav_p10k),  t(STR_BTN_PREV_10K));
    if (btn_nav_p100)  gtk_button_set_label(GTK_BUTTON(btn_nav_p100),  t(STR_BTN_PREV_100));
    if (btn_nav_n100)  gtk_button_set_label(GTK_BUTTON(btn_nav_n100),  t(STR_BTN_NEXT_100));
    if (btn_nav_n10k)  gtk_button_set_label(GTK_BUTTON(btn_nav_n10k),  t(STR_BTN_NEXT_10K));
    if (btn_nav_last)  gtk_button_set_label(GTK_BUTTON(btn_nav_last),  t(STR_BTN_LAST));

    /* Menus déroulants dynamiques */
    if (dd_type_val) {
        guint sel = gtk_drop_down_get_selected(GTK_DROP_DOWN(dd_type_val));
        const char **opts = (lang == LANG_AR) ? tp_opts_ar : ((lang == LANG_EN) ? tp_opts_en : tp_opts_fr);
        gtk_drop_down_set_model(GTK_DROP_DOWN(dd_type_val), G_LIST_MODEL(gtk_string_list_new(opts)));
        gtk_drop_down_set_selected(GTK_DROP_DOWN(dd_type_val), sel);
    }
    if (dd_nb_val) {
        suppress_size_sync = TRUE;
        guint sel = gtk_drop_down_get_selected(GTK_DROP_DOWN(dd_nb_val));
        const char *sz_opts[14];
        sz_opts[0] = t(STR_TRILAB_SIZE_30_VIS);
        sz_opts[1] = t(STR_TRILAB_SIZE_60_VIS);
        for (size_t i = 2; i < NB_TAILLES_PRESETS; ++i) sz_opts[i] = TAILLES_LABELS[i];
        sz_opts[NB_TAILLES_PRESETS] = t(STR_SIZE_CUSTOM);
        sz_opts[NB_TAILLES_PRESETS + 1] = NULL;
        gtk_drop_down_set_model(GTK_DROP_DOWN(dd_nb_val), G_LIST_MODEL(gtk_string_list_new(sz_opts)));
        gtk_drop_down_set_selected(GTK_DROP_DOWN(dd_nb_val), sel);
        suppress_size_sync = FALSE;
    }
    if (dd_ordre) {
        guint sel = gtk_drop_down_get_selected(GTK_DROP_DOWN(dd_ordre));
        const char **opts = (lang == LANG_AR) ? ord_opts_ar : ((lang == LANG_EN) ? ord_opts_en : ord_opts_fr);
        gtk_drop_down_set_model(GTK_DROP_DOWN(dd_ordre), G_LIST_MODEL(gtk_string_list_new(opts)));
        gtk_drop_down_set_selected(GTK_DROP_DOWN(dd_ordre), sel);
    }
    if (dd_echelle) {
        guint sel = gtk_drop_down_get_selected(GTK_DROP_DOWN(dd_echelle));
        const char *opts[] = { t(STR_SCALE_LINEAR), t(STR_SCALE_LOG_Y), t(STR_SCALE_LOG_LOG), NULL };
        gtk_drop_down_set_model(GTK_DROP_DOWN(dd_echelle), G_LIST_MODEL(gtk_string_list_new(opts)));
        gtk_drop_down_set_selected(GTK_DROP_DOWN(dd_echelle), sel);
    }
    if (dd_sound_timbre) {
        guint sel = gtk_drop_down_get_selected(GTK_DROP_DOWN(dd_sound_timbre));
        const char *opts[] = { t(STR_TRILAB_TIMBRE_MARIMBA), t(STR_TRILAB_TIMBRE_SYNTH), t(STR_TRILAB_TIMBRE_BELLS), t(STR_TRILAB_TIMBRE_PIANO), NULL };
        gtk_drop_down_set_model(GTK_DROP_DOWN(dd_sound_timbre), G_LIST_MODEL(gtk_string_list_new(opts)));
        gtk_drop_down_set_selected(GTK_DROP_DOWN(dd_sound_timbre), sel);
    }
    if (dd_anim_speed) {
        guint sel = gtk_drop_down_get_selected(GTK_DROP_DOWN(dd_anim_speed));
        const char *opts[] = { t(STR_TRILAB_SPD_1X), t(STR_TRILAB_SPD_2X), t(STR_TRILAB_SPD_5X), t(STR_TRILAB_SPD_10X), NULL };
        gtk_drop_down_set_model(GTK_DROP_DOWN(dd_anim_speed), G_LIST_MODEL(gtk_string_list_new(opts)));
        gtk_drop_down_set_selected(GTK_DROP_DOWN(dd_anim_speed), sel);
    }

    if (entry_custom_n) {
        gtk_entry_set_placeholder_text(GTK_ENTRY(entry_custom_n), t(STR_PH_CUSTOM_N));
    }

    const TableauMaitre *cur_tab = donnees_get_tableau_maitre();
    if (cur_tab) {
        actualiser_info_structure(cur_tab);
        if (lbl_gen_status && cur_tab->n > 0) {
            char n_fmt[32], msg[160];
            format_u64_thousands((uint64_t)cur_tab->n, n_fmt, sizeof(n_fmt));
            snprintf(msg, sizeof(msg), t(STR_TRILAB_GEN_STATUS_FMT),
                     n_fmt, get_localized_type_name(cur_tab->type));
            gtk_label_set_text(GTK_LABEL(lbl_gen_status), msg);
        }
    }

    gui_trilab_rafraichir_graphique();
    rebuild_explorer_rows();
    actualiser_badges_horizontaux();
    actualiser_liste_resultats();
}

/* ══════════════════════════════════════════════════════════════════════
   CONSTRUCTION DES PANNEAUX
   ══════════════════════════════════════════════════════════════════════ */

/* Volet Gauche : Préparation & Choix des tris */
static GtkWidget* build_panel_left(void) {
    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_add_css_class(scrolled, "panel-left");

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_margin_start(vbox, 12);
    gtk_widget_set_margin_end(vbox, 12);
    gtk_widget_set_margin_top(vbox, 10);
    gtk_widget_set_margin_bottom(vbox, 14);

    /* Carte 01 */
    GtkWidget *card1 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(card1, "macos-card");

    lbl_sec1 = gtk_label_new(t(STR_SEC_PREPARE));
    gtk_widget_add_css_class(lbl_sec1, "section-header");
    gtk_widget_set_halign(lbl_sec1, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(card1), lbl_sec1);

    lbl_type_t = gtk_label_new(t(STR_LBL_TYPE));
    gtk_widget_add_css_class(lbl_type_t, "field-label");
    gtk_widget_set_halign(lbl_type_t, GTK_ALIGN_START);

    dd_type_val = gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(tp_opts_fr)), NULL);
    g_signal_connect(dd_type_val, "notify::selected", G_CALLBACK(on_type_val_changed), NULL);

    lbl_size_t = gtk_label_new(t(STR_LBL_SIZE));
    gtk_widget_add_css_class(lbl_size_t, "field-label");
    gtk_widget_set_halign(lbl_size_t, GTK_ALIGN_START);

    const char *sz_opts[14];
    sz_opts[0] = t(STR_TRILAB_SIZE_30_VIS);
    sz_opts[1] = t(STR_TRILAB_SIZE_60_VIS);
    for (size_t i = 2; i < NB_TAILLES_PRESETS; ++i) sz_opts[i] = TAILLES_LABELS[i];
    sz_opts[NB_TAILLES_PRESETS] = t(STR_SIZE_CUSTOM);
    sz_opts[NB_TAILLES_PRESETS + 1] = NULL;
    dd_nb_val = gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(sz_opts)), NULL);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(dd_nb_val), 5); /* 10 000 */
    g_signal_connect(dd_nb_val, "notify::selected", G_CALLBACK(on_nb_val_changed), NULL);

    entry_custom_n = gtk_entry_new();
    gtk_editable_set_text(GTK_EDITABLE(entry_custom_n), "");
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_custom_n), t(STR_PH_CUSTOM_N));
    gtk_widget_set_margin_top(entry_custom_n, 4);

    lbl_order_t = gtk_label_new(t(STR_LBL_ORDER));
    gtk_widget_add_css_class(lbl_order_t, "field-label");
    gtk_widget_set_halign(lbl_order_t, GTK_ALIGN_START);

    dd_ordre = gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(ord_opts_fr)), NULL);

    btn_generer = gtk_button_new_with_label(t(STR_BTN_GENERATE));
    gtk_widget_add_css_class(btn_generer, "btn-generer");
    gtk_widget_set_margin_top(btn_generer, 10);
    g_signal_connect(btn_generer, "clicked", G_CALLBACK(on_generer_clicked), NULL);

    /* Saisie manuelle TP1 (10 à 30 valeurs) */
    lbl_manual_t = gtk_label_new(t(STR_LBL_MANUAL_INPUT));
    gtk_widget_add_css_class(lbl_manual_t, "field-label");
    gtk_widget_set_halign(lbl_manual_t, GTK_ALIGN_START);
    gtk_widget_set_margin_top(lbl_manual_t, 8);

    entry_manual_vals = gtk_entry_new();
    update_manual_placeholder();
    gtk_widget_set_margin_top(entry_manual_vals, 2);

    btn_manual_apply = gtk_button_new_with_label(t(STR_BTN_MANUAL_APPLY));
    gtk_widget_add_css_class(btn_manual_apply, "btn-action");
    gtk_widget_set_margin_top(btn_manual_apply, 4);
    g_signal_connect(btn_manual_apply, "clicked", G_CALLBACK(on_manual_apply_clicked), NULL);

    char init_gen_msg[128];
    snprintf(init_gen_msg, sizeof(init_gen_msg), t(STR_TRILAB_GEN_STATUS_FMT), "10 000", get_localized_type_name(TYPE_INT));
    lbl_gen_status = gtk_label_new(init_gen_msg);
    gtk_widget_add_css_class(lbl_gen_status, "status-badge");
    gtk_widget_add_css_class(lbl_gen_status, "status-ok");
    gtk_widget_set_halign(lbl_gen_status, GTK_ALIGN_START);
    gtk_widget_set_margin_top(lbl_gen_status, 6);

    gtk_box_append(GTK_BOX(card1), lbl_type_t);
    gtk_box_append(GTK_BOX(card1), dd_type_val);
    gtk_box_append(GTK_BOX(card1), lbl_size_t);
    gtk_box_append(GTK_BOX(card1), dd_nb_val);
    gtk_box_append(GTK_BOX(card1), entry_custom_n);
    gtk_box_append(GTK_BOX(card1), lbl_order_t);
    gtk_box_append(GTK_BOX(card1), dd_ordre);
    gtk_box_append(GTK_BOX(card1), btn_generer);
    gtk_box_append(GTK_BOX(card1), lbl_manual_t);
    gtk_box_append(GTK_BOX(card1), entry_manual_vals);
    gtk_box_append(GTK_BOX(card1), btn_manual_apply);
    gtk_box_append(GTK_BOX(card1), lbl_gen_status);
    gtk_box_append(GTK_BOX(vbox), card1);

    /* Carte 02 : Choix & Exécution des Tris (Mode Tableau) */
    card_sort_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(card_sort_box, "macos-card");

    lbl_sec2 = gtk_label_new(t(STR_SEC_CHOOSE));
    gtk_widget_add_css_class(lbl_sec2, "section-header");
    gtk_widget_set_halign(lbl_sec2, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(card_sort_box), lbl_sec2);

    for (int a = 0; a < 6; ++a) {
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
        gtk_widget_add_css_class(row, "algo-card");

        chk_algos[a] = gtk_check_button_new();
        gtk_check_button_set_active(GTK_CHECK_BUTTON(chk_algos[a]), TRUE);

        lbl_algo_names[a] = gtk_label_new(t(ALGOS[a].str_id));
        gtk_widget_set_hexpand(lbl_algo_names[a], TRUE);
        gtk_widget_set_halign(lbl_algo_names[a], GTK_ALIGN_START);

        GtkWidget *lbl_comp = gtk_label_new(t(ALGOS[a].comp_id));
        gtk_widget_add_css_class(lbl_comp, "algo-badge-complexity");
        if (ALGOS[a].is_n2) gtk_widget_add_css_class(lbl_comp, "comp-n2");
        else gtk_widget_add_css_class(lbl_comp, "comp-nlogn");

        btn_algo_solos[a] = gtk_button_new_with_label(t(STR_BTN_RUN_SINGLE));
        gtk_widget_add_css_class(btn_algo_solos[a], "btn-algo-solo");
        g_signal_connect(btn_algo_solos[a], "clicked", G_CALLBACK(on_lancer_solo_clicked), GINT_TO_POINTER(a));

        gtk_box_append(GTK_BOX(row), chk_algos[a]);
        gtk_box_append(GTK_BOX(row), lbl_algo_names[a]);
        gtk_box_append(GTK_BOX(row), lbl_comp);
        gtk_box_append(GTK_BOX(row), btn_algo_solos[a]);

        gtk_box_append(GTK_BOX(card_sort_box), row);
    }

    GtkWidget *box_rep = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_top(box_rep, 8);
    lbl_rep_t = gtk_label_new(t(STR_LBL_REPETITIONS));
    gtk_widget_add_css_class(lbl_rep_t, "field-label");

    spin_rep = gtk_spin_button_new_with_range(1, 10, 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin_rep), 2);
    gtk_box_append(GTK_BOX(box_rep), lbl_rep_t);
    gtk_box_append(GTK_BOX(box_rep), spin_rep);
    gtk_box_append(GTK_BOX(card_sort_box), box_rep);

    /* Bouton Lancer haute visibilité */
    btn_lancer_all = gtk_button_new_with_label(t(STR_BTN_RUN));
    gtk_widget_add_css_class(btn_lancer_all, "btn-lancer");
    gtk_widget_set_margin_top(btn_lancer_all, 10);
    g_signal_connect(btn_lancer_all, "clicked", G_CALLBACK(on_lancer_all_clicked), NULL);
    gtk_box_append(GTK_BOX(card_sort_box), btn_lancer_all);

    /* Boutons de contrôle (Stopper & Réinitialiser) */
    GtkWidget *box_ctrl = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_margin_top(box_ctrl, 6);

    btn_stop = gtk_button_new_with_label(t(STR_BTN_STOP));
    gtk_widget_add_css_class(btn_stop, "btn-stop");
    gtk_widget_set_hexpand(btn_stop, TRUE);
    gtk_widget_set_sensitive(btn_stop, FALSE);
    g_signal_connect(btn_stop, "clicked", G_CALLBACK(on_stop_clicked), NULL);

    btn_cancel = gtk_button_new_with_label(t(STR_BTN_CANCEL));
    gtk_widget_add_css_class(btn_cancel, "btn-cancel");
    gtk_widget_set_hexpand(btn_cancel, TRUE);
    gtk_widget_set_sensitive(btn_cancel, FALSE);
    g_signal_connect(btn_cancel, "clicked", G_CALLBACK(on_cancel_clicked), NULL);

    gtk_box_append(GTK_BOX(box_ctrl), btn_stop);
    gtk_box_append(GTK_BOX(box_ctrl), btn_cancel);
    gtk_box_append(GTK_BOX(card_sort_box), box_ctrl);

    /* Barre de progression */
    prog_bar = gtk_progress_bar_new();
    gtk_widget_set_margin_top(prog_bar, 6);
    gtk_box_append(GTK_BOX(card_sort_box), prog_bar);

    /* Chrono numérique & indicateur (toujours visible en histogramme et graphique) */
    lbl_timer_box = gtk_label_new("⏱ 0.000 s");
    gtk_widget_add_css_class(lbl_timer_box, "timer-badge");
    gtk_widget_set_halign(lbl_timer_box, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(card_sort_box), lbl_timer_box);

    lbl_lancer_status = gtk_label_new(t(STR_STATUS_READY));
    gtk_widget_add_css_class(lbl_lancer_status, "status-badge");
    gtk_widget_set_halign(lbl_lancer_status, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_top(lbl_lancer_status, 4);
    gtk_box_append(GTK_BOX(card_sort_box), lbl_lancer_status);

    gtk_box_append(GTK_BOX(vbox), card_sort_box);

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), vbox);
    return scrolled;
}

/* Volet Central : Performances & Liste des résultats */
static GtkWidget* build_panel_middle(void) {
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(vbox, "panel-middle");
    gtk_widget_set_hexpand(vbox, TRUE);
    gtk_widget_set_vexpand(vbox, TRUE);

    /* ─── Sélecteur de vue segmenté macOS hautement visible ─── */
    GtkWidget *selector_container = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_add_css_class(selector_container, "view-selector-container");
    gtk_widget_set_margin_start(selector_container, 14);
    gtk_widget_set_margin_end(selector_container, 14);
    gtk_widget_set_margin_top(selector_container, 10);
    gtk_widget_set_margin_bottom(selector_container, 4);

    GtkWidget *modes_group = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_add_css_class(modes_group, "segmented-control");

    btn_mode_graph = gtk_button_new_with_label(t(STR_MODE_PERF_GRAPH));
    gtk_widget_add_css_class(btn_mode_graph, "segmented-btn");
    g_signal_connect(btn_mode_graph, "clicked", G_CALLBACK(on_mode_graph_clicked), NULL);

    btn_mode_histo = gtk_button_new_with_label(t(STR_MODE_SOUND_HISTO));
    gtk_widget_add_css_class(btn_mode_histo, "segmented-btn");
    gtk_widget_add_css_class(btn_mode_histo, "segmented-btn-active"); /* Actif par défaut */
    g_signal_connect(btn_mode_histo, "clicked", G_CALLBACK(on_mode_histo_clicked), NULL);

    gtk_box_append(GTK_BOX(modes_group), btn_mode_graph);
    gtk_box_append(GTK_BOX(modes_group), btn_mode_histo);
    gtk_box_append(GTK_BOX(selector_container), modes_group);

    btn_sound_toggle = gtk_button_new();
    gtk_widget_add_css_class(btn_sound_toggle, "btn-sound-toggle");
    sync_sound_toggle_button();
    g_signal_connect(btn_sound_toggle, "clicked", G_CALLBACK(on_sound_toggle_clicked), NULL);
    gtk_box_append(GTK_BOX(selector_container), btn_sound_toggle);

    const char *timbre_opts[] = { t(STR_TRILAB_TIMBRE_MARIMBA), t(STR_TRILAB_TIMBRE_SYNTH), t(STR_TRILAB_TIMBRE_BELLS), t(STR_TRILAB_TIMBRE_PIANO), NULL };
    dd_sound_timbre = gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(timbre_opts)), NULL);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(dd_sound_timbre), (guint)current_sound_timbre_idx);
    g_signal_connect(dd_sound_timbre, "notify::selected", G_CALLBACK(on_sound_timbre_changed), NULL);
    gtk_box_append(GTK_BOX(selector_container), dd_sound_timbre);

    const char *speed_opts[] = { t(STR_TRILAB_SPD_1X), t(STR_TRILAB_SPD_2X), t(STR_TRILAB_SPD_5X), t(STR_TRILAB_SPD_10X), NULL };
    dd_anim_speed = gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(speed_opts)), NULL);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(dd_anim_speed), (guint)current_anim_speed_level);
    g_signal_connect(dd_anim_speed, "notify::selected", G_CALLBACK(on_anim_speed_changed), NULL);
    gtk_box_append(GTK_BOX(selector_container), dd_anim_speed);

    gtk_box_append(GTK_BOX(vbox), selector_container);

    GtkWidget *hdr_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_start(hdr_box, 14);
    gtk_widget_set_margin_end(hdr_box, 14);
    gtk_widget_set_margin_top(hdr_box, 6);

    lbl_sec3 = gtk_label_new(t(STR_SEC_COMPARE));
    gtk_widget_add_css_class(lbl_sec3, "section-header");
    gtk_widget_set_hexpand(lbl_sec3, TRUE);
    gtk_widget_set_halign(lbl_sec3, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(hdr_box), lbl_sec3);

    const char *ech_opts[] = { t(STR_SCALE_LINEAR), t(STR_SCALE_LOG_Y), t(STR_SCALE_LOG_LOG), NULL };
    dd_echelle = gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(ech_opts)), NULL);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(dd_echelle), 1);
    g_signal_connect(dd_echelle, "notify::selected", G_CALLBACK(gui_trilab_rafraichir_graphique), NULL);

    chk_theoretical = gtk_check_button_new_with_label(t(STR_CHK_THEORETICAL));
    gtk_check_button_set_active(GTK_CHECK_BUTTON(chk_theoretical), FALSE);
    g_signal_connect(chk_theoretical, "toggled", G_CALLBACK(gui_trilab_rafraichir_graphique), NULL);

    btn_export_csv = gtk_button_new_with_label(t(STR_BTN_EXPORT_CSV));
    gtk_widget_add_css_class(btn_export_csv, "btn-action");
    g_signal_connect(btn_export_csv, "clicked", G_CALLBACK(on_export_csv_clicked), NULL);

    btn_export_png = gtk_button_new_with_label(t(STR_BTN_EXPORT_PNG));
    gtk_widget_add_css_class(btn_export_png, "btn-action");
    g_signal_connect(btn_export_png, "clicked", G_CALLBACK(on_export_png_clicked), NULL);

    gtk_box_append(GTK_BOX(hdr_box), dd_echelle);
    gtk_box_append(GTK_BOX(hdr_box), chk_theoretical);
    gtk_box_append(GTK_BOX(hdr_box), btn_export_csv);
    gtk_box_append(GTK_BOX(hdr_box), btn_export_png);

    /* En mode histogramme, on masque les contrôles spécifiques aux courbes pour un rendu aéré */
    gtk_widget_set_visible(dd_echelle, FALSE);
    gtk_widget_set_visible(chk_theoretical, FALSE);
    gtk_widget_set_visible(btn_export_csv, FALSE);
    gtk_widget_set_visible(btn_export_png, FALSE);

    gtk_box_append(GTK_BOX(vbox), hdr_box);

    drawing_area = gtk_drawing_area_new();
    gtk_widget_set_hexpand(drawing_area, TRUE);
    gtk_widget_set_vexpand(drawing_area, TRUE);
    gtk_widget_set_size_request(drawing_area, 480, 260);
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(drawing_area), (GtkDrawingAreaDrawFunc)on_draw_cairo, NULL, NULL);
    gtk_box_append(GTK_BOX(vbox), drawing_area);

    box_time_pills = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_set_margin_start(box_time_pills, 14);
    gtk_widget_set_margin_end(box_time_pills, 14);
    gtk_widget_set_margin_top(box_time_pills, 4);
    if (current_view_mode == VIEW_MODE_HISTOGRAM) {
        gtk_widget_set_visible(box_time_pills, FALSE);
    }
    gtk_box_append(GTK_BOX(vbox), box_time_pills);

    /* Tableau des résultats */
    GtkWidget *table_card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(table_card, "results-table-card");

    GtkWidget *t_hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_widget_add_css_class(t_hdr, "results-table-header");

    th_algo_lbl = gtk_label_new(t(STR_TH_ALGO));
    gtk_widget_set_size_request(th_algo_lbl, 94, -1);
    gtk_widget_set_halign(th_algo_lbl, GTK_ALIGN_START);

    th_n_lbl = gtk_label_new(t(STR_TH_SIZE));
    gtk_widget_set_size_request(th_n_lbl, 70, -1);
    gtk_widget_set_halign(th_n_lbl, GTK_ALIGN_START);

    th_ord_lbl = gtk_label_new(t(STR_TH_ORDER));
    gtk_widget_set_size_request(th_ord_lbl, 78, -1);
    gtk_widget_set_halign(th_ord_lbl, GTK_ALIGN_START);

    th_time_lbl = gtk_label_new(t(STR_TH_TIME));
    gtk_widget_set_size_request(th_time_lbl, 72, -1);
    gtk_widget_set_halign(th_time_lbl, GTK_ALIGN_START);

    th_ratio_lbl = gtk_label_new(t(STR_TH_RATIO));
    gtk_widget_set_size_request(th_ratio_lbl, 62, -1);
    gtk_widget_set_halign(th_ratio_lbl, GTK_ALIGN_START);

    th_comps_lbl = gtk_label_new(t(STR_TH_COMPS));
    gtk_widget_set_size_request(th_comps_lbl, 72, -1);
    gtk_widget_set_halign(th_comps_lbl, GTK_ALIGN_END);

    th_assigns_lbl = gtk_label_new(t(STR_TH_ASSIGNS));
    gtk_widget_set_size_request(th_assigns_lbl, 72, -1);
    gtk_widget_set_halign(th_assigns_lbl, GTK_ALIGN_END);

    th_stat_lbl = gtk_label_new(t(STR_TH_STATUS));
    gtk_widget_set_hexpand(th_stat_lbl, TRUE);
    gtk_widget_set_halign(th_stat_lbl, GTK_ALIGN_END);

    gtk_box_append(GTK_BOX(t_hdr), th_algo_lbl);
    gtk_box_append(GTK_BOX(t_hdr), th_n_lbl);
    gtk_box_append(GTK_BOX(t_hdr), th_ord_lbl);
    gtk_box_append(GTK_BOX(t_hdr), th_time_lbl);
    gtk_box_append(GTK_BOX(t_hdr), th_ratio_lbl);
    gtk_box_append(GTK_BOX(t_hdr), th_comps_lbl);
    gtk_box_append(GTK_BOX(t_hdr), th_assigns_lbl);
    gtk_box_append(GTK_BOX(t_hdr), th_stat_lbl);
    gtk_box_append(GTK_BOX(table_card), t_hdr);

    GtkWidget *scrolled_table = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled_table), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scrolled_table), 150);
    gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(scrolled_table), 150);
    gtk_scrolled_window_set_propagate_natural_height(GTK_SCROLLED_WINDOW(scrolled_table), FALSE);

    box_results_list = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled_table), box_results_list);
    gtk_box_append(GTK_BOX(table_card), scrolled_table);

    gtk_box_append(GTK_BOX(vbox), table_card);

    lbl_hint = gtk_label_new((current_view_mode == VIEW_MODE_HISTOGRAM) ? t(STR_HISTO_HINT) : t(STR_GRAPH_HINT));
    gtk_widget_add_css_class(lbl_hint, "app-tagline");
    gtk_widget_set_halign(lbl_hint, GTK_ALIGN_START);
    gtk_widget_set_margin_start(lbl_hint, 14);
    gtk_widget_set_margin_bottom(lbl_hint, 6);
    gtk_box_append(GTK_BOX(vbox), lbl_hint);

    actualiser_badges_horizontaux();
    actualiser_liste_resultats();
    return vbox;
}

/* Volet Droit : Explorateur de valeurs */
static GtkWidget* build_panel_right(void) {
    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_add_css_class(vbox, "panel-right");

    lbl_sec4 = gtk_label_new(t(STR_SEC_EXPLORE));
    gtk_widget_add_css_class(lbl_sec4, "section-header");
    gtk_widget_set_halign(lbl_sec4, GTK_ALIGN_START);
    gtk_widget_set_margin_start(lbl_sec4, 12);
    gtk_widget_set_margin_top(lbl_sec4, 10);
    gtk_box_append(GTK_BOX(vbox), lbl_sec4);

    GtkWidget *sub = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_margin_start(sub, 12);
    gtk_widget_set_margin_end(sub, 12);

    lbl_explore_subtitle = gtk_label_new(t(STR_EXPLORE_SUBTITLE));
    gtk_widget_add_css_class(lbl_explore_subtitle, "field-label");
    gtk_widget_set_halign(lbl_explore_subtitle, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(sub), lbl_explore_subtitle);

    lbl_tree_card = gtk_label_new("");
    gtk_widget_add_css_class(lbl_tree_card, "macos-card");
    gtk_widget_set_margin_top(lbl_tree_card, 4);
    gtk_box_append(GTK_BOX(sub), lbl_tree_card);

    GtkWidget *box_idx = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    lbl_start_idx_t = gtk_label_new(t(STR_LBL_START_INDEX));
    gtk_widget_add_css_class(lbl_start_idx_t, "field-label");

    entry_index = gtk_entry_new();
    gtk_editable_set_text(GTK_EDITABLE(entry_index), "0");
    gtk_widget_set_size_request(entry_index, 80, -1);

    btn_go = gtk_button_new_with_label(t(STR_BTN_GO));
    gtk_widget_add_css_class(btn_go, "btn-action");
    g_signal_connect(btn_go, "clicked", G_CALLBACK(on_nav_go), NULL);

    gtk_box_append(GTK_BOX(box_idx), lbl_start_idx_t);
    gtk_box_append(GTK_BOX(box_idx), entry_index);
    gtk_box_append(GTK_BOX(box_idx), btn_go);
    gtk_box_append(GTK_BOX(sub), box_idx);

    chk_show_sorted = gtk_check_button_new_with_label(t(STR_CHK_SHOW_SORTED));
    g_signal_connect(chk_show_sorted, "toggled", G_CALLBACK(on_chk_sorted_toggled), NULL);
    gtk_widget_set_margin_top(chk_show_sorted, 4);
    gtk_widget_set_margin_bottom(chk_show_sorted, 6);
    gtk_box_append(GTK_BOX(sub), chk_show_sorted);

    GtkWidget *hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_add_css_class(hdr, "explorer-header");

    l_col_i = gtk_label_new(t(STR_COL_INDEX));
    gtk_widget_set_size_request(l_col_i, 80, -1);
    gtk_widget_set_halign(l_col_i, GTK_ALIGN_END);

    l_col_v = gtk_label_new(t(STR_COL_VALUE));
    gtk_widget_set_hexpand(l_col_v, TRUE);
    gtk_widget_set_halign(l_col_v, GTK_ALIGN_START);
    gtk_widget_set_margin_start(l_col_v, 14);

    gtk_box_append(GTK_BOX(hdr), l_col_i);
    gtk_box_append(GTK_BOX(hdr), l_col_v);
    gtk_box_append(GTK_BOX(sub), hdr);
    gtk_box_append(GTK_BOX(vbox), sub);

    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_add_css_class(scrolled, "explorer-scrolled");
    gtk_widget_set_margin_start(scrolled, 12);
    gtk_widget_set_margin_end(scrolled, 12);
    gtk_widget_set_margin_top(scrolled, 2);
    gtk_widget_set_vexpand(scrolled, TRUE);

    box_explorer_rows = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_margin_bottom(box_explorer_rows, 8);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), box_explorer_rows);
    gtk_box_append(GTK_BOX(vbox), scrolled);

    GtkWidget *nav_bar = gtk_grid_new();
    gtk_grid_set_column_spacing(GTK_GRID(nav_bar), 4);
    gtk_grid_set_row_spacing(GTK_GRID(nav_bar), 4);
    gtk_grid_set_column_homogeneous(GTK_GRID(nav_bar), TRUE);
    gtk_widget_set_margin_start(nav_bar, 12);
    gtk_widget_set_margin_end(nav_bar, 12);
    gtk_widget_set_margin_top(nav_bar, 6);

    btn_nav_first = gtk_button_new_with_label(t(STR_BTN_FIRST));
    gtk_widget_add_css_class(btn_nav_first, "btn-nav");
    g_signal_connect(btn_nav_first, "clicked", G_CALLBACK(on_nav_first), NULL);

    btn_nav_p10k = gtk_button_new_with_label(t(STR_BTN_PREV_10K));
    gtk_widget_add_css_class(btn_nav_p10k, "btn-nav");
    g_signal_connect(btn_nav_p10k, "clicked", G_CALLBACK(on_nav_prev_10k), NULL);

    btn_nav_p100 = gtk_button_new_with_label(t(STR_BTN_PREV_100));
    gtk_widget_add_css_class(btn_nav_p100, "btn-nav");
    g_signal_connect(btn_nav_p100, "clicked", G_CALLBACK(on_nav_prev_100), NULL);

    btn_nav_n100 = gtk_button_new_with_label(t(STR_BTN_NEXT_100));
    gtk_widget_add_css_class(btn_nav_n100, "btn-nav");
    g_signal_connect(btn_nav_n100, "clicked", G_CALLBACK(on_nav_next_100), NULL);

    btn_nav_n10k = gtk_button_new_with_label(t(STR_BTN_NEXT_10K));
    gtk_widget_add_css_class(btn_nav_n10k, "btn-nav");
    g_signal_connect(btn_nav_n10k, "clicked", G_CALLBACK(on_nav_next_10k), NULL);

    btn_nav_last = gtk_button_new_with_label(t(STR_BTN_LAST));
    gtk_widget_add_css_class(btn_nav_last, "btn-nav");
    g_signal_connect(btn_nav_last, "clicked", G_CALLBACK(on_nav_last), NULL);

    gtk_grid_attach(GTK_GRID(nav_bar), btn_nav_first, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(nav_bar), btn_nav_p10k,  1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(nav_bar), btn_nav_p100,  2, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(nav_bar), btn_nav_n100,  0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(nav_bar), btn_nav_n10k,  1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(nav_bar), btn_nav_last,  2, 1, 1, 1);
    gtk_box_append(GTK_BOX(vbox), nav_bar);

    lbl_explorer_info = gtk_label_new("0 – 99 / 10 000 (N)");
    gtk_widget_add_css_class(lbl_explorer_info, "field-label");
    gtk_widget_set_halign(lbl_explorer_info, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_bottom(lbl_explorer_info, 6);
    gtk_box_append(GTK_BOX(vbox), lbl_explorer_info);

    rebuild_explorer_rows();
    return vbox;
}

/* Point d'entrée de création du contenu */
GtkWidget* gui_trilab_creer_contenu(void) {
    donnees_generer(TYPE_INT, 10000, ORDRE_ALEATOIRE);
    sync_histo_data_from_master();

    root_main_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_set_hexpand(root_main_box, TRUE);
    gtk_widget_set_vexpand(root_main_box, TRUE);

    GtkWidget *left   = build_panel_left();
    GtkWidget *middle = build_panel_middle();
    GtkWidget *right  = build_panel_right();

    gtk_widget_set_size_request(left,  305, -1);
    gtk_widget_set_size_request(right, 290, -1);

    gtk_box_append(GTK_BOX(root_main_box), left);
    gtk_box_append(GTK_BOX(root_main_box), gtk_separator_new(GTK_ORIENTATION_VERTICAL));
    gtk_box_append(GTK_BOX(root_main_box), middle);
    gtk_box_append(GTK_BOX(root_main_box), gtk_separator_new(GTK_ORIENTATION_VERTICAL));
    gtk_box_append(GTK_BOX(root_main_box), right);

    sync_size_controls(10000);
    return root_main_box;
}

void gui_trilab_stop_for_close(void) {
    atomic_store(&app_closing, true);
    atomic_store(&is_sorting_cancelled, true);
    atomic_store(&is_sorting_paused, false);
    atomic_store(&is_sorting_active, 0);

    if (anim_timer_id != 0) {
        g_source_remove(anim_timer_id);
        anim_timer_id = 0;
    }

    join_worker_if_started();
}

void gui_trilab_cleanup(void) {
    gui_trilab_stop_for_close();

    pthread_mutex_lock(&histo_mutex);
    if (histo_data) { free(histo_data); histo_data = NULL; }
    if (histo_data_initial) { free(histo_data_initial); histo_data_initial = NULL; }
    histo_n = 0;
    pthread_mutex_unlock(&histo_mutex);

    if (explorer_sorted_data) {
        free(explorer_sorted_data);
        explorer_sorted_data = NULL;
    }
    explorer_sorted_valid = 0;

#ifdef _WIN32
    pthread_mutex_lock(&midi_mutex);
    if (midi_initialized && h_midi_device) {
        midiOutReset(h_midi_device);
        midiOutClose(h_midi_device);
        h_midi_device = NULL;
        midi_initialized = 0;
    }
    pthread_mutex_unlock(&midi_mutex);
#endif
}
