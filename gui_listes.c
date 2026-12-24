/*
 * gui_listes.c — Module graphique, interactif et animé « Listes Chaînées » (StructC)
 *
 * Spécifications Apple macOS :
 * - Panneau de contrôle complet à gauche (~28%)
 * - Rendu vectoriel Cairo haute précision (~72%) avec défilement horizontal fluide
 * - Nœuds structurés en cases avec compartiments [Valeur | •] et [• | Valeur | •]
 * - Flèches dynamiques, boucle retour pour liste circulaire
 * - Badges HEAD / TAIL, repères d'indices [0], [1]...
 * - Moteur d'animations 60 FPS (gtk_widget_add_tick_callback) : Insertion, Suppression, Recherche, Parcours
 * - Barre d'informations (Taille N, Complexité O(1)/O(n), Statut en temps réel)
 * - Prise en charge intégrale multilingue (FR, EN, AR) et thèmes Clair / Sombre
 */

#include "gui_listes.h"
#include "listes.h"
#include "gui_trilab.h"
#include "gui_util.h"
#include "i18n.h"
#include "validation.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ─── Structure principale du module ─── */
static Liste *liste_active = NULL;

/* Widgets de contrôle (Gauche) */
static GtkWidget *lbl_type_title = NULL;
static GtkDropDown *dd_type_liste = NULL;

static GtkWidget *lbl_init_title = NULL;
static GtkWidget *entry_init_vals = NULL;
static GtkWidget *btn_init_gen = NULL;
static GtkWidget *btn_init_clear = NULL;

static GtkWidget *lbl_insert_title = NULL;
static GtkWidget *lbl_insert_v_lbl = NULL;
static GtkWidget *entry_insert_val = NULL;
static GtkDropDown *dd_insert_pos = NULL;
static GtkWidget *spin_insert_k = NULL;
static GtkWidget *btn_action_insert = NULL;

static GtkWidget *lbl_delete_title = NULL;
static GtkDropDown *dd_delete_mode = NULL;
static GtkWidget *entry_delete_val = NULL;
static GtkWidget *spin_delete_k = NULL;
static GtkWidget *btn_action_delete = NULL;

static GtkWidget *lbl_search_title = NULL;
static GtkWidget *entry_search_val = NULL;
static GtkWidget *btn_action_search = NULL;
static GtkWidget *btn_traverse_fwd = NULL;
static GtkWidget *btn_traverse_bwd = NULL;

static GtkWidget *lbl_speed_title = NULL;
static GtkWidget *scale_speed = NULL;
static GtkWidget *lbl_speed_val = NULL;
static GtkWidget *btn_stop_anim = NULL;


/* Section Tri de la liste */
static GtkWidget *lbl_sort_title = NULL;
static GtkDropDown *dd_sort_order = NULL;
static GtkWidget *btn_action_sort = NULL;

/* Variables d'etat pour l'animation de tri (bubble sort etape par etape) */
static int   *anim_sort_array        = NULL;
static size_t anim_sort_n            = 0;
static size_t anim_sort_total_steps  = 0;
static size_t anim_sort_step         = 0;
static size_t anim_sort_comparisons  = 0;
static size_t anim_sort_swaps        = 0;
static int    anim_sort_ascending    = 1;
static int    anim_sort_compare_a    = -1;
static int    anim_sort_compare_b    = -1;
static int    anim_sort_swap_a       = -1;
static int    anim_sort_swap_b       = -1;
static double anim_sort_swap_progress = 0.0;
static int    anim_sort_all_green    = 0;

/* Widgets d'affichage (Droite) */
static GtkWidget *da_listes = NULL;
static GtkWidget *scrolled_da = NULL;

static GtkWidget *lbl_stat_n = NULL;
static GtkWidget *lbl_stat_complexity = NULL;
static GtkWidget *lbl_stat_msg = NULL;

/* ─── Paramètres d'animation (60 FPS) ─── */
typedef enum {
    ANIM_IDLE = 0,
    ANIM_INSERT,
    ANIM_DELETE,
    ANIM_SEARCH,
    ANIM_TRAVERSE,
    ANIM_SORT
} AnimState;

static AnimState current_anim = ANIM_IDLE;
static guint tick_callback_id = 0;
static gint64 anim_start_time_us = 0;
static gint64 anim_duration_us = 650000; /* ~650 ms par défaut */
static double anim_speed_factor = 1.0;

/* Données spécifiques à l'animation en cours */
static int anim_insert_val = 0;
static size_t anim_insert_idx = 0;

static int anim_delete_val = 0;
static size_t anim_delete_idx = 0;

static int anim_search_target = 0;
static int anim_search_found = 0;
static size_t anim_search_found_idx = 0;
static size_t anim_search_current_idx = 0;
static size_t anim_search_total_steps = 0;
static int anim_is_backward = 0;

/* Mémorisation du nœud illuminé après recherche/parcours */
static int highlighted_node_idx = -1;
static int highlighted_node_success = 0; /* 1 = vert, -1 = rouge */

/* ─── Fonctions utilitaires ─── */
static double ease_out_cubic(double t) {
    if (t < 0.0) return 0.0;
    if (t > 1.0) return 1.0;
    double f = t - 1.0;
    return f * f * f + 1.0;
}

static void update_info_bar(const char *complexity_str, int is_o1, const char *msg) {
    if (lbl_stat_n && liste_active) {
        char buf[64];
        snprintf(buf, sizeof(buf), "%s  %zu", t(STR_LIST_INFO_NODES), liste_active->n);
        gtk_label_set_text(GTK_LABEL(lbl_stat_n), buf);
    }
    if (lbl_stat_complexity) {
        gtk_label_set_text(GTK_LABEL(lbl_stat_complexity), complexity_str ? complexity_str : "O(1)");
        gtk_widget_remove_css_class(lbl_stat_complexity, "badge-o1");
        gtk_widget_remove_css_class(lbl_stat_complexity, "badge-on");
        if (is_o1) {
            gtk_widget_add_css_class(lbl_stat_complexity, "badge-o1");
        } else {
            gtk_widget_add_css_class(lbl_stat_complexity, "badge-on");
        }
    }
    if (lbl_stat_msg && msg) {
        gtk_label_set_text(GTK_LABEL(lbl_stat_msg), msg);
    }
}

static int get_nodes_per_line(double avail_w, double node_w, double gap) {
    int n = (int)((avail_w - 150.0) / (node_w + gap));
    if (n < 2) n = 2;
    if (n > 8) n = 8;
    return n;
}

static void compute_node_coords(size_t idx, double w, double node_w, double node_h, double gap,
                                double *out_x, double *out_y, int *out_line, int *out_rtl) {
    int npl = get_nodes_per_line(w, node_w, gap);
    int line = (int)idx / npl;
    int col  = (int)idx % npl;
    int rtl  = (line % 2 == 1);

    double base_x = 80.0;
    double base_y = 65.0;
    double row_h  = node_h + 75.0;

    double x;
    if (!rtl) {
        x = base_x + (double)col * (node_w + gap);
    } else {
        x = base_x + (double)(npl - 1 - col) * (node_w + gap);
    }
    double y = base_y + (double)line * row_h;

    if (out_x) *out_x = x;
    if (out_y) *out_y = y;
    if (out_line) *out_line = line;
    if (out_rtl) *out_rtl = rtl;
}

static void rafraichir_dimensions_da(void) {
    if (!da_listes || !liste_active) return;

    size_t count = liste_active->n;
    if (current_anim == ANIM_INSERT) count++;

    int da_w = gtk_widget_get_width(da_listes);
    if (da_w < 500) da_w = 900;

    double node_w = (liste_active->type == LISTE_DOUBLEMENT_CHAINEE) ? 120.0 : 100.0;
    double node_h = 50.0;
    double gap = 44.0;
    double row_h = node_h + 75.0;

    int npl = get_nodes_per_line((double)da_w, node_w, gap);
    int total_lines = (count > 0) ? ((int)((count - 1) / (size_t)npl) + 1) : 1;
    double required_h = 65.0 + (double)total_lines * row_h + 45.0;
    if (required_h < 360.0) required_h = 360.0;

    gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(da_listes), (int)required_h);
    gtk_widget_queue_draw(da_listes);
}

static void sync_listes_controls_state(void) {
    gboolean anim = (current_anim != ANIM_IDLE);
    gboolean has_nodes = (liste_active && liste_active->n > 0);
    gboolean is_doubly = (liste_active && liste_active->type == LISTE_DOUBLEMENT_CHAINEE);

    if (btn_stop_anim) gtk_widget_set_sensitive(btn_stop_anim, anim);

    if (dd_type_liste)   gtk_widget_set_sensitive(GTK_WIDGET(dd_type_liste), !anim);
    if (entry_init_vals) gtk_widget_set_sensitive(entry_init_vals, !anim);
    if (btn_init_gen)    gtk_widget_set_sensitive(btn_init_gen, !anim);
    if (btn_init_clear)  gtk_widget_set_sensitive(btn_init_clear, !anim && has_nodes);

    if (entry_insert_val) gtk_widget_set_sensitive(entry_insert_val, !anim);
    if (dd_insert_pos)    gtk_widget_set_sensitive(GTK_WIDGET(dd_insert_pos), !anim);
    if (spin_insert_k)    gtk_widget_set_sensitive(spin_insert_k, !anim);

    if (dd_delete_mode)   gtk_widget_set_sensitive(GTK_WIDGET(dd_delete_mode), !anim);
    if (entry_delete_val) gtk_widget_set_sensitive(entry_delete_val, !anim);
    if (spin_delete_k)    gtk_widget_set_sensitive(spin_delete_k, !anim);

    if (entry_search_val) gtk_widget_set_sensitive(entry_search_val, !anim);
    if (btn_traverse_fwd) gtk_widget_set_sensitive(btn_traverse_fwd, !anim && has_nodes);
    if (btn_traverse_bwd) gtk_widget_set_sensitive(btn_traverse_bwd, !anim && is_doubly);

    if (scale_speed)      gtk_widget_set_sensitive(scale_speed, !anim);
    if (dd_sort_order)    gtk_widget_set_sensitive(GTK_WIDGET(dd_sort_order), !anim);
    if (btn_action_sort)  gtk_widget_set_sensitive(btn_action_sort, !anim && (liste_active && liste_active->n >= 2));

    int dummy_v = 0;
    gboolean ins_ok = FALSE;
    if (!anim && entry_insert_val) {
        const char *s = gtk_editable_get_text(GTK_EDITABLE(entry_insert_val));
        ins_ok = val_parse_int(s, &dummy_v) ? TRUE : FALSE;
    }
    if (btn_action_insert) gtk_widget_set_sensitive(btn_action_insert, ins_ok);

    gboolean del_ok = FALSE;
    if (!anim && has_nodes) {
        guint mode_sel = dd_delete_mode ? gtk_drop_down_get_selected(dd_delete_mode) : 0;
        if (mode_sel == 0) {
            const char *s = entry_delete_val ? gtk_editable_get_text(GTK_EDITABLE(entry_delete_val)) : "";
            del_ok = val_parse_int(s, &dummy_v) ? TRUE : FALSE;
        } else {
            int k = spin_delete_k ? gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(spin_delete_k)) : 0;
            del_ok = (k >= 0 && (size_t)k < liste_active->n) ? TRUE : FALSE;
        }
    }
    if (btn_action_delete) gtk_widget_set_sensitive(btn_action_delete, del_ok);

    gboolean search_ok = FALSE;
    if (!anim && has_nodes && entry_search_val) {
        const char *s = gtk_editable_get_text(GTK_EDITABLE(entry_search_val));
        search_ok = val_parse_int(s, &dummy_v) ? TRUE : FALSE;
    }
    if (btn_action_search) gtk_widget_set_sensitive(btn_action_search, search_ok);
}

/* ─── Moteur d'animation (Tick Callback GTK4) ─── */
static gboolean on_animation_tick(GtkWidget *widget, GdkFrameClock *frame_clock, gpointer user_data) {
    (void)widget; (void)user_data;
    if (current_anim == ANIM_IDLE) {
        tick_callback_id = 0;
        return G_SOURCE_REMOVE;
    }

    gint64 now = gdk_frame_clock_get_frame_time(frame_clock);
    if (anim_start_time_us == 0) {
        anim_start_time_us = now;
    }

    double elapsed = (double)(now - anim_start_time_us);
    double total_dur = (double)anim_duration_us;
    if (total_dur <= 0.0) total_dur = 1.0;

    double progress = elapsed / total_dur;

    if (current_anim == ANIM_INSERT) {
        if (progress >= 1.0) {
            /* Finalisation de l'insertion dans la structure de données */
            liste_inserer_index(liste_active, anim_insert_val, anim_insert_idx);
            current_anim = ANIM_IDLE;
            tick_callback_id = 0;
            rafraichir_dimensions_da();
            sync_listes_controls_state();

            int is_o1 = (anim_insert_idx == 0 || anim_insert_idx >= liste_active->n - 1);
            update_info_bar(is_o1 ? "O(1)" : "O(n)", is_o1, t(STR_LIST_STATUS_INSERT_OK));
            return G_SOURCE_REMOVE;
        }
    } else if (current_anim == ANIM_DELETE) {
        if (progress >= 1.0) {
            /* Finalisation de la suppression */
            liste_supprimer_index(liste_active, anim_delete_idx, NULL);
            current_anim = ANIM_IDLE;
            tick_callback_id = 0;
            rafraichir_dimensions_da();
            sync_listes_controls_state();

            int is_o1 = (anim_delete_idx == 0);
            update_info_bar(is_o1 ? "O(1)" : "O(n)", is_o1, t(STR_LIST_STATUS_DELETE_OK));
            return G_SOURCE_REMOVE;
        }
    } else if (current_anim == ANIM_SEARCH || current_anim == ANIM_TRAVERSE) {
        if (anim_search_total_steps > 0) {
            size_t step = (size_t)(progress * (double)anim_search_total_steps);
            if (step >= anim_search_total_steps) step = anim_search_total_steps - 1;
            if (anim_is_backward) {
                anim_search_current_idx = (anim_search_total_steps - 1) - step;
            } else {
                anim_search_current_idx = step;
            }
        }
        if (progress >= 1.0) {
            AnimState finished_anim = current_anim;
            current_anim = ANIM_IDLE;
            tick_callback_id = 0;
            sync_listes_controls_state();

            if (anim_search_found) {
                highlighted_node_idx = (int)anim_search_found_idx;
                highlighted_node_success = 1;
                char msg[128];
                snprintf(msg, sizeof(msg), "%s [%zu]", t(STR_LIST_STATUS_FOUND), anim_search_found_idx);
                update_info_bar("O(n)", 0, msg);
            } else {
                if (finished_anim == ANIM_SEARCH) {
                    highlighted_node_idx = (liste_active && liste_active->n > 0) ? (int)(liste_active->n - 1) : -1;
                    highlighted_node_success = -1;
                    update_info_bar("O(n)", 0, t(STR_LIST_STATUS_NOT_FOUND));
                } else {
                    highlighted_node_idx = -1;
                    highlighted_node_success = 0;
                    if (liste_active && liste_active->type == LISTE_CIRCULAIRE) {
                        char msg[160];
                        snprintf(msg, sizeof(msg), t(STR_LIST_STATUS_TRAVERSE_CIRC_OK), liste_active->n);
                        update_info_bar("O(n)", 0, msg);
                    } else {
                        update_info_bar("O(n)", 0, t(STR_LIST_STATUS_TRAVERSE_OK));
                    }
                }
            }
            gtk_widget_queue_draw(da_listes);
            return G_SOURCE_REMOVE;
        }
    } else if (current_anim == ANIM_SORT) {
        /* Tri a bulles anime : chaque step = une comparaison */
        if (!anim_sort_array || anim_sort_n == 0) {
            current_anim = ANIM_IDLE;
            tick_callback_id = 0;
            sync_listes_controls_state();
            return G_SOURCE_REMOVE;
        }
        gint64 step_duration = (gint64)(280000.0 / anim_speed_factor);
        if (step_duration < 40000) step_duration = 40000;

        gint64 now2 = gdk_frame_clock_get_frame_time(frame_clock);
        if (anim_start_time_us == 0) anim_start_time_us = now2;

        double step_progress = (double)(now2 - anim_start_time_us) / (double)step_duration;
        anim_sort_swap_progress = (step_progress < 1.0) ? step_progress : 1.0;

        if (step_progress >= 1.0) {
            if (anim_sort_step < anim_sort_total_steps) {
                /* Trouver i,j pour cette etape (bubble sort) */
                size_t step_count = 0;
                size_t ci = 0, cj = 0;
                int found_step = 0;
                for (ci = 0; ci + 1 < anim_sort_n && !found_step; ci++) {
                    for (cj = 0; cj + 1 < anim_sort_n - ci; cj++) {
                        if (step_count == anim_sort_step) { found_step = 1; break; }
                        step_count++;
                    }
                    if (found_step) break;
                }
                if (found_step) {
                    anim_sort_comparisons++;
                    int should_swap = anim_sort_ascending
                        ? (anim_sort_array[cj] > anim_sort_array[cj + 1])
                        : (anim_sort_array[cj] < anim_sort_array[cj + 1]);
                    if (should_swap) {
                        int tmp = anim_sort_array[cj];
                        anim_sort_array[cj]     = anim_sort_array[cj + 1];
                        anim_sort_array[cj + 1] = tmp;
                        anim_sort_swaps++;
                        anim_sort_swap_a = (int)cj;
                        anim_sort_swap_b = (int)(cj + 1);
                    } else {
                        anim_sort_swap_a = -1;
                        anim_sort_swap_b = -1;
                    }
                    /* Highlight pour la prochaine etape */
                    size_t next = anim_sort_step + 1;
                    if (next < anim_sort_total_steps) {
                        size_t n_cnt = 0, nci = 0, ncj = 0;
                        int found_next = 0;
                        for (nci = 0; nci + 1 < anim_sort_n && !found_next; nci++) {
                            for (ncj = 0; ncj + 1 < anim_sort_n - nci; ncj++) {
                                if (n_cnt == next) { found_next = 1; break; }
                                n_cnt++;
                            }
                            if (found_next) break;
                        }
                        anim_sort_compare_a = found_next ? (int)ncj : -1;
                        anim_sort_compare_b = found_next ? (int)(ncj + 1) : -1;
                    } else {
                        anim_sort_compare_a = -1;
                        anim_sort_compare_b = -1;
                    }

                    char sort_msg[192];
                    snprintf(sort_msg, sizeof(sort_msg), t(STR_LIST_STATUS_SORT_PROGRESS),
                             t(STR_LIST_SORT_ALGO_BUBBLE), anim_sort_comparisons, anim_sort_swaps);
                    update_info_bar("O(n\xc2\xb2)", 0, sort_msg);
                }
                anim_sort_step++;
                anim_start_time_us = now2;
                anim_sort_swap_progress = 0.0;
            }

            if (anim_sort_step >= anim_sort_total_steps) {
                /* Tri termine : appliquer a la liste reelle */
                liste_vider(liste_active);
                for (size_t k = 0; k < anim_sort_n; k++) {
                    liste_inserer_fin(liste_active, anim_sort_array[k]);
                }
                free(anim_sort_array);
                anim_sort_array     = NULL;
                anim_sort_compare_a = -1;
                anim_sort_compare_b = -1;
                anim_sort_swap_a    = -1;
                anim_sort_swap_b    = -1;
                anim_sort_all_green = 1;
                current_anim        = ANIM_IDLE;
                tick_callback_id    = 0;
                sync_listes_controls_state();
                rafraichir_dimensions_da();
                update_info_bar("O(n\xc2\xb2)", 0, t(STR_LIST_STATUS_SORT_DONE));
                gtk_widget_queue_draw(da_listes);
                return G_SOURCE_REMOVE;
            }
        }

        gtk_widget_queue_draw(da_listes);
        return G_SOURCE_CONTINUE;
    }

    gtk_widget_queue_draw(da_listes);
    return G_SOURCE_CONTINUE;
}

static void stop_listes_animation(void) {
    if (tick_callback_id != 0 && da_listes) {
        gtk_widget_remove_tick_callback(da_listes, tick_callback_id);
        tick_callback_id = 0;
    }
    if (anim_sort_array) {
        free(anim_sort_array);
        anim_sort_array = NULL;
        anim_sort_n = 0;
    }
    anim_sort_compare_a = -1;
    anim_sort_compare_b = -1;
    anim_sort_swap_a = -1;
    anim_sort_swap_b = -1;
    anim_sort_all_green = 0;
    current_anim = ANIM_IDLE;
    sync_listes_controls_state();
}

static void demarrer_animation(AnimState state, gint64 base_duration_us) {
    stop_listes_animation();

    highlighted_node_idx = -1;
    highlighted_node_success = 0;

    current_anim = state;
    anim_start_time_us = 0;
    anim_duration_us = (gint64)((double)base_duration_us / anim_speed_factor);
    if (anim_duration_us < 50000) anim_duration_us = 50000;

    sync_listes_controls_state();
    tick_callback_id = gtk_widget_add_tick_callback(da_listes, on_animation_tick, NULL, NULL);
    gtk_widget_queue_draw(da_listes);
}

/* ─── Tracé Cairo Vectoriel Haute Précision ─── */

static void cairo_rounded_rect(cairo_t *cr, double x, double y, double w, double h, double r) {
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2.0, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2.0);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2.0, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 3.0 * M_PI / 2.0);
    cairo_close_path(cr);
}

static void draw_arrow_head(cairo_t *cr, double x, double y, double angle, double size) {
    cairo_save(cr);
    cairo_move_to(cr, x, y);
    cairo_line_to(cr, x - size * cos(angle - M_PI / 6.0), y - size * sin(angle - M_PI / 6.0));
    cairo_line_to(cr, x - size * cos(angle + M_PI / 6.0), y - size * sin(angle + M_PI / 6.0));
    cairo_close_path(cr);
    cairo_fill(cr);
    cairo_restore(cr);
}

static void on_draw_listes(GtkDrawingArea *da, cairo_t *cr, int width, int height, gpointer user_data) {
    (void)da; (void)user_data;

    int is_dark = gui_trilab_get_theme();

    /* 1. Fond propre et lumineux / sombre */
    if (is_dark) {
        cairo_set_source_rgb(cr, 0.11, 0.11, 0.12); /* #1C1C1E */
    } else {
        cairo_set_source_rgb(cr, 0.98, 0.98, 0.99); /* #FAFAFC */
    }
    cairo_paint(cr);

    if (!liste_active || (liste_active->n == 0 && current_anim != ANIM_INSERT)) {
        /* Message Liste Vide élégant */
        cairo_save(cr);
        double cx = width / 2.0;
        double cy = height / 2.0;

        cairo_rounded_rect(cr, cx - 180, cy - 45, 360, 90, 14);
        if (is_dark) {
            cairo_set_source_rgba(cr, 1, 1, 1, 0.04);
            cairo_fill_preserve(cr);
            cairo_set_source_rgba(cr, 1, 1, 1, 0.12);
        } else {
            cairo_set_source_rgba(cr, 0, 0, 0, 0.02);
            cairo_fill_preserve(cr);
            cairo_set_source_rgba(cr, 0, 0, 0, 0.08);
        }
        cairo_set_dash(cr, (double[]){6, 6}, 2, 0);
        cairo_set_line_width(cr, 1.5);
        cairo_stroke(cr);

        cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, 15);
        if (is_dark) cairo_set_source_rgb(cr, 0.6, 0.6, 0.63);
        else cairo_set_source_rgb(cr, 0.45, 0.45, 0.48);

        cairo_text_extents_t te;
        const char *empty_msg = t(STR_LIST_STATUS_EMPTY);
        cairo_text_extents(cr, empty_msg, &te);
        cairo_move_to(cr, cx - te.width / 2.0, cy + te.height / 2.0);
        cairo_show_text(cr, empty_msg);
        cairo_restore(cr);
        return;
    }

    /* 2. Paramètres géométriques des nœuds */
    int is_doubly = (liste_active->type == LISTE_DOUBLEMENT_CHAINEE);
    int is_circular = (liste_active->type == LISTE_CIRCULAIRE);

    double node_w = is_doubly ? 120.0 : 100.0;
    double node_h = 50.0;
    double corner_r = 10.0;
    double gap = 44.0;

    /* Calcul de la progression de l'animation */
    double anim_t = 0.0;
    if (current_anim != ANIM_IDLE && anim_duration_us > 0) {
        gint64 now = g_get_monotonic_time();
        if (anim_start_time_us > 0) {
            anim_t = (double)(now - anim_start_time_us) / (double)anim_duration_us;
            if (anim_t > 1.0) anim_t = 1.0;
            if (anim_t < 0.0) anim_t = 0.0;
        }
    }

    size_t count = liste_active->n;
    size_t draw_count = count;
    if (current_anim == ANIM_INSERT) draw_count++;

    /* Récupération des valeurs existantes */
    size_t export_n = 0;
    int *arr_vals = liste_exporter_tableau(liste_active, &export_n);

    /* Construction du tableau virtuel des nœuds (Disposition en Serpentin / Snake) */
    typedef struct {
        int val;
        double x;
        double y;
        int line;
        int rtl;
        double alpha;
        int is_animating_node;
        size_t orig_idx;
    } VisualNode;

    VisualNode *vnodes = (VisualNode *)malloc((draw_count + 1) * sizeof(VisualNode));
    if (!vnodes) {
        if (arr_vals) free(arr_vals);
        return;
    }

    if (current_anim == ANIM_INSERT) {
        double slide_ease = (anim_t < 0.4) ? ease_out_cubic(anim_t / 0.4) : 1.0;
        double drop_ease  = (anim_t >= 0.4 && anim_t < 0.85) ? ease_out_cubic((anim_t - 0.4) / 0.45) : (anim_t >= 0.85 ? 1.0 : 0.0);
        double fade_alpha = (anim_t < 0.3) ? (anim_t / 0.3) : 1.0;

        size_t v_idx = 0;
        for (size_t i = 0; i < count; ++i) {
            if (i == anim_insert_idx) {
                double tx, ty; int tline, trtl;
                compute_node_coords(v_idx, (double)width, node_w, node_h, gap, &tx, &ty, &tline, &trtl);
                vnodes[v_idx].val = anim_insert_val;
                vnodes[v_idx].x = tx;
                vnodes[v_idx].y = ty - 42.0 * (1.0 - drop_ease);
                vnodes[v_idx].line = tline;
                vnodes[v_idx].rtl = trtl;
                vnodes[v_idx].alpha = fade_alpha;
                vnodes[v_idx].is_animating_node = 1;
                vnodes[v_idx].orig_idx = i;
                v_idx++;
            }
            double old_x, old_y; int old_l, old_rtl;
            compute_node_coords(i, (double)width, node_w, node_h, gap, &old_x, &old_y, &old_l, &old_rtl);
            double new_x, new_y; int new_l, new_rtl;
            compute_node_coords(v_idx, (double)width, node_w, node_h, gap, &new_x, &new_y, &new_l, &new_rtl);

            vnodes[v_idx].val = arr_vals ? arr_vals[i] : 0;
            vnodes[v_idx].x = old_x + (new_x - old_x) * slide_ease;
            vnodes[v_idx].y = old_y + (new_y - old_y) * slide_ease;
            vnodes[v_idx].line = (slide_ease > 0.5) ? new_l : old_l;
            vnodes[v_idx].rtl = (slide_ease > 0.5) ? new_rtl : old_rtl;
            vnodes[v_idx].alpha = 1.0;
            vnodes[v_idx].is_animating_node = 0;
            vnodes[v_idx].orig_idx = i;
            v_idx++;
        }
        if (anim_insert_idx >= count) {
            double tx, ty; int tline, trtl;
            compute_node_coords(count, (double)width, node_w, node_h, gap, &tx, &ty, &tline, &trtl);
            vnodes[v_idx].val = anim_insert_val;
            vnodes[v_idx].x = tx;
            vnodes[v_idx].y = ty - 42.0 * (1.0 - drop_ease);
            vnodes[v_idx].line = tline;
            vnodes[v_idx].rtl = trtl;
            vnodes[v_idx].alpha = fade_alpha;
            vnodes[v_idx].is_animating_node = 1;
            vnodes[v_idx].orig_idx = count;
            v_idx++;
        }
    } else if (current_anim == ANIM_DELETE) {
        double fade_out = (anim_t < 0.4) ? (1.0 - anim_t / 0.4) : 0.0;
        double drop_down = (anim_t < 0.4) ? (anim_t / 0.4) : 1.0;
        double slide_left = (anim_t >= 0.4) ? ease_out_cubic((anim_t - 0.4) / 0.6) : 0.0;

        for (size_t i = 0; i < count; ++i) {
            double cur_x, cur_y; int cur_l, cur_rtl;
            compute_node_coords(i, (double)width, node_w, node_h, gap, &cur_x, &cur_y, &cur_l, &cur_rtl);

            vnodes[i].val = arr_vals ? arr_vals[i] : 0;
            vnodes[i].orig_idx = i;
            vnodes[i].line = cur_l;
            vnodes[i].rtl = cur_rtl;

            if (i == anim_delete_idx) {
                vnodes[i].x = cur_x;
                vnodes[i].y = cur_y + 30.0 * drop_down;
                vnodes[i].alpha = fade_out;
                vnodes[i].is_animating_node = -1;
            } else if (i > anim_delete_idx) {
                double prev_x, prev_y; int prev_l, prev_rtl;
                compute_node_coords(i - 1, (double)width, node_w, node_h, gap, &prev_x, &prev_y, &prev_l, &prev_rtl);
                vnodes[i].x = cur_x + (prev_x - cur_x) * slide_left;
                vnodes[i].y = cur_y + (prev_y - cur_y) * slide_left;
                vnodes[i].line = (slide_left > 0.5) ? prev_l : cur_l;
                vnodes[i].rtl = (slide_left > 0.5) ? prev_rtl : cur_rtl;
                vnodes[i].alpha = 1.0;
                vnodes[i].is_animating_node = 0;
            } else {
                vnodes[i].x = cur_x;
                vnodes[i].y = cur_y;
                vnodes[i].alpha = 1.0;
                vnodes[i].is_animating_node = 0;
            }
        }
    } else {
        /* Standard / Recherche / Parcours / Tri */
        for (size_t i = 0; i < count; ++i) {
            double nx, ny; int nl, nrtl;
            compute_node_coords(i, (double)width, node_w, node_h, gap, &nx, &ny, &nl, &nrtl);
            /* Pendant le tri, utiliser anim_sort_array pour les valeurs */
            if ((current_anim == ANIM_SORT || anim_sort_all_green) &&
                anim_sort_array && i < anim_sort_n) {
                vnodes[i].val = anim_sort_array[i];
            } else {
                vnodes[i].val = arr_vals ? arr_vals[i] : 0;
            }
            vnodes[i].x = nx;
            /* Offset Y pour animation de swap visible */
            if (current_anim == ANIM_SORT) {
                double swap_ease = ease_out_cubic(anim_sort_swap_progress);
                if ((int)i == anim_sort_swap_a) {
                    ny -= 28.0 * swap_ease;
                } else if ((int)i == anim_sort_swap_b) {
                    ny += 28.0 * swap_ease;
                }
            }
            vnodes[i].y = ny;
            vnodes[i].line = nl;
            vnodes[i].rtl = nrtl;
            vnodes[i].alpha = 1.0;
            vnodes[i].is_animating_node = 0;
            vnodes[i].orig_idx = i;
        }
    }

    /* 3. Tracé des Flèches de liaisons inter-nœuds (Disposition en Serpentin / Zigzag) */
    cairo_set_line_width(cr, 2.0);

    for (size_t i = 0; i < draw_count; ++i) {
        if (vnodes[i].alpha < 0.05) continue;

        double x_curr = vnodes[i].x;
        double y_curr = vnodes[i].y;
        int line_curr = vnodes[i].line;
        int rtl_curr = vnodes[i].rtl;

        if (i + 1 < draw_count && vnodes[i + 1].alpha > 0.05) {
            double x_next = vnodes[i + 1].x;
            double y_next = vnodes[i + 1].y;
            int line_next = vnodes[i + 1].line;
            int rtl_next = vnodes[i + 1].rtl;

            if (line_curr == line_next) {
                /* Même ligne horizontale */
                if (!rtl_curr) {
                    /* Sens LTR (gauche vers droite →) */
                    if (is_doubly) {
                        /* Flèche Next → (décalé haut) */
                        double anchor_next_x = x_curr + 95.0 + 15.0;
                        double anchor_next_y = y_curr + node_h / 2.0 - 6.0;
                        double target_next_x = x_next;
                        double target_next_y = y_next + node_h / 2.0 - 6.0;

                        if (is_dark) cairo_set_source_rgba(cr, 0.04, 0.52, 1.0, 0.9);
                        else cairo_set_source_rgba(cr, 0.0, 0.48, 1.0, 0.9);

                        cairo_move_to(cr, anchor_next_x, anchor_next_y);
                        cairo_line_to(cr, target_next_x, target_next_y);
                        cairo_stroke(cr);
                        draw_arrow_head(cr, target_next_x, target_next_y, 0.0, 6.5);

                        /* Flèche Prev ← (décalé bas) */
                        double anchor_prev_x = x_next + 15.0;
                        double anchor_prev_y = y_next + node_h / 2.0 + 6.0;
                        double target_prev_x = x_curr + node_w;
                        double target_prev_y = y_curr + node_h / 2.0 + 6.0;

                        if (is_dark) cairo_set_source_rgba(cr, 0.39, 0.82, 1.0, 0.85);
                        else cairo_set_source_rgba(cr, 0.2, 0.6, 0.95, 0.85);

                        cairo_move_to(cr, anchor_prev_x, anchor_prev_y);
                        cairo_line_to(cr, target_prev_x, target_prev_y);
                        cairo_stroke(cr);
                        draw_arrow_head(cr, target_prev_x, target_prev_y, M_PI, 6.5);
                    } else {
                        /* Liste simple : Flèche → */
                        double anchor_x = x_curr + 70.0 + 15.0;
                        double anchor_y = y_curr + node_h / 2.0;
                        double target_x = x_next;
                        double target_y = y_next + node_h / 2.0;

                        if (is_dark) cairo_set_source_rgba(cr, 0.04, 0.52, 1.0, 0.9);
                        else cairo_set_source_rgba(cr, 0.0, 0.48, 1.0, 0.9);

                        cairo_move_to(cr, anchor_x, anchor_y);
                        cairo_line_to(cr, target_x, target_y);
                        cairo_stroke(cr);
                        draw_arrow_head(cr, target_x, target_y, 0.0, 6.5);
                    }
                } else {
                    /* Sens RTL (droite vers gauche ←) */
                    if (is_doubly) {
                        /* Flèche Next ← (décalé haut) */
                        double anchor_next_x = x_curr + 15.0;
                        double anchor_next_y = y_curr + node_h / 2.0 - 6.0;
                        double target_next_x = x_next + node_w;
                        double target_next_y = y_next + node_h / 2.0 - 6.0;

                        if (is_dark) cairo_set_source_rgba(cr, 0.04, 0.52, 1.0, 0.9);
                        else cairo_set_source_rgba(cr, 0.0, 0.48, 1.0, 0.9);

                        cairo_move_to(cr, anchor_next_x, anchor_next_y);
                        cairo_line_to(cr, target_next_x, target_next_y);
                        cairo_stroke(cr);
                        draw_arrow_head(cr, target_next_x, target_next_y, M_PI, 6.5);

                        /* Flèche Prev → (décalé bas) */
                        double anchor_prev_x = x_next + 95.0 + 15.0;
                        double anchor_prev_y = y_next + node_h / 2.0 + 6.0;
                        double target_prev_x = x_curr;
                        double target_prev_y = y_curr + node_h / 2.0 + 6.0;

                        if (is_dark) cairo_set_source_rgba(cr, 0.39, 0.82, 1.0, 0.85);
                        else cairo_set_source_rgba(cr, 0.2, 0.6, 0.95, 0.85);

                        cairo_move_to(cr, anchor_prev_x, anchor_prev_y);
                        cairo_line_to(cr, target_prev_x, target_prev_y);
                        cairo_stroke(cr);
                        draw_arrow_head(cr, target_prev_x, target_prev_y, 0.0, 6.5);
                    } else {
                        /* Liste simple : Flèche ← */
                        double anchor_x = x_curr + 15.0;
                        double anchor_y = y_curr + node_h / 2.0;
                        double target_x = x_next + node_w;
                        double target_y = y_next + node_h / 2.0;

                        if (is_dark) cairo_set_source_rgba(cr, 0.04, 0.52, 1.0, 0.9);
                        else cairo_set_source_rgba(cr, 0.0, 0.48, 1.0, 0.9);

                        cairo_move_to(cr, anchor_x, anchor_y);
                        cairo_line_to(cr, target_x, target_y);
                        cairo_stroke(cr);
                        draw_arrow_head(cr, target_x, target_y, M_PI, 6.5);
                    }
                }
            } else {
                /* Changement de ligne : Courbe en U (Virage bord droit ou bord gauche) */
                if (!rtl_curr && rtl_next) {
                    /* Virage BORD DROIT (Ligne LTR → Ligne RTL en dessous) */
                    if (is_doubly) {
                        /* Next : sort à droite, boucle et entre par la droite du nœud suivant */
                        double ax = x_curr + 95.0 + 15.0;
                        double ay = y_curr + node_h / 2.0 - 5.0;
                        double tx = x_next + node_w;
                        double ty = y_next + node_h / 2.0 - 5.0;

                        if (is_dark) cairo_set_source_rgba(cr, 0.04, 0.52, 1.0, 0.9);
                        else cairo_set_source_rgba(cr, 0.0, 0.48, 1.0, 0.9);

                        cairo_move_to(cr, ax, ay);
                        cairo_line_to(cr, x_curr + node_w, ay);
                        cairo_curve_to(cr, x_curr + node_w + 35.0, ay,
                                           tx + 35.0, ty,
                                           tx, ty);
                        cairo_stroke(cr);
                        draw_arrow_head(cr, tx, ty, M_PI, 6.5);

                        /* Prev : remonte du nœud suivant vers le nœud courant */
                        double pax = x_next + node_w;
                        double pay = y_next + node_h / 2.0 + 5.0;
                        double ptx = x_curr + node_w;
                        double pty = y_curr + node_h / 2.0 + 5.0;

                        if (is_dark) cairo_set_source_rgba(cr, 0.39, 0.82, 1.0, 0.85);
                        else cairo_set_source_rgba(cr, 0.2, 0.6, 0.95, 0.85);

                        cairo_move_to(cr, pax, pay);
                        cairo_curve_to(cr, pax + 20.0, pay,
                                           ptx + 20.0, pty,
                                           ptx, pty);
                        cairo_stroke(cr);
                        draw_arrow_head(cr, ptx, pty, M_PI, 6.5);
                    } else {
                        /* Simple liste : U-turn à droite */
                        double ax = x_curr + 70.0 + 15.0;
                        double ay = y_curr + node_h / 2.0;
                        double tx = x_next + node_w;
                        double ty = y_next + node_h / 2.0;

                        if (is_dark) cairo_set_source_rgba(cr, 0.04, 0.52, 1.0, 0.9);
                        else cairo_set_source_rgba(cr, 0.0, 0.48, 1.0, 0.9);

                        cairo_move_to(cr, ax, ay);
                        cairo_line_to(cr, x_curr + node_w, ay);
                        cairo_curve_to(cr, x_curr + node_w + 34.0, ay,
                                           tx + 34.0, ty,
                                           tx, ty);
                        cairo_stroke(cr);
                        draw_arrow_head(cr, tx, ty, M_PI, 6.5);
                    }
                } else {
                    /* Virage BORD GAUCHE (Ligne RTL → Ligne LTR en dessous) */
                    if (is_doubly) {
                        /* Next : sort à gauche, boucle et entre par la gauche du nœud suivant */
                        double ax = x_curr + 15.0;
                        double ay = y_curr + node_h / 2.0 - 5.0;
                        double tx = x_next;
                        double ty = y_next + node_h / 2.0 - 5.0;

                        if (is_dark) cairo_set_source_rgba(cr, 0.04, 0.52, 1.0, 0.9);
                        else cairo_set_source_rgba(cr, 0.0, 0.48, 1.0, 0.9);

                        cairo_move_to(cr, ax, ay);
                        cairo_line_to(cr, x_curr, ay);
                        cairo_curve_to(cr, x_curr - 35.0, ay,
                                           tx - 35.0, ty,
                                           tx, ty);
                        cairo_stroke(cr);
                        draw_arrow_head(cr, tx, ty, 0.0, 6.5);

                        /* Prev : remonte du nœud suivant vers le nœud courant */
                        double pax = x_next;
                        double pay = y_next + node_h / 2.0 + 5.0;
                        double ptx = x_curr;
                        double pty = y_curr + node_h / 2.0 + 5.0;

                        if (is_dark) cairo_set_source_rgba(cr, 0.39, 0.82, 1.0, 0.85);
                        else cairo_set_source_rgba(cr, 0.2, 0.6, 0.95, 0.85);

                        cairo_move_to(cr, pax, pay);
                        cairo_curve_to(cr, pax - 20.0, pay,
                                           ptx - 20.0, pty,
                                           ptx, pty);
                        cairo_stroke(cr);
                        draw_arrow_head(cr, ptx, pty, 0.0, 6.5);
                    } else {
                        /* Simple liste : U-turn à gauche */
                        double ax = x_curr + 15.0;
                        double ay = y_curr + node_h / 2.0;
                        double tx = x_next;
                        double ty = y_next + node_h / 2.0;

                        if (is_dark) cairo_set_source_rgba(cr, 0.04, 0.52, 1.0, 0.9);
                        else cairo_set_source_rgba(cr, 0.0, 0.48, 1.0, 0.9);

                        cairo_move_to(cr, ax, ay);
                        cairo_line_to(cr, x_curr, ay);
                        cairo_curve_to(cr, x_curr - 34.0, ay,
                                           tx - 34.0, ty,
                                           tx, ty);
                        cairo_stroke(cr);
                        draw_arrow_head(cr, tx, ty, 0.0, 6.5);
                    }
                }
            }
        }
    }

    /* 4. Flèche de retour pour Liste Circulaire ou indicateur NULL */
    if (draw_count > 0 && vnodes[draw_count - 1].alpha > 0.1) {
        double last_x = vnodes[draw_count - 1].x;
        double last_y = vnodes[draw_count - 1].y;
        int last_rtl = vnodes[draw_count - 1].rtl;
        int last_line = vnodes[draw_count - 1].line;

        double anchor_last_x;
        if (!last_rtl) {
            anchor_last_x = is_doubly ? (last_x + 95.0 + 15.0) : (last_x + 70.0 + 15.0);
        } else {
            anchor_last_x = last_x + 15.0;
        }
        double anchor_last_y = last_y + node_h / 2.0;

        if (is_circular && draw_count >= 1) {
            double first_x = vnodes[0].x;
            double first_y = vnodes[0].y + node_h / 2.0;
            double loop_bottom_y = last_y + node_h + 38.0;

            if (is_dark) cairo_set_source_rgba(cr, 0.2, 0.78, 0.35, 0.9);
            else cairo_set_source_rgba(cr, 0.15, 0.68, 0.30, 0.95);

            cairo_set_line_width(cr, 2.2);

            if (last_line == 0) {
                /* Sur une seule ligne : boucle sous les nœuds */
                cairo_move_to(cr, anchor_last_x, anchor_last_y);
                cairo_line_to(cr, anchor_last_x + 22.0, anchor_last_y);
                cairo_curve_to(cr, anchor_last_x + 38.0, anchor_last_y,
                                   anchor_last_x + 38.0, loop_bottom_y,
                                   anchor_last_x + 16.0, loop_bottom_y);
                cairo_line_to(cr, first_x - 16.0, loop_bottom_y);
                cairo_curve_to(cr, first_x - 36.0, loop_bottom_y,
                                   first_x - 36.0, first_y,
                                   first_x - 16.0, first_y);
                cairo_line_to(cr, first_x, first_y);
                cairo_stroke(cr);
                draw_arrow_head(cr, first_x, first_y, 0.0, 7.5);
            } else {
                /* Multi-lignes : boucle passant sous le dernier nœud et remontant le long du bord gauche */
                double out_x = last_rtl ? (anchor_last_x - 18.0) : (anchor_last_x + 18.0);
                cairo_move_to(cr, anchor_last_x, anchor_last_y);
                cairo_line_to(cr, out_x, anchor_last_y);
                cairo_curve_to(cr, out_x + (last_rtl ? -20.0 : 20.0), anchor_last_y,
                                   out_x + (last_rtl ? -20.0 : 20.0), loop_bottom_y,
                                   out_x, loop_bottom_y);
                cairo_line_to(cr, first_x - 22.0, loop_bottom_y);
                cairo_curve_to(cr, first_x - 42.0, loop_bottom_y,
                                   first_x - 42.0, first_y,
                                   first_x - 22.0, first_y);
                cairo_line_to(cr, first_x, first_y);
                cairo_stroke(cr);
                draw_arrow_head(cr, first_x, first_y, 0.0, 7.5);
            }

            cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_ITALIC, CAIRO_FONT_WEIGHT_NORMAL);
            cairo_set_font_size(cr, 11);
            cairo_move_to(cr, first_x - 10.0, loop_bottom_y + 15.0);
            cairo_show_text(cr, t(STR_LIST_CIRCULAR_RET));
        } else {
            /* Indicateur de terminaison NULL pour dernier nœud */
            if (is_dark) cairo_set_source_rgba(cr, 0.55, 0.55, 0.58, 0.8);
            else cairo_set_source_rgba(cr, 0.6, 0.6, 0.65, 0.85);

            if (!last_rtl) {
                double null_line_x = anchor_last_x + 26.0;
                cairo_move_to(cr, anchor_last_x, anchor_last_y);
                cairo_line_to(cr, null_line_x, anchor_last_y);
                cairo_stroke(cr);
                draw_arrow_head(cr, null_line_x, anchor_last_y, 0.0, 6.0);

                cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
                cairo_set_font_size(cr, 12);
                cairo_move_to(cr, null_line_x + 6.0, anchor_last_y + 4.5);
                cairo_show_text(cr, "NULL");
            } else {
                double null_line_x = anchor_last_x - 26.0;
                cairo_move_to(cr, anchor_last_x, anchor_last_y);
                cairo_line_to(cr, null_line_x, anchor_last_y);
                cairo_stroke(cr);
                draw_arrow_head(cr, null_line_x, anchor_last_y, M_PI, 6.0);

                cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
                cairo_set_font_size(cr, 12);
                cairo_move_to(cr, null_line_x - 38.0, anchor_last_y + 4.5);
                cairo_show_text(cr, "NULL");
            }

            /* Pour liste doublement chaînée : NULL à gauche de HEAD */
            if (is_doubly && draw_count > 0 && vnodes[0].alpha > 0.1) {
                double first_x = vnodes[0].x;
                double first_y = vnodes[0].y + node_h / 2.0;
                double prev_anchor_x = first_x + 15.0;
                double prev_null_x = first_x - 26.0;

                cairo_move_to(cr, prev_anchor_x, first_y);
                cairo_line_to(cr, prev_null_x, first_y);
                cairo_stroke(cr);
                draw_arrow_head(cr, prev_null_x, first_y, M_PI, 6.0);

                cairo_move_to(cr, prev_null_x - 38.0, first_y + 4.5);
                cairo_show_text(cr, "NULL");
            }
        }
    }

    /* 5. Dessin de chaque case Nœud structuré */
    for (size_t i = 0; i < draw_count; ++i) {
        if (vnodes[i].alpha <= 0.01) continue;

        double nx = vnodes[i].x;
        double ny = vnodes[i].y;
        double alpha = vnodes[i].alpha;
        int is_rtl = vnodes[i].rtl;

        cairo_save(cr);

        /* Halo d'animation (Recherche ou Parcours actif) */
        int is_current_search_node = (current_anim == ANIM_SEARCH || current_anim == ANIM_TRAVERSE) && (anim_search_current_idx == i);
        int is_target_found_node = (highlighted_node_idx == (int)i && highlighted_node_success == 1);
        int is_not_found_node    = (highlighted_node_idx == (int)i && highlighted_node_success == -1);

        if (is_current_search_node) {
            /* Pulsation lumineuse bleue/ambre */
            cairo_rounded_rect(cr, nx - 6, ny - 6, node_w + 12, node_h + 12, corner_r + 4);
            cairo_set_source_rgba(cr, 0.0, 0.48, 1.0, 0.35);
            cairo_fill(cr);
        } else if (is_target_found_node) {
            /* Halo vert éclatant Apple */
            cairo_rounded_rect(cr, nx - 6, ny - 6, node_w + 12, node_h + 12, corner_r + 4);
            cairo_set_source_rgba(cr, 0.2, 0.78, 0.35, 0.45);
            cairo_fill(cr);
        } else if (is_not_found_node) {
            /* Flash rouge doux */
            cairo_rounded_rect(cr, nx - 6, ny - 6, node_w + 12, node_h + 12, corner_r + 4);
            cairo_set_source_rgba(cr, 1.0, 0.23, 0.19, 0.4);
            cairo_fill(cr);
        }

        /* Ombre douce portée sous la case */
        cairo_rounded_rect(cr, nx + 1.0, ny + 2.5, node_w, node_h, corner_r);
        if (is_dark) cairo_set_source_rgba(cr, 0, 0, 0, 0.35 * alpha);
        else cairo_set_source_rgba(cr, 0, 0, 0, 0.07 * alpha);
        cairo_fill(cr);

        /* Corps de la case structurée */
        cairo_rounded_rect(cr, nx, ny, node_w, node_h, corner_r);
        if (vnodes[i].is_animating_node == -1) {
            /* Nœud en cours de suppression : teinte rouge douce */
            cairo_set_source_rgba(cr, 1.0, 0.9, 0.9, alpha);
        } else if (is_target_found_node) {
            cairo_set_source_rgba(cr, is_dark ? 0.12 : 0.92, is_dark ? 0.32 : 1.0, is_dark ? 0.18 : 0.94, alpha);
        } else {
            if (is_dark) cairo_set_source_rgba(cr, 0.17, 0.17, 0.18, alpha); /* #2C2C2E */
            else cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, alpha);
        }
        cairo_fill_preserve(cr);

        /* Bordure externe nette */
        if (is_target_found_node) {
            cairo_set_source_rgba(cr, 0.2, 0.78, 0.35, alpha);
            cairo_set_line_width(cr, 2.2);
        } else if (is_current_search_node) {
            cairo_set_source_rgba(cr, 0.0, 0.48, 1.0, alpha);
            cairo_set_line_width(cr, 2.2);
        } else if (vnodes[i].is_animating_node == 1) {
            cairo_set_source_rgba(cr, 0.0, 0.48, 1.0, alpha);
            cairo_set_line_width(cr, 2.0);
        } else {
            if (is_dark) cairo_set_source_rgba(cr, 0.28, 0.28, 0.30, alpha);
            else cairo_set_source_rgba(cr, 0.85, 0.85, 0.88, alpha);
            cairo_set_line_width(cr, 1.2);
        }
        cairo_stroke(cr);


        /* === Overlay de highlight pour l'animation de TRI === */
        if (anim_sort_all_green) {
            cairo_save(cr);
            cairo_rounded_rect(cr, nx, ny, node_w, node_h, corner_r);
            cairo_set_source_rgba(cr, 0.20, 0.78, 0.35, 0.28 * alpha);
            cairo_fill(cr);
            cairo_restore(cr);
        } else if (current_anim == ANIM_SORT) {
            int ni = (int)vnodes[i].orig_idx;
            if (ni == anim_sort_compare_a) {
                cairo_save(cr);
                cairo_rounded_rect(cr, nx - 4, ny - 4, node_w + 8, node_h + 8, corner_r + 3);
                cairo_set_source_rgba(cr, 0.00, 0.48, 1.00, 0.30 * alpha);
                cairo_fill(cr);
                cairo_rounded_rect(cr, nx, ny, node_w, node_h, corner_r);
                cairo_set_source_rgba(cr, 0.00, 0.48, 1.00, 0.85);
                cairo_set_line_width(cr, 2.5);
                cairo_stroke(cr);
                cairo_restore(cr);
            } else if (ni == anim_sort_compare_b) {
                cairo_save(cr);
                cairo_rounded_rect(cr, nx - 4, ny - 4, node_w + 8, node_h + 8, corner_r + 3);
                cairo_set_source_rgba(cr, 1.00, 0.58, 0.00, 0.30 * alpha);
                cairo_fill(cr);
                cairo_rounded_rect(cr, nx, ny, node_w, node_h, corner_r);
                cairo_set_source_rgba(cr, 1.00, 0.58, 0.00, 0.85);
                cairo_set_line_width(cr, 2.5);
                cairo_stroke(cr);
                cairo_restore(cr);
            }
        }

        /* Compartiments internes et points d'ancrage */
        if (is_doubly) {
            /* 3 Compartiments */
            if (is_dark) cairo_set_source_rgba(cr, 0.28, 0.28, 0.30, alpha);
            else cairo_set_source_rgba(cr, 0.88, 0.88, 0.90, alpha);
            cairo_set_line_width(cr, 1.0);

            /* Séparateur 1 (nx + 30) */
            cairo_move_to(cr, nx + 30.0, ny);
            cairo_line_to(cr, nx + 30.0, ny + node_h);
            cairo_stroke(cr);

            /* Séparateur 2 (nx + 90) */
            cairo_move_to(cr, nx + 90.0, ny);
            cairo_line_to(cr, nx + 90.0, ny + node_h);
            cairo_stroke(cr);

            /* Points d'ancrage : */
            if (!is_rtl) {
                /* Prev à gauche (nx + 15), Next à droite (nx + 105) */
                cairo_arc(cr, nx + 15.0, ny + node_h / 2.0, 3.8, 0, 2.0 * M_PI);
                if (is_dark) cairo_set_source_rgba(cr, 0.39, 0.82, 1.0, alpha);
                else cairo_set_source_rgba(cr, 0.2, 0.6, 0.95, alpha);
                cairo_fill(cr);

                cairo_arc(cr, nx + 105.0, ny + node_h / 2.0, 3.8, 0, 2.0 * M_PI);
                if (is_dark) cairo_set_source_rgba(cr, 0.04, 0.52, 1.0, alpha);
                else cairo_set_source_rgba(cr, 0.0, 0.48, 1.0, alpha);
                cairo_fill(cr);
            } else {
                /* Sens RTL : Next à gauche (nx + 15), Prev à droite (nx + 105) */
                cairo_arc(cr, nx + 15.0, ny + node_h / 2.0, 3.8, 0, 2.0 * M_PI);
                if (is_dark) cairo_set_source_rgba(cr, 0.04, 0.52, 1.0, alpha);
                else cairo_set_source_rgba(cr, 0.0, 0.48, 1.0, alpha);
                cairo_fill(cr);

                cairo_arc(cr, nx + 105.0, ny + node_h / 2.0, 3.8, 0, 2.0 * M_PI);
                if (is_dark) cairo_set_source_rgba(cr, 0.39, 0.82, 1.0, alpha);
                else cairo_set_source_rgba(cr, 0.2, 0.6, 0.95, alpha);
                cairo_fill(cr);
            }

            /* Valeur dans le compartiment central (nx + 30 à nx + 90, largeur 60) */
            char val_str[32];
            snprintf(val_str, sizeof(val_str), "%d", vnodes[i].val);
            cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
            cairo_set_font_size(cr, 16);
            if (is_dark) cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, alpha);
            else cairo_set_source_rgba(cr, 0.11, 0.11, 0.12, alpha);

            cairo_text_extents_t v_te;
            cairo_text_extents(cr, val_str, &v_te);
            double v_cx = nx + 30.0 + (60.0 - v_te.width) / 2.0;
            double v_cy = ny + node_h / 2.0 + v_te.height / 2.0 - 1.0;
            cairo_move_to(cr, v_cx, v_cy);
            cairo_show_text(cr, val_str);
        } else {
            /* 2 Compartiments */
            if (is_dark) cairo_set_source_rgba(cr, 0.28, 0.28, 0.30, alpha);
            else cairo_set_source_rgba(cr, 0.88, 0.88, 0.90, alpha);
            cairo_set_line_width(cr, 1.0);

            if (!is_rtl) {
                /* [ Valeur | next • ] */
                /* Séparateur à nx + 70 */
                cairo_move_to(cr, nx + 70.0, ny);
                cairo_line_to(cr, nx + 70.0, ny + node_h);
                cairo_stroke(cr);

                /* Point Next à nx + 85 */
                cairo_arc(cr, nx + 85.0, ny + node_h / 2.0, 4.0, 0, 2.0 * M_PI);
                if (is_dark) cairo_set_source_rgba(cr, 0.04, 0.52, 1.0, alpha);
                else cairo_set_source_rgba(cr, 0.0, 0.48, 1.0, alpha);
                cairo_fill(cr);

                /* Valeur dans compartiment gauche (0 à 70) */
                char val_str[32];
                snprintf(val_str, sizeof(val_str), "%d", vnodes[i].val);
                cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
                cairo_set_font_size(cr, 16);
                if (is_dark) cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, alpha);
                else cairo_set_source_rgba(cr, 0.11, 0.11, 0.12, alpha);

                cairo_text_extents_t v_te;
                cairo_text_extents(cr, val_str, &v_te);
                double v_cx = nx + (70.0 - v_te.width) / 2.0;
                double v_cy = ny + node_h / 2.0 + v_te.height / 2.0 - 1.0;
                cairo_move_to(cr, v_cx, v_cy);
                cairo_show_text(cr, val_str);
            } else {
                /* [ • next | Valeur ] */
                /* Séparateur à nx + 30 */
                cairo_move_to(cr, nx + 30.0, ny);
                cairo_line_to(cr, nx + 30.0, ny + node_h);
                cairo_stroke(cr);

                /* Point Next à nx + 15 */
                cairo_arc(cr, nx + 15.0, ny + node_h / 2.0, 4.0, 0, 2.0 * M_PI);
                if (is_dark) cairo_set_source_rgba(cr, 0.04, 0.52, 1.0, alpha);
                else cairo_set_source_rgba(cr, 0.0, 0.48, 1.0, alpha);
                cairo_fill(cr);

                /* Valeur dans compartiment droit (30 à 100) */
                char val_str[32];
                snprintf(val_str, sizeof(val_str), "%d", vnodes[i].val);
                cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
                cairo_set_font_size(cr, 16);
                if (is_dark) cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, alpha);
                else cairo_set_source_rgba(cr, 0.11, 0.11, 0.12, alpha);

                cairo_text_extents_t v_te;
                cairo_text_extents(cr, val_str, &v_te);
                double v_cx = nx + 30.0 + (70.0 - v_te.width) / 2.0;
                double v_cy = ny + node_h / 2.0 + v_te.height / 2.0 - 1.0;
                cairo_move_to(cr, v_cx, v_cy);
                cairo_show_text(cr, val_str);
            }
        }

        /* Repère de l'index [i] au-dessus de la case */
        char idx_str[32];
        snprintf(idx_str, sizeof(idx_str), "[%zu]", i);
        cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
        cairo_set_font_size(cr, 11);
        if (is_dark) cairo_set_source_rgba(cr, 0.55, 0.55, 0.58, alpha);
        else cairo_set_source_rgba(cr, 0.55, 0.55, 0.58, alpha);

        cairo_text_extents_t ite;
        cairo_text_extents(cr, idx_str, &ite);
        cairo_move_to(cr, nx + (node_w - ite.width) / 2.0, ny - 8.0);
        cairo_show_text(cr, idx_str);

        /* Badges HEAD et TAIL */
        if (i == 0) {
            /* Badge HEAD */
            double bw = 46.0;
            double bh = 18.0;
            double bx = nx + (node_w - bw) / 2.0;
            double by = ny - 40.0;

            cairo_rounded_rect(cr, bx, by, bw, bh, 5.0);
            cairo_set_source_rgba(cr, 0.2, 0.78, 0.35, alpha); /* Vert Apple */
            cairo_fill(cr);

            cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
            cairo_set_font_size(cr, 10);
            cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, alpha);
            cairo_move_to(cr, bx + 7.5, by + 12.5);
            cairo_show_text(cr, "HEAD");
        }
        if (i == draw_count - 1 && draw_count > 1) {
            /* Badge TAIL */
            double bw = 44.0;
            double bh = 18.0;
            double bx = nx + (node_w - bw) / 2.0;
            double by = ny - 40.0;

            cairo_rounded_rect(cr, bx, by, bw, bh, 5.0);
            cairo_set_source_rgba(cr, 1.0, 0.58, 0.0, alpha); /* Orange Apple */
            cairo_fill(cr);

            cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
            cairo_set_font_size(cr, 10);
            cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, alpha);
            cairo_move_to(cr, bx + 8.5, by + 12.5);
            cairo_show_text(cr, "TAIL");
        }

        cairo_restore(cr);
    }

    if (arr_vals) free(arr_vals);
    /* Reset du flash vert apres affichage */
    if (anim_sort_all_green) {
        anim_sort_all_green = 0;
    }

    if (vnodes) free(vnodes);
}

/* ─── Callbacks des actions utilisateur ─── */

static void on_field_text_changed(GtkEditable *e, gpointer d) {
    (void)e; (void)d;
    sync_listes_controls_state();
}

static void on_delete_spin_changed(GtkSpinButton *s, gpointer d) {
    (void)s; (void)d;
    sync_listes_controls_state();
}

static void on_btn_stop_anim_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (current_anim == ANIM_IDLE) return;
    stop_listes_animation();
    highlighted_node_idx = -1;
    highlighted_node_success = 0;
    update_info_bar("O(1)", 1, t(STR_LIST_STATUS_STOPPED));
    if (da_listes) gtk_widget_queue_draw(da_listes);
}

static void on_type_changed(GObject *o, GParamSpec *p, gpointer d) {
    (void)o; (void)p; (void)d;
    guint sel = gtk_drop_down_get_selected(dd_type_liste);
    if (sel <= 2 && liste_active) {
        stop_listes_animation();
        liste_changer_type(liste_active, (TypeListe)sel);
        sync_listes_controls_state();
        rafraichir_dimensions_da();
        update_info_bar("O(1)", 1, t(STR_LIST_STATUS_TYPE_OK));
    }
}

static void on_btn_gen_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!liste_active) return;
    stop_listes_animation();
    liste_initialiser_aleatoire(liste_active, 6);
    highlighted_node_idx = -1;
    sync_listes_controls_state();
    rafraichir_dimensions_da();
    update_info_bar("O(n)", 0, t(STR_LIST_STATUS_GEN_OK));
}

static void on_btn_clear_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!liste_active) return;
    stop_listes_animation();
    liste_vider(liste_active);
    highlighted_node_idx = -1;
    sync_listes_controls_state();
    rafraichir_dimensions_da();
    update_info_bar("O(n)", 0, t(STR_LIST_STATUS_EMPTY));
}

static void on_init_entry_activate(GtkEntry *e, gpointer d) {
    (void)d;
    if (!liste_active) return;
    const char *text = gtk_editable_get_text(GTK_EDITABLE(e));
    if (!text || strlen(text) == 0) {
        update_info_bar("O(1)", 1, t(STR_ERR_INVALID_INT));
        return;
    }
    stop_listes_animation();
    if (liste_initialiser_chaine(liste_active, text)) {
        highlighted_node_idx = -1;
        sync_listes_controls_state();
        rafraichir_dimensions_da();
        update_info_bar("O(n)", 0, t(STR_LIST_STATUS_INIT_OK));
    } else {
        update_info_bar("O(1)", 1, t(STR_ERR_INVALID_INT));
    }
}

static void on_insert_pos_changed(GObject *o, GParamSpec *p, gpointer d) {
    (void)o; (void)p; (void)d;
    guint sel = gtk_drop_down_get_selected(dd_insert_pos);
    if (spin_insert_k) {
        gtk_widget_set_visible(spin_insert_k, sel == 2);
    }
}

static void on_delete_mode_changed(GObject *o, GParamSpec *p, gpointer d) {
    (void)o; (void)p; (void)d;
    guint sel = gtk_drop_down_get_selected(dd_delete_mode);
    if (entry_delete_val && spin_delete_k) {
        gtk_widget_set_visible(entry_delete_val, sel == 0);
        gtk_widget_set_visible(spin_delete_k, sel == 1);
    }
    sync_listes_controls_state();
}

static void on_btn_insert_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!liste_active) return;

    const char *str_val = gtk_editable_get_text(GTK_EDITABLE(entry_insert_val));
    int val = 0;
    if (!val_parse_int(str_val, &val)) {
        update_info_bar("O(1)", 1, t(STR_ERR_INVALID_INT));
        return;
    }

    guint pos_sel = gtk_drop_down_get_selected(dd_insert_pos);
    size_t target_idx = 0;
    if (pos_sel == 1) {
        target_idx = liste_active->n;
    } else if (pos_sel == 2) {
        int k = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(spin_insert_k));
        if (k < 0 || (size_t)k > liste_active->n) {
            update_info_bar("O(1)", 1, t(STR_LIST_ERR_INDEX));
            return;
        }
        target_idx = (size_t)k;
    }

    anim_insert_val = val;
    anim_insert_idx = target_idx;
    demarrer_animation(ANIM_INSERT, 650000);
}

static void on_btn_delete_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!liste_active || liste_active->n == 0) {
        update_info_bar("O(1)", 1, t(STR_LIST_STATUS_EMPTY));
        return;
    }

    guint mode_sel = gtk_drop_down_get_selected(dd_delete_mode);
    size_t target_idx = 0;

    if (mode_sel == 0) {
        /* Par valeur */
        const char *str_val = gtk_editable_get_text(GTK_EDITABLE(entry_delete_val));
        int val = 0;
        if (!val_parse_int(str_val, &val)) {
            update_info_bar("O(1)", 1, t(STR_ERR_INVALID_INT));
            return;
        }
        size_t found_idx = 0;
        if (!liste_rechercher(liste_active, val, &found_idx)) {
            update_info_bar("O(n)", 0, t(STR_LIST_STATUS_NOT_FOUND));
            return;
        }
        target_idx = found_idx;
    } else {
        /* Par position */
        int k = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(spin_delete_k));
        if (k < 0 || (size_t)k >= liste_active->n) {
            update_info_bar("O(1)", 1, t(STR_LIST_ERR_INDEX));
            return;
        }
        target_idx = (size_t)k;
    }

    Noeud *node = liste_get_noeud(liste_active, target_idx);
    anim_delete_val = node ? node->val : 0;
    anim_delete_idx = target_idx;
    demarrer_animation(ANIM_DELETE, 650000);
}

static void on_btn_search_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!liste_active || liste_active->n == 0) {
        update_info_bar("O(1)", 1, t(STR_LIST_STATUS_EMPTY));
        return;
    }

    const char *str_val = gtk_editable_get_text(GTK_EDITABLE(entry_search_val));
    int val = 0;
    if (!val_parse_int(str_val, &val)) {
        update_info_bar("O(1)", 1, t(STR_ERR_INVALID_INT));
        return;
    }

    anim_search_target = val;
    anim_is_backward = 0;

    size_t found_idx = 0;
    if (liste_rechercher(liste_active, val, &found_idx)) {
        anim_search_found = 1;
        anim_search_found_idx = found_idx;
        anim_search_total_steps = found_idx + 1;
    } else {
        anim_search_found = 0;
        anim_search_total_steps = liste_active->n;
    }

    gint64 total_time_us = (gint64)anim_search_total_steps * 320000;
    if (total_time_us > 2500000) total_time_us = 2500000;

    demarrer_animation(ANIM_SEARCH, total_time_us);
}

static void on_btn_traverse_fwd_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!liste_active || liste_active->n == 0) {
        update_info_bar("O(1)", 1, t(STR_LIST_STATUS_EMPTY));
        return;
    }

    anim_is_backward = 0;
    anim_search_found = 0;
    anim_search_total_steps = liste_active->n;

    gint64 total_time_us = (gint64)anim_search_total_steps * 280000;
    if (total_time_us > 3000000) total_time_us = 3000000;

    demarrer_animation(ANIM_TRAVERSE, total_time_us);
}

static void on_btn_traverse_bwd_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!liste_active || liste_active->n == 0 || liste_active->type != LISTE_DOUBLEMENT_CHAINEE) {
        return;
    }

    anim_is_backward = 1;
    anim_search_found = 0;
    anim_search_total_steps = liste_active->n;

    gint64 total_time_us = (gint64)anim_search_total_steps * 280000;
    if (total_time_us > 3000000) total_time_us = 3000000;

    demarrer_animation(ANIM_TRAVERSE, total_time_us);
}

static void on_speed_changed(GtkRange *range, gpointer user_data) {
    (void)user_data;
    double val = gtk_range_get_value(range);
    anim_speed_factor = val;
    if (lbl_speed_val) {
        char buf[32];
        snprintf(buf, sizeof(buf), "%.1fx", val);
        gtk_label_set_text(GTK_LABEL(lbl_speed_val), buf);
    }
}

static void on_btn_sort_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!liste_active || liste_active->n < 2) {
        update_info_bar("O(n\xc2\xb2)", 0, t(STR_LIST_STATUS_EMPTY));
        return;
    }
    if (current_anim != ANIM_IDLE) return;

    size_t export_n = 0;
    int *arr = liste_exporter_tableau(liste_active, &export_n);
    if (!arr || export_n == 0) { free(arr); return; }

    if (anim_sort_array) { free(anim_sort_array); anim_sort_array = NULL; }
    anim_sort_array        = arr;
    anim_sort_n            = export_n;
    anim_sort_step         = 0;
    anim_sort_comparisons  = 0;
    anim_sort_swaps        = 0;
    anim_sort_all_green    = 0;
    anim_sort_compare_a    = 0;
    anim_sort_compare_b    = 1;
    anim_sort_swap_a       = -1;
    anim_sort_swap_b       = -1;
    anim_sort_swap_progress = 0.0;
    anim_sort_total_steps  = (export_n * (export_n - 1)) / 2;
    anim_sort_ascending    = (gtk_drop_down_get_selected(dd_sort_order) == 0) ? 1 : 0;

    current_anim       = ANIM_SORT;
    anim_start_time_us = 0;
    sync_listes_controls_state();
    if (tick_callback_id != 0) {
        gtk_widget_remove_tick_callback(da_listes, tick_callback_id);
        tick_callback_id = 0;
    }
    tick_callback_id = gtk_widget_add_tick_callback(da_listes, on_animation_tick, NULL, NULL);
    gtk_widget_queue_draw(da_listes);

    char sort_msg[192];
    snprintf(sort_msg, sizeof(sort_msg), t(STR_LIST_STATUS_SORT_PROGRESS),
             t(STR_LIST_SORT_ALGO_BUBBLE), anim_sort_comparisons, anim_sort_swaps);
    update_info_bar("O(n\xc2\xb2)", 0, sort_msg);
}


/* ─── Construction de l'interface (GTK4) ─── */

GtkWidget* gui_listes_creer_vue(void) {
    if (!liste_active) {
        liste_active = liste_creer(LISTE_SIMPLEMENT_CHAINEE);
        /* Initialisation par défaut avec 5 nœuds esthétiques */
        liste_inserer_fin(liste_active, 10);
        liste_inserer_fin(liste_active, 25);
        liste_inserer_fin(liste_active, 42);
        liste_inserer_fin(liste_active, 77);
        liste_inserer_fin(liste_active, 99);
    }

    /* Conteneur principal horizontal (Gauche 28% / Droite 72%) */
    GtkWidget *main_hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);

    /* ══════════════════════════════════════════════════════════════════════
       VOLET DE GAUCHE : CONTRÔLES (~25% de largeur, 240px)
       ══════════════════════════════════════════════════════════════════════ */
    GtkWidget *scrolled_left = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled_left), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_size_request(scrolled_left, 295, -1);
    gtk_widget_set_hexpand(scrolled_left, FALSE);
    gtk_widget_add_css_class(scrolled_left, "panel-left-listes");

    GtkWidget *left_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_set_margin_start(left_box, 10);
    gtk_widget_set_margin_end(left_box, 10);
    gtk_widget_set_margin_top(left_box, 8);
    gtk_widget_set_margin_bottom(left_box, 10);

    /* CARTE TYPE DE LISTE */
    GtkWidget *card_type = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_widget_add_css_class(card_type, "macos-card");

    lbl_type_title = gtk_label_new(t(STR_LIST_TYPE_TITLE));
    gtk_widget_add_css_class(lbl_type_title, "section-header");
    gtk_widget_set_halign(lbl_type_title, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(card_type), lbl_type_title);

    const char *types_items[] = {
        t(STR_LIST_TYPE_SLIST),
        t(STR_LIST_TYPE_DLIST),
        t(STR_LIST_TYPE_CLIST),
        NULL
    };
    dd_type_liste = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(types_items)), NULL));
    gtk_drop_down_set_selected(dd_type_liste, 0);
    g_signal_connect(dd_type_liste, "notify::selected", G_CALLBACK(on_type_changed), NULL);
    gtk_box_append(GTK_BOX(card_type), GTK_WIDGET(dd_type_liste));
    gtk_box_append(GTK_BOX(left_box), card_type);

    /* 01. CARTE INITIALISATION */
    GtkWidget *card_init = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_widget_add_css_class(card_init, "macos-card");

    lbl_init_title = gui_util_create_section_header(1, t(STR_LIST_SEC_INIT));
    gtk_box_append(GTK_BOX(card_init), lbl_init_title);

    entry_init_vals = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_init_vals), t(STR_LIST_PH_INIT));
    g_signal_connect(entry_init_vals, "activate", G_CALLBACK(on_init_entry_activate), NULL);
    gtk_box_append(GTK_BOX(card_init), entry_init_vals);

    GtkWidget *init_btns_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_set_homogeneous(GTK_BOX(init_btns_row), TRUE);

    btn_init_gen = gtk_button_new_with_label(t(STR_LIST_BTN_GENERATE));
    gtk_widget_add_css_class(btn_init_gen, "btn-action");
    g_signal_connect(btn_init_gen, "clicked", G_CALLBACK(on_btn_gen_clicked), NULL);

    btn_init_clear = gtk_button_new_with_label(t(STR_LIST_BTN_CLEAR));
    gtk_widget_add_css_class(btn_init_clear, "btn-action");
    g_signal_connect(btn_init_clear, "clicked", G_CALLBACK(on_btn_clear_clicked), NULL);

    gtk_box_append(GTK_BOX(init_btns_row), btn_init_gen);
    gtk_box_append(GTK_BOX(init_btns_row), btn_init_clear);
    gtk_box_append(GTK_BOX(card_init), init_btns_row);
    gtk_box_append(GTK_BOX(left_box), card_init);

    /* 02. CARTE INSERTION */
    GtkWidget *card_insert = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_widget_add_css_class(card_insert, "macos-card");

    lbl_insert_title = gui_util_create_section_header(2, t(STR_LIST_SEC_INSERT));
    gtk_box_append(GTK_BOX(card_insert), lbl_insert_title);

    GtkWidget *insert_row1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    lbl_insert_v_lbl = gtk_label_new(t(STR_LIST_LBL_VAL));
    gtk_widget_add_css_class(lbl_insert_v_lbl, "field-label");
    entry_insert_val = gtk_entry_new();
    gtk_editable_set_text(GTK_EDITABLE(entry_insert_val), "42");
    gtk_widget_set_hexpand(entry_insert_val, TRUE);
    g_signal_connect(entry_insert_val, "changed", G_CALLBACK(on_field_text_changed), NULL);
    gtk_box_append(GTK_BOX(insert_row1), lbl_insert_v_lbl);
    gtk_box_append(GTK_BOX(insert_row1), entry_insert_val);
    gtk_box_append(GTK_BOX(card_insert), insert_row1);

    const char *pos_items[] = {
        t(STR_LIST_POS_HEAD),
        t(STR_LIST_POS_TAIL),
        t(STR_LIST_POS_INDEX),
        NULL
    };
    dd_insert_pos = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(pos_items)), NULL));
    gtk_drop_down_set_selected(dd_insert_pos, 0);
    g_signal_connect(dd_insert_pos, "notify::selected", G_CALLBACK(on_insert_pos_changed), NULL);
    gtk_box_append(GTK_BOX(card_insert), GTK_WIDGET(dd_insert_pos));

    spin_insert_k = gtk_spin_button_new_with_range(0, 1000, 1);
    gtk_widget_set_visible(spin_insert_k, FALSE);
    gtk_box_append(GTK_BOX(card_insert), spin_insert_k);

    btn_action_insert = gtk_button_new_with_label(t(STR_BTN_INSERT));
    gtk_widget_add_css_class(btn_action_insert, "btn-action-primary");
    g_signal_connect(btn_action_insert, "clicked", G_CALLBACK(on_btn_insert_clicked), NULL);
    gtk_box_append(GTK_BOX(card_insert), btn_action_insert);
    gtk_box_append(GTK_BOX(left_box), card_insert);

    /* 03. CARTE SUPPRESSION */
    GtkWidget *card_delete = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_widget_add_css_class(card_delete, "macos-card");

    lbl_delete_title = gui_util_create_section_header(3, t(STR_LIST_SEC_DELETE));
    gtk_box_append(GTK_BOX(card_delete), lbl_delete_title);

    const char *del_mode_items[] = {
        t(STR_LIST_DEL_BY_VAL),
        t(STR_LIST_DEL_BY_POS),
        NULL
    };
    dd_delete_mode = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(del_mode_items)), NULL));
    gtk_drop_down_set_selected(dd_delete_mode, 0);
    g_signal_connect(dd_delete_mode, "notify::selected", G_CALLBACK(on_delete_mode_changed), NULL);
    gtk_box_append(GTK_BOX(card_delete), GTK_WIDGET(dd_delete_mode));

    entry_delete_val = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_delete_val), t(STR_LIST_PH_DEL_VAL));
    g_signal_connect(entry_delete_val, "changed", G_CALLBACK(on_field_text_changed), NULL);
    gtk_box_append(GTK_BOX(card_delete), entry_delete_val);

    spin_delete_k = gtk_spin_button_new_with_range(0, 1000, 1);
    gtk_widget_set_visible(spin_delete_k, FALSE);
    g_signal_connect(spin_delete_k, "value-changed", G_CALLBACK(on_delete_spin_changed), NULL);
    gtk_box_append(GTK_BOX(card_delete), spin_delete_k);

    btn_action_delete = gtk_button_new_with_label(t(STR_BTN_DELETE));
    gtk_widget_add_css_class(btn_action_delete, "btn-action");
    gtk_widget_add_css_class(btn_action_delete, "btn-action-delete");
    g_signal_connect(btn_action_delete, "clicked", G_CALLBACK(on_btn_delete_clicked), NULL);
    gtk_box_append(GTK_BOX(card_delete), btn_action_delete);
    gtk_box_append(GTK_BOX(left_box), card_delete);

    /* 04. CARTE RECHERCHE & PARCOURS */
    GtkWidget *card_search = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_widget_add_css_class(card_search, "macos-card");

    lbl_search_title = gui_util_create_section_header(4, t(STR_LIST_SEC_SEARCH));
    gtk_box_append(GTK_BOX(card_search), lbl_search_title);

    GtkWidget *search_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    entry_search_val = gtk_entry_new();
    gtk_editable_set_text(GTK_EDITABLE(entry_search_val), "42");
    gtk_widget_set_hexpand(entry_search_val, TRUE);
    g_signal_connect(entry_search_val, "changed", G_CALLBACK(on_field_text_changed), NULL);

    btn_action_search = gtk_button_new_with_label(t(STR_LIST_BTN_SEARCH));
    gtk_widget_add_css_class(btn_action_search, "btn-action");
    g_signal_connect(btn_action_search, "clicked", G_CALLBACK(on_btn_search_clicked), NULL);

    gtk_box_append(GTK_BOX(search_row), entry_search_val);
    gtk_box_append(GTK_BOX(search_row), btn_action_search);
    gtk_box_append(GTK_BOX(card_search), search_row);

    GtkWidget *traverse_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_set_homogeneous(GTK_BOX(traverse_row), TRUE);

    btn_traverse_fwd = gtk_button_new_with_label(t(STR_LIST_BTN_TRAVERSE_FWD));
    gtk_widget_add_css_class(btn_traverse_fwd, "btn-action");
    g_signal_connect(btn_traverse_fwd, "clicked", G_CALLBACK(on_btn_traverse_fwd_clicked), NULL);

    btn_traverse_bwd = gtk_button_new_with_label(t(STR_LIST_BTN_TRAVERSE_BWD));
    gtk_widget_add_css_class(btn_traverse_bwd, "btn-action");
    gtk_widget_set_sensitive(btn_traverse_bwd, FALSE); /* Activé uniquement si doublement chaînée */
    g_signal_connect(btn_traverse_bwd, "clicked", G_CALLBACK(on_btn_traverse_bwd_clicked), NULL);

    gtk_box_append(GTK_BOX(traverse_row), btn_traverse_fwd);
    gtk_box_append(GTK_BOX(traverse_row), btn_traverse_bwd);
    gtk_box_append(GTK_BOX(card_search), traverse_row);
    gtk_box_append(GTK_BOX(left_box), card_search);

    /* 05. CARTE TRI DE LA LISTE */
    GtkWidget *card_sort = gtk_box_new(GTK_ORIENTATION_VERTICAL, 5);
    gtk_widget_add_css_class(card_sort, "macos-card");

    lbl_sort_title = gui_util_create_section_header(5, t(STR_LIST_SEC_SORT));
    gtk_box_append(GTK_BOX(card_sort), lbl_sort_title);

    const char *sort_order_items[] = { t(STR_LIST_SORT_ASC), t(STR_LIST_SORT_DESC), NULL };
    dd_sort_order = GTK_DROP_DOWN(gtk_drop_down_new(
        G_LIST_MODEL(gtk_string_list_new(sort_order_items)), NULL));
    gtk_drop_down_set_selected(dd_sort_order, 0);
    gtk_box_append(GTK_BOX(card_sort), GTK_WIDGET(dd_sort_order));

    btn_action_sort = gtk_button_new_with_label(t(STR_LIST_BTN_SORT));
    gtk_widget_add_css_class(btn_action_sort, "btn-action-primary");
    g_signal_connect(btn_action_sort, "clicked", G_CALLBACK(on_btn_sort_clicked), NULL);
    gtk_box_append(GTK_BOX(card_sort), btn_action_sort);

    gtk_box_append(GTK_BOX(left_box), card_sort);

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled_left), left_box);
    gtk_box_append(GTK_BOX(main_hbox), scrolled_left);

    /* ══════════════════════════════════════════════════════════════════════
       ZONE DE DROITE : VISUALISATION CAIRO & BARRE D'INFOS (~72% de largeur)
       ══════════════════════════════════════════════════════════════════════ */
    GtkWidget *right_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_hexpand(right_box, TRUE);
    gtk_widget_set_vexpand(right_box, TRUE);

    /* 1. Zone Scrolled Cairo */
    scrolled_da = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled_da), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_hexpand(scrolled_da, TRUE);
    gtk_widget_set_vexpand(scrolled_da, TRUE);

    da_listes = gtk_drawing_area_new();
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(da_listes), on_draw_listes, NULL, NULL);
    rafraichir_dimensions_da();

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled_da), da_listes);
    gtk_box_append(GTK_BOX(right_box), scrolled_da);

    /* 2. Barre d'informations + vitesse + Stopper sous le canvas */
    GtkWidget *info_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_widget_add_css_class(info_bar, "listes-info-bar");
    gtk_widget_set_margin_start(info_bar, 14);
    gtk_widget_set_margin_end(info_bar, 14);
    gtk_widget_set_margin_top(info_bar, 6);
    gtk_widget_set_margin_bottom(info_bar, 8);

    lbl_stat_n = gtk_label_new("Nœuds : 5");
    gtk_widget_add_css_class(lbl_stat_n, "badge-stat-n");

    lbl_stat_complexity = gtk_label_new("O(1)");
    gtk_widget_add_css_class(lbl_stat_complexity, "badge-complexity");
    gtk_widget_add_css_class(lbl_stat_complexity, "badge-o1");

    lbl_stat_msg = gtk_label_new(t(STR_LIST_STATUS_READY));
    gtk_widget_add_css_class(lbl_stat_msg, "badge-stat-msg");
    gtk_widget_set_hexpand(lbl_stat_msg, TRUE);
    gtk_widget_set_halign(lbl_stat_msg, GTK_ALIGN_START);

    btn_stop_anim = gtk_button_new_with_label(t(STR_LIST_BTN_STOP));
    gtk_widget_add_css_class(btn_stop_anim, "btn-stop");
    gtk_widget_set_sensitive(btn_stop_anim, FALSE);
    g_signal_connect(btn_stop_anim, "clicked", G_CALLBACK(on_btn_stop_anim_clicked), NULL);

    GtkWidget *speed_sep = gtk_separator_new(GTK_ORIENTATION_VERTICAL);

    lbl_speed_title = gtk_label_new(t(STR_LIST_SPEED_LBL));
    gtk_widget_add_css_class(lbl_speed_title, "field-label");
    gtk_widget_set_margin_top(lbl_speed_title, 0);
    gtk_widget_set_margin_bottom(lbl_speed_title, 0);

    scale_speed = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.5, 2.5, 0.1);
    gtk_range_set_value(GTK_RANGE(scale_speed), 1.0);
    gtk_widget_set_size_request(scale_speed, 115, -1);
    g_signal_connect(scale_speed, "value-changed", G_CALLBACK(on_speed_changed), NULL);

    lbl_speed_val = gtk_label_new("1.0x");
    gtk_widget_add_css_class(lbl_speed_val, "field-label");
    gtk_widget_set_margin_top(lbl_speed_val, 0);
    gtk_widget_set_margin_bottom(lbl_speed_val, 0);
    gtk_widget_set_size_request(lbl_speed_val, 36, -1);

    gtk_box_append(GTK_BOX(info_bar), lbl_stat_n);
    gtk_box_append(GTK_BOX(info_bar), lbl_stat_complexity);
    gtk_box_append(GTK_BOX(info_bar), lbl_stat_msg);
    gtk_box_append(GTK_BOX(info_bar), btn_stop_anim);
    gtk_box_append(GTK_BOX(info_bar), speed_sep);
    gtk_box_append(GTK_BOX(info_bar), lbl_speed_title);
    gtk_box_append(GTK_BOX(info_bar), scale_speed);
    gtk_box_append(GTK_BOX(info_bar), lbl_speed_val);
    gtk_box_append(GTK_BOX(right_box), info_bar);

    gtk_box_append(GTK_BOX(main_hbox), right_box);

    sync_listes_controls_state();
    update_info_bar("O(1)", 1, t(STR_LIST_STATUS_READY));
    return main_hbox;
}

/* ─── Actualisation multilingue dynamique ─── */

void gui_listes_actualiser_langue(void) {
    if (lbl_type_title)   gtk_label_set_text(GTK_LABEL(lbl_type_title), t(STR_LIST_TYPE_TITLE));
    if (lbl_init_title)   gui_util_update_section_header(lbl_init_title, 1, t(STR_LIST_SEC_INIT));
    if (entry_init_vals)  gtk_entry_set_placeholder_text(GTK_ENTRY(entry_init_vals), t(STR_LIST_PH_INIT));
    if (btn_init_gen)     gtk_button_set_label(GTK_BUTTON(btn_init_gen), t(STR_LIST_BTN_GENERATE));
    if (btn_init_clear)   gtk_button_set_label(GTK_BUTTON(btn_init_clear), t(STR_LIST_BTN_CLEAR));

    if (lbl_insert_title) gui_util_update_section_header(lbl_insert_title, 2, t(STR_LIST_SEC_INSERT));
    if (lbl_insert_v_lbl) gtk_label_set_text(GTK_LABEL(lbl_insert_v_lbl), t(STR_LIST_LBL_VAL));
    if (btn_action_insert)gtk_button_set_label(GTK_BUTTON(btn_action_insert), t(STR_BTN_INSERT));

    if (lbl_delete_title) gui_util_update_section_header(lbl_delete_title, 3, t(STR_LIST_SEC_DELETE));
    if (btn_action_delete)gtk_button_set_label(GTK_BUTTON(btn_action_delete), t(STR_BTN_DELETE));

    if (lbl_search_title) gui_util_update_section_header(lbl_search_title, 4, t(STR_LIST_SEC_SEARCH));
    if (btn_action_search)gtk_button_set_label(GTK_BUTTON(btn_action_search), t(STR_LIST_BTN_SEARCH));
    if (btn_traverse_fwd) gtk_button_set_label(GTK_BUTTON(btn_traverse_fwd), t(STR_LIST_BTN_TRAVERSE_FWD));
    if (btn_traverse_bwd) gtk_button_set_label(GTK_BUTTON(btn_traverse_bwd), t(STR_LIST_BTN_TRAVERSE_BWD));

    if (lbl_speed_title)  gtk_label_set_text(GTK_LABEL(lbl_speed_title), t(STR_LIST_SPEED_LBL));
    if (btn_stop_anim)    gtk_button_set_label(GTK_BUTTON(btn_stop_anim), t(STR_LIST_BTN_STOP));
    if (lbl_stat_n && liste_active) {
        char nbuf[64];
        snprintf(nbuf, sizeof(nbuf), "%s  %zu", t(STR_LIST_INFO_NODES), liste_active->n);
        gtk_label_set_text(GTK_LABEL(lbl_stat_n), nbuf);
    }

    /* Actualisation des listes déroulantes */
    if (dd_type_liste) {
        guint sel = gtk_drop_down_get_selected(dd_type_liste);
        const char *t_opts[4];
        t_opts[0] = t(STR_LIST_TYPE_SLIST);
        t_opts[1] = t(STR_LIST_TYPE_DLIST);
        t_opts[2] = t(STR_LIST_TYPE_CLIST);
        t_opts[3] = NULL;
        gtk_drop_down_set_model(dd_type_liste, G_LIST_MODEL(gtk_string_list_new(t_opts)));
        gtk_drop_down_set_selected(dd_type_liste, sel);
    }

    if (dd_insert_pos) {
        guint sel = gtk_drop_down_get_selected(dd_insert_pos);
        const char *p_opts[4];
        p_opts[0] = t(STR_LIST_POS_HEAD);
        p_opts[1] = t(STR_LIST_POS_TAIL);
        p_opts[2] = t(STR_LIST_POS_INDEX);
        p_opts[3] = NULL;
        gtk_drop_down_set_model(dd_insert_pos, G_LIST_MODEL(gtk_string_list_new(p_opts)));
        gtk_drop_down_set_selected(dd_insert_pos, sel);
    }

    if (dd_delete_mode) {
        guint sel = gtk_drop_down_get_selected(dd_delete_mode);
        const char *d_opts[3];
        d_opts[0] = t(STR_LIST_DEL_BY_VAL);
        d_opts[1] = t(STR_LIST_DEL_BY_POS);
        d_opts[2] = NULL;
        gtk_drop_down_set_model(dd_delete_mode, G_LIST_MODEL(gtk_string_list_new(d_opts)));
        gtk_drop_down_set_selected(dd_delete_mode, sel);
    }

    if (entry_delete_val) {
        gtk_entry_set_placeholder_text(GTK_ENTRY(entry_delete_val), t(STR_LIST_PH_DEL_VAL));
    }

    if (da_listes) {
        gtk_widget_queue_draw(da_listes);
    }

    if (lbl_sort_title)   gui_util_update_section_header(lbl_sort_title, 5, t(STR_LIST_SEC_SORT));
    if (btn_action_sort)  gtk_button_set_label(GTK_BUTTON(btn_action_sort), t(STR_LIST_BTN_SORT));
    if (dd_sort_order) {
        guint sel_sort = gtk_drop_down_get_selected(dd_sort_order);
        const char *s_opts[3];
        s_opts[0] = t(STR_LIST_SORT_ASC);
        s_opts[1] = t(STR_LIST_SORT_DESC);
        s_opts[2] = NULL;
        gtk_drop_down_set_model(dd_sort_order, G_LIST_MODEL(gtk_string_list_new(s_opts)));
        gtk_drop_down_set_selected(dd_sort_order, sel_sort);
    }

}

/* ─── Actualisation du thème ─── */

void gui_listes_actualiser_theme(void) {
    if (da_listes) {
        gtk_widget_queue_draw(da_listes);
    }
}

void gui_listes_cleanup(void) {
    stop_listes_animation();
    if (liste_active) {
        liste_detruire(liste_active);
        liste_active = NULL;
    }
}
