/*
 * gui_arbres.c — Module graphique et animé « Arbres Binaires & N-aires » (TP3)
 *
 * - Panneau latéral gauche compact (295px, hexpand = FALSE)
 * - Zone de visualisation Cairo adaptative (~75% largeur, GtkScrolledWindow)
 * - Support Arbre Binaire & N-aire, types int / float / char / string
 * - CRUD complet (Créer/Insérer, Modifier, Supprimer), Ordonner, Convertir N-aire -> Binaire
 * - Parcours DFS (Pré-ordre, Ordre, Post-ordre) et BFS avec animation 60 FPS
 * - Morphing animé des coordonnées via gtk_widget_add_tick_callback
 */

#include "gui_arbres.h"
#include "arbres.h"
#include "i18n.h"
#include "gui_trilab.h"
#include "gui_util.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define MAX_VISUAL_TREE 128

/* ─── État principal du module ─── */
static Arbre *arbre_actif = NULL;
static gboolean suppress_ui_signals = FALSE;

/* Liste synchronisée des nœuds pour les sélecteurs Parent & Cible */
static TreeNodeInfo node_list_cache[MAX_VISUAL_TREE];
static size_t node_list_count = 0;

/* ─── Widgets Panneau Gauche ─── */
static GtkWidget *lbl_sec_config = NULL;
static GtkDropDown *dd_tree_kind = NULL;
static GtkDropDown *dd_tree_dtype = NULL;
static GtkWidget *lbl_size = NULL;
static GtkWidget *spin_tree_size = NULL;
static GtkWidget *btn_tree_gen = NULL;
static GtkWidget *btn_tree_clear = NULL;
static GtkWidget *entry_create_val = NULL;
static GtkWidget *btn_create_add = NULL;

static GtkWidget *lbl_sec_crud = NULL;
static GtkWidget *lbl_crud_val = NULL;
static GtkWidget *entry_ins_val = NULL;
static GtkWidget *lbl_crud_parent = NULL;
static GtkDropDown *dd_ins_parent = NULL;
static GtkWidget *lbl_crud_pos = NULL;
static GtkDropDown *dd_ins_pos = NULL;
static GtkWidget *spin_nary_pos = NULL;
static GtkWidget *btn_crud_insert = NULL;

static GtkWidget *lbl_crud_target = NULL;
static GtkDropDown *dd_crud_target = NULL;
static GtkWidget *lbl_crud_new_val = NULL;
static GtkWidget *entry_mod_val = NULL;
static GtkWidget *btn_crud_modify = NULL;
static GtkWidget *btn_crud_delete = NULL;

static GtkWidget *lbl_sec_trav = NULL;
static GtkWidget *entry_search_val = NULL;
static GtkWidget *btn_tree_search = NULL;
static GtkDropDown *dd_dfs_method = NULL;
static GtkWidget *btn_run_dfs = NULL;
static GtkWidget *btn_run_bfs = NULL;
static GtkWidget *btn_order_tree = NULL;
static GtkWidget *btn_convert_bin = NULL;
static GtkWidget *lbl_speed_title = NULL;
static GtkWidget *lbl_speed_val = NULL;

/* ─── Widgets Zone Droite, Séquences & Barre d'état ─── */
static GtkWidget *da_arbres = NULL;
static GtkWidget *scrolled_da = NULL;
static GtkWidget *lbl_seq_keys[4] = { NULL, NULL, NULL, NULL };
static GtkWidget *lbl_seq_vals[4] = { NULL, NULL, NULL, NULL };
static GtkWidget *lbl_stat_size = NULL;
static GtkWidget *lbl_stat_leaves = NULL;
static GtkWidget *lbl_stat_depth = NULL;
static GtkWidget *lbl_stat_type = NULL;
static GtkWidget *lbl_stat_complexity = NULL;
static GtkWidget *lbl_stat_msg = NULL;

/* ─── Moteur d'animation 60 FPS ─── */
typedef enum {
    TREE_ANIM_IDLE = 0,
    TREE_ANIM_MORPH,
    TREE_ANIM_TRAVERSE,
    TREE_ANIM_SEARCH
} TreeAnimState;

typedef struct {
    int id;
    double x;
    double y;
    double alpha;
} NodePose;

static TreeAnimState anim_state = TREE_ANIM_IDLE;
static guint tick_id = 0;
static gint64 anim_start_us = 0;
static double anim_speed = 1.0;

/* Données morphing */
static NodePose old_poses[MAX_VISUAL_TREE];
static size_t old_poses_count = 0;
static int anim_highlight_id = -1;
static int anim_highlight_mode = 0; /* 1 = vert (insert/order/convert), 2 = ambre (modify) */
static int anim_new_node_id = -1;

/* Données parcours pas-à-pas */
static int *trav_ids = NULL;
static size_t trav_count = 0;
static size_t trav_step = 0;

/* Chemin racine -> cible mis en évidence par Rechercher */
static int *search_path_ids = NULL;
static size_t search_path_len = 0;
static size_t search_path_step = 0;

static void clear_search_path(void) {
    if (search_path_ids) {
        free(search_path_ids);
        search_path_ids = NULL;
    }
    search_path_len = 0;
    search_path_step = 0;
}

static const char* err_msg_for_dtype(TreeDataType dtype) {
    switch (dtype) {
        case TREE_TYPE_INT:    return t(STR_TREE_ERR_INT);
        case TREE_TYPE_FLOAT:  return t(STR_TREE_ERR_FLOAT);
        case TREE_TYPE_CHAR:   return t(STR_TREE_ERR_CHAR);
        case TREE_TYPE_STRING: return t(STR_TREE_ERR_STRING);
        default:               return t(STR_TREE_ERR_VAL);
    }
}

/* ─── Utilitaires géométriques ─── */

static double ease_out_cubic(double t_val) {
    if (t_val < 0.0) return 0.0;
    if (t_val > 1.0) return 1.0;
    double f = t_val - 1.0;
    return f * f * f + 1.0;
}

static void cairo_rounded_rect(cairo_t *cr, double x, double y, double w, double h, double r) {
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2.0, 0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0, M_PI / 2.0);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2.0, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 3.0 * M_PI / 2.0);
    cairo_close_path(cr);
}

static const char* placeholder_for_dtype(TreeDataType dtype) {
    switch (dtype) {
        case TREE_TYPE_INT:    return "ex: 42";
        case TREE_TYPE_FLOAT:  return "ex: 3.14";
        case TREE_TYPE_CHAR:   return "ex: K";
        case TREE_TYPE_STRING: return "ex: Node";
        default:               return "42";
    }
}

static void compute_canvas_geometry(int da_w, int da_h, double max_x_units, int max_depth,
                                    double *out_scale_x, double *out_offset_x,
                                    double *out_top_y, double *out_level_h) {
    double pad_x = 56.0;
    double usable_w = (double)da_w - 2.0 * pad_x;
    if (usable_w < 200.0) usable_w = 200.0;

    double sx = usable_w / (max_x_units > 1.0 ? max_x_units : 1.0);
    if (sx < 68.0) sx = 68.0;
    if (sx > 130.0) sx = 130.0;

    double total_tree_w = max_x_units * sx;
    double off_x = ((double)da_w - total_tree_w) * 0.5;
    if (off_x < pad_x) off_x = pad_x;

    int levels = max_depth + 1;
    double top_y = 54.0;
    double usable_h = (double)da_h - top_y - 44.0;
    double lh = (levels > 1) ? (usable_h / (double)(levels - 1)) : 80.0;
    if (lh < 72.0) lh = 72.0;
    if (lh > 108.0) lh = 108.0;

    if (levels <= 3) {
        double total_h = (double)(levels - 1) * lh;
        double centered_top = ((double)da_h - total_h) * 0.44;
        if (centered_top > 54.0) top_y = centered_top;
    }

    *out_scale_x = sx;
    *out_offset_x = off_x;
    *out_top_y = top_y;
    *out_level_h = lh;
}

static void rafraichir_dimensions_da(void) {
    if (!da_arbres || !arbre_actif) return;

    size_t count = 0;
    double max_x = 1.0;
    int max_d = 0;
    TreeLayoutNode *ln = arbre_calculer_disposition(arbre_actif, &count, &max_x, &max_d);
    if (ln) free(ln);

    int min_w = (int)(max_x * 68.0 + 96.0);
    if (min_w < 680) min_w = 680;
    int min_h = (max_d + 1) * 76 + 110;
    if (min_h < 460) min_h = 460;

    gtk_drawing_area_set_content_width(GTK_DRAWING_AREA(da_arbres), min_w);
    gtk_drawing_area_set_content_height(GTK_DRAWING_AREA(da_arbres), min_h);
    gtk_widget_queue_draw(da_arbres);
}

static void snapshot_current_poses(void) {
    old_poses_count = 0;
    if (!arbre_actif || !da_arbres) return;

    size_t count = 0;
    double max_x = 1.0;
    int max_d = 0;
    TreeLayoutNode *ln = arbre_calculer_disposition(arbre_actif, &count, &max_x, &max_d);
    if (!ln || count == 0) {
        if (ln) free(ln);
        return;
    }

    int da_w = gtk_widget_get_width(da_arbres);
    int da_h = gtk_widget_get_height(da_arbres);
    if (da_w < 680) da_w = 680;
    if (da_h < 460) da_h = 460;

    double sx, off_x, top_y, lh;
    compute_canvas_geometry(da_w, da_h, max_x, max_d, &sx, &off_x, &top_y, &lh);

    for (size_t i = 0; i < count && i < MAX_VISUAL_TREE; ++i) {
        old_poses[i].id = ln[i].id;
        old_poses[i].x = off_x + ln[i].x_unit * sx;
        old_poses[i].y = top_y + ln[i].y_level * lh;
        old_poses[i].alpha = 1.0;
        old_poses_count++;
    }
    free(ln);
}

static gboolean find_old_pose(int id, double *ox, double *oy) {
    for (size_t i = 0; i < old_poses_count; ++i) {
        if (old_poses[i].id == id) {
            *ox = old_poses[i].x;
            *oy = old_poses[i].y;
            return TRUE;
        }
    }
    return FALSE;
}

/* ─── Synchronisation des contrôles et barre d'état ─── */

static void sync_node_dropdowns(void) {
    if (!arbre_actif) return;

    node_list_count = arbre_lister_noeuds(arbre_actif, node_list_cache, MAX_VISUAL_TREE);

    suppress_ui_signals = TRUE;

    /* 1. Sélecteur Parent pour insertion */
    if (dd_ins_parent) {
        const char *opts[MAX_VISUAL_TREE + 2];
        opts[0] = t(STR_TREE_POS_AUTO_BST);
        size_t idx = 1;
        for (size_t i = 0; i < node_list_count && idx < MAX_VISUAL_TREE + 1; ++i) {
            opts[idx++] = node_list_cache[i].label;
        }
        opts[idx] = NULL;
        guint prev = gtk_drop_down_get_selected(dd_ins_parent);
        gtk_drop_down_set_model(dd_ins_parent, G_LIST_MODEL(gtk_string_list_new(opts)));
        gtk_drop_down_set_selected(dd_ins_parent, (prev < idx) ? prev : 0);
    }

    /* 2. Sélecteur Cible pour Modifier / Supprimer */
    if (dd_crud_target) {
        const char *opts[MAX_VISUAL_TREE + 2];
        if (node_list_count == 0) {
            opts[0] = "—";
            opts[1] = NULL;
        } else {
            for (size_t i = 0; i < node_list_count; ++i) {
                opts[i] = node_list_cache[i].label;
            }
            opts[node_list_count] = NULL;
        }
        guint prev = gtk_drop_down_get_selected(dd_crud_target);
        gtk_drop_down_set_model(dd_crud_target, G_LIST_MODEL(gtk_string_list_new(opts)));
        gtk_drop_down_set_selected(dd_crud_target, (node_list_count > 0 && prev < node_list_count) ? prev : 0);
    }

    /* 3. Visibilité des sélecteurs selon Binaire vs N-aire */
    gboolean is_nary = (arbre_actif->kind == TREE_NARY);
    if (dd_ins_pos) gtk_widget_set_visible(GTK_WIDGET(dd_ins_pos), !is_nary);
    if (spin_nary_pos) gtk_widget_set_visible(spin_nary_pos, is_nary);
    if (btn_convert_bin) gtk_widget_set_sensitive(btn_convert_bin, is_nary && arbre_actif->n > 0);

    suppress_ui_signals = FALSE;
}

static void refresh_all_sequences(void) {
    static const TreeTravType order[4] = {
        TREE_TRAV_PREORDER, TREE_TRAV_INORDER, TREE_TRAV_POSTORDER, TREE_TRAV_BFS
    };
    for (int k = 0; k < 4; ++k) {
        if (!lbl_seq_vals[k]) continue;
        if (!arbre_actif || arbre_actif->n == 0) {
            gtk_label_set_text(GTK_LABEL(lbl_seq_vals[k]), "—");
            continue;
        }
        size_t cnt = 0;
        int *ids = arbre_parcourir(arbre_actif, order[k], &cnt);
        if (!ids || cnt == 0) {
            free(ids);
            gtk_label_set_text(GTK_LABEL(lbl_seq_vals[k]), "—");
            continue;
        }
        GString *gs = g_string_new("");
        for (size_t i = 0; i < cnt; ++i) {
            NoeudArbre *nd = arbre_trouver_par_id(arbre_actif, ids[i]);
            char vbuf[32] = "?";
            if (nd) tree_value_format(&nd->val, vbuf, sizeof(vbuf));
            g_string_append(gs, vbuf);
            if (i + 1 < cnt) g_string_append(gs, " → ");
        }
        gtk_label_set_text(GTK_LABEL(lbl_seq_vals[k]), gs->str);
        g_string_free(gs, TRUE);
        free(ids);
    }
}

static void update_tree_info_bar(const char *complexity, gboolean is_o_fast, const char *msg) {
    if (!arbre_actif) return;

    if (lbl_stat_size) {
        char buf[64];
        snprintf(buf, sizeof(buf), "%s %zu", t(STR_TREE_STAT_NODES), arbre_actif->n);
        gtk_label_set_text(GTK_LABEL(lbl_stat_size), buf);
    }
    if (lbl_stat_leaves) {
        char buf[64];
        snprintf(buf, sizeof(buf), "%s %zu", t(STR_TREE_STAT_LEAVES), arbre_nb_feuilles(arbre_actif));
        gtk_label_set_text(GTK_LABEL(lbl_stat_leaves), buf);
    }
    if (lbl_stat_depth) {
        char buf[64];
        snprintf(buf, sizeof(buf), "%s %d", t(STR_TREE_STAT_DEPTH), arbre_hauteur(arbre_actif));
        gtk_label_set_text(GTK_LABEL(lbl_stat_depth), buf);
    }
    if (lbl_stat_type) {
        const char *k_str = (arbre_actif->kind == TREE_BINARY) ? t(STR_TREE_KIND_BINARY) : t(STR_TREE_KIND_NARY);
        const char *dt_str = "int";
        if (arbre_actif->dtype == TREE_TYPE_FLOAT) dt_str = "float";
        else if (arbre_actif->dtype == TREE_TYPE_CHAR) dt_str = "char";
        else if (arbre_actif->dtype == TREE_TYPE_STRING) dt_str = "string";
        char buf[80];
        snprintf(buf, sizeof(buf), "%s · %s", k_str, dt_str);
        gtk_label_set_text(GTK_LABEL(lbl_stat_type), buf);
    }
    if (lbl_stat_complexity && complexity) {
        char cbuf[64];
        if (strcmp(complexity, "O(h)") == 0) {
            snprintf(cbuf, sizeof(cbuf), "O(h), h=%d", arbre_hauteur(arbre_actif));
        } else {
            snprintf(cbuf, sizeof(cbuf), "%s", complexity);
        }
        gtk_label_set_text(GTK_LABEL(lbl_stat_complexity), cbuf);
        gtk_widget_remove_css_class(lbl_stat_complexity, "badge-o1");
        gtk_widget_remove_css_class(lbl_stat_complexity, "badge-on");
        gtk_widget_remove_css_class(lbl_stat_complexity, "badge-idle");
        if (strcmp(cbuf, "—") == 0) {
            gtk_widget_add_css_class(lbl_stat_complexity, "badge-idle");
        } else {
            gtk_widget_add_css_class(lbl_stat_complexity, is_o_fast ? "badge-o1" : "badge-on");
        }
    }
    if (lbl_stat_msg && msg) {
        gtk_label_set_text(GTK_LABEL(lbl_stat_msg), msg);
    }
}

/* ─── Tick Callback 60 FPS ─── */

static gboolean on_tree_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer user_data) {
    (void)widget; (void)user_data;
    if (anim_state == TREE_ANIM_IDLE) {
        tick_id = 0;
        return G_SOURCE_REMOVE;
    }

    gint64 now = gdk_frame_clock_get_frame_time(clock);
    if (anim_start_us == 0) anim_start_us = now;
    double elapsed = (double)(now - anim_start_us);

    if (anim_state == TREE_ANIM_MORPH) {
        double dur = 580000.0 / anim_speed;
        if (elapsed >= dur) {
            anim_state = TREE_ANIM_IDLE;
            anim_highlight_id = -1;
            anim_highlight_mode = 0;
            anim_new_node_id = -1;
            old_poses_count = 0;
            tick_id = 0;
            gtk_widget_queue_draw(da_arbres);
            return G_SOURCE_REMOVE;
        }
    } else if (anim_state == TREE_ANIM_TRAVERSE) {
        double step_dur = 420000.0 / anim_speed;
        size_t next_step = (size_t)(elapsed / step_dur);
        if (next_step != trav_step) {
            trav_step = next_step;
        }
        if (trav_step >= trav_count) {
            anim_state = TREE_ANIM_IDLE;
            tick_id = 0;
            update_tree_info_bar("O(n)", FALSE, t(STR_TREE_STATUS_TRAV_DONE));
            gtk_widget_queue_draw(da_arbres);
            return G_SOURCE_REMOVE;
        }
    } else if (anim_state == TREE_ANIM_SEARCH) {
        double step_dur = 360000.0 / anim_speed;
        size_t next_step = (size_t)(elapsed / step_dur);
        if (next_step != search_path_step) {
            search_path_step = next_step;
        }
        if (search_path_step + 1 >= search_path_len) {
            search_path_step = (search_path_len > 0) ? (search_path_len - 1) : 0;
            anim_state = TREE_ANIM_IDLE;
            tick_id = 0;
            update_tree_info_bar("O(h)", TRUE, t(STR_TREE_STATUS_FOUND));
            gtk_widget_queue_draw(da_arbres);
            return G_SOURCE_REMOVE;
        }
    }

    gtk_widget_queue_draw(da_arbres);
    return G_SOURCE_CONTINUE;
}

static void start_morph_animation(int highlight_id, int highlight_mode, int new_node_id) {
    if (tick_id != 0 && da_arbres) {
        gtk_widget_remove_tick_callback(da_arbres, tick_id);
        tick_id = 0;
    }
    if (trav_ids) {
        free(trav_ids);
        trav_ids = NULL;
        trav_count = 0;
    }
    anim_state = TREE_ANIM_MORPH;
    anim_start_us = 0;
    anim_highlight_id = highlight_id;
    anim_highlight_mode = highlight_mode;
    anim_new_node_id = new_node_id;

    if (da_arbres) {
        tick_id = gtk_widget_add_tick_callback(da_arbres, on_tree_tick, NULL, NULL);
        gtk_widget_queue_draw(da_arbres);
    }
}

static void start_traversal_animation(int *ids, size_t count) {
    clear_search_path();
    if (tick_id != 0 && da_arbres) {
        gtk_widget_remove_tick_callback(da_arbres, tick_id);
        tick_id = 0;
    }
    if (trav_ids) {
        free(trav_ids);
        trav_ids = NULL;
    }
    trav_ids = ids;
    trav_count = count;
    trav_step = 0;
    anim_highlight_id = -1;
    anim_new_node_id = -1;

    if (!ids || count == 0) {
        anim_state = TREE_ANIM_IDLE;
        return;
    }

    anim_state = TREE_ANIM_TRAVERSE;
    anim_start_us = 0;
    if (da_arbres) {
        tick_id = gtk_widget_add_tick_callback(da_arbres, on_tree_tick, NULL, NULL);
        gtk_widget_queue_draw(da_arbres);
    }
}

static void start_search_path_animation(int *path_ids, size_t len) {
    if (tick_id != 0 && da_arbres) {
        gtk_widget_remove_tick_callback(da_arbres, tick_id);
        tick_id = 0;
    }
    if (trav_ids) {
        free(trav_ids);
        trav_ids = NULL;
        trav_count = 0;
    }
    clear_search_path();
    search_path_ids = path_ids;
    search_path_len = len;
    search_path_step = 0;
    anim_highlight_id = -1;
    anim_new_node_id = -1;

    if (!path_ids || len == 0) {
        anim_state = TREE_ANIM_IDLE;
        return;
    }

    if (len == 1) {
        anim_state = TREE_ANIM_IDLE;
        update_tree_info_bar("O(h)", TRUE, t(STR_TREE_STATUS_FOUND));
        if (da_arbres) gtk_widget_queue_draw(da_arbres);
        return;
    }

    anim_state = TREE_ANIM_SEARCH;
    anim_start_us = 0;
    if (da_arbres) {
        tick_id = gtk_widget_add_tick_callback(da_arbres, on_tree_tick, NULL, NULL);
        gtk_widget_queue_draw(da_arbres);
    }
}

/* ─── Rendu Cairo de l'Arbre ─── */

typedef struct {
    int id;
    int parent_id;
    double x;
    double y;
    double alpha;
    char label[32];
} RenderNode;

static int find_render_idx(const RenderNode *rn, size_t n, int id) {
    for (size_t i = 0; i < n; ++i) {
        if (rn[i].id == id) return (int)i;
    }
    return -1;
}

static void on_draw_arbres(GtkDrawingArea *da, cairo_t *cr, int width, int height, gpointer user_data) {
    (void)da; (void)user_data;
    int is_dark = gui_trilab_get_theme();

    if (is_dark) cairo_set_source_rgb(cr, 0.11, 0.11, 0.12);
    else cairo_set_source_rgb(cr, 0.98, 0.98, 0.99);
    cairo_paint(cr);

    if (!arbre_actif || arbre_actif->n == 0) {
        cairo_save(cr);
        double cx = width * 0.5, cy = height * 0.5;
        cairo_rounded_rect(cr, cx - 180, cy - 42, 360, 84, 14);
        if (is_dark) {
            cairo_set_source_rgba(cr, 1, 1, 1, 0.04);
            cairo_fill_preserve(cr);
            cairo_set_source_rgba(cr, 1, 1, 1, 0.14);
        } else {
            cairo_set_source_rgba(cr, 0, 0, 0, 0.02);
            cairo_fill_preserve(cr);
            cairo_set_source_rgba(cr, 0, 0, 0, 0.09);
        }
        cairo_set_dash(cr, (double[]){6, 6}, 2, 0);
        cairo_set_line_width(cr, 1.5);
        cairo_stroke(cr);

        cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, 14);
        if (is_dark) cairo_set_source_rgb(cr, 0.6, 0.6, 0.64);
        else cairo_set_source_rgb(cr, 0.45, 0.45, 0.48);
        cairo_text_extents_t te;
        const char *msg = t(STR_TREE_STATUS_EMPTY);
        cairo_text_extents(cr, msg, &te);
        cairo_move_to(cr, cx - te.width * 0.5, cy + te.height * 0.5);
        cairo_show_text(cr, msg);
        cairo_restore(cr);
        return;
    }

    size_t count = 0;
    double max_x = 1.0;
    int max_d = 0;
    TreeLayoutNode *ln = arbre_calculer_disposition(arbre_actif, &count, &max_x, &max_d);
    if (!ln || count == 0) {
        if (ln) free(ln);
        return;
    }

    double sx, off_x, top_y, lh;
    compute_canvas_geometry(width, height, max_x, max_d, &sx, &off_x, &top_y, &lh);

    double morph_t = 1.0;
    if (anim_state == TREE_ANIM_MORPH && anim_start_us > 0) {
        double dur = 580000.0 / anim_speed;
        double raw = (double)(g_get_monotonic_time() - anim_start_us) / dur;
        morph_t = ease_out_cubic(raw);
    }

    RenderNode *rn = (RenderNode *)calloc(count, sizeof(RenderNode));
    if (!rn) {
        free(ln);
        return;
    }

    for (size_t i = 0; i < count; ++i) {
        double tx = off_x + ln[i].x_unit * sx;
        double ty = top_y + ln[i].y_level * lh;
        double alpha = 1.0;

        if (anim_state == TREE_ANIM_MORPH) {
            double ox = tx, oy = ty;
            if (find_old_pose(ln[i].id, &ox, &oy)) {
                tx = ox + (tx - ox) * morph_t;
                ty = oy + (ty - oy) * morph_t;
            } else if (ln[i].id == anim_new_node_id) {
                ty = (ty - 28.0) + 28.0 * morph_t;
                alpha = morph_t;
            }
        }

        rn[i].id = ln[i].id;
        rn[i].parent_id = ln[i].parent_id;
        rn[i].x = tx;
        rn[i].y = ty;
        rn[i].alpha = alpha;
        snprintf(rn[i].label, sizeof(rn[i].label), "%s", ln[i].label);
    }

    /* 1. Tracer les arêtes courbes lisses parent -> enfant */
    size_t visible_path_len = 0;
    if (search_path_ids && search_path_len > 0) {
        visible_path_len = (anim_state == TREE_ANIM_SEARCH) ? (search_path_step + 1) : search_path_len;
        if (visible_path_len > search_path_len) visible_path_len = search_path_len;
    }

    for (size_t i = 0; i < count; ++i) {
        if (rn[i].parent_id < 0) continue;
        int pidx = find_render_idx(rn, count, rn[i].parent_id);
        if (pidx < 0) continue;

        double px = rn[pidx].x;
        double py = rn[pidx].y;
        double cx = rn[i].x;
        double cy = rn[i].y;
        double a = rn[i].alpha < rn[pidx].alpha ? rn[i].alpha : rn[pidx].alpha;

        gboolean on_search_edge = FALSE;
        for (size_t k = 0; k + 1 < visible_path_len; ++k) {
            if (search_path_ids[k] == rn[pidx].id && search_path_ids[k + 1] == rn[i].id) {
                on_search_edge = TRUE;
                break;
            }
        }

        if (on_search_edge) {
            cairo_set_source_rgba(cr, 0.16, 0.78, 0.36, 0.95 * a);
            cairo_set_line_width(cr, 3.6);
        } else {
            if (is_dark) cairo_set_source_rgba(cr, 0.45, 0.50, 0.58, 0.85 * a);
            else cairo_set_source_rgba(cr, 0.62, 0.65, 0.72, 0.90 * a);
            cairo_set_line_width(cr, 2.0);
        }

        double mid_y = (py + cy) * 0.5;
        cairo_move_to(cr, px, py);
        cairo_curve_to(cr, px, mid_y, cx, mid_y, cx, cy);
        cairo_stroke(cr);
    }

    /* 2. Tracer les nœuds typés (cercles ou pilules arrondies si chaîne longue) */
    for (size_t i = 0; i < count; ++i) {
        double nx = rn[i].x;
        double ny = rn[i].y;
        double alpha = rn[i].alpha;
        int nid = rn[i].id;

        gboolean is_trav_current = FALSE;
        gboolean is_trav_visited = FALSE;
        if (anim_state == TREE_ANIM_TRAVERSE && trav_ids && trav_count > 0) {
            if (trav_step < trav_count && trav_ids[trav_step] == nid) {
                is_trav_current = TRUE;
            } else {
                for (size_t s = 0; s < trav_step && s < trav_count; ++s) {
                    if (trav_ids[s] == nid) {
                        is_trav_visited = TRUE;
                        break;
                    }
                }
            }
        }

        if (visible_path_len > 0 && search_path_ids) {
            for (size_t k = 0; k < visible_path_len; ++k) {
                if (search_path_ids[k] == nid) {
                    if (k + 1 == search_path_len) {
                        is_trav_visited = TRUE; /* Nœud cible trouvé : vert éclatant */
                    } else {
                        is_trav_current = TRUE; /* Chemin racine -> parent cible : bleu vif */
                    }
                    break;
                }
            }
        }

        gboolean is_hl_green = (anim_state == TREE_ANIM_MORPH && anim_highlight_id == nid && anim_highlight_mode == 1);
        gboolean is_hl_amber = (anim_state == TREE_ANIM_MORPH && anim_highlight_id == nid && anim_highlight_mode == 2);
        gboolean is_all_green = (anim_state == TREE_ANIM_MORPH && anim_highlight_id == -2 && anim_highlight_mode == 1);

        cairo_save(cr);

        cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        cairo_set_font_size(cr, 13.0);
        cairo_text_extents_t te;
        cairo_text_extents(cr, rn[i].label, &te);

        double node_w = (te.width + 22.0 > 44.0) ? (te.width + 22.0) : 44.0;
        double node_h = 44.0;
        double radius = (node_w <= 46.0) ? 22.0 : 14.0;
        double rx = nx - node_w * 0.5;
        double ry = ny - node_h * 0.5;

        /* Halo d'animation */
        if (is_trav_current) {
            cairo_rounded_rect(cr, rx - 6, ry - 6, node_w + 12, node_h + 12, radius + 5);
            cairo_set_source_rgba(cr, 0.0, 0.48, 1.0, 0.35 * alpha);
            cairo_fill(cr);
        } else if (is_trav_visited || is_hl_green || is_all_green) {
            cairo_rounded_rect(cr, rx - 5, ry - 5, node_w + 10, node_h + 10, radius + 4);
            cairo_set_source_rgba(cr, 0.20, 0.78, 0.35, 0.35 * alpha);
            cairo_fill(cr);
        } else if (is_hl_amber) {
            cairo_rounded_rect(cr, rx - 5, ry - 5, node_w + 10, node_h + 10, radius + 4);
            cairo_set_source_rgba(cr, 1.0, 0.58, 0.0, 0.35 * alpha);
            cairo_fill(cr);
        }

        /* Ombre douce */
        cairo_rounded_rect(cr, rx + 1.0, ry + 2.5, node_w, node_h, radius);
        cairo_set_source_rgba(cr, 0, 0, 0, (is_dark ? 0.40 : 0.08) * alpha);
        cairo_fill(cr);

        /* Corps du nœud */
        cairo_rounded_rect(cr, rx, ry, node_w, node_h, radius);
        if (is_trav_current) {
            cairo_set_source_rgba(cr, 0.0, 0.48, 1.0, alpha);
        } else if (is_trav_visited || is_hl_green || is_all_green) {
            cairo_set_source_rgba(cr, 0.18, 0.76, 0.34, alpha);
        } else if (is_hl_amber) {
            cairo_set_source_rgba(cr, 1.0, 0.58, 0.0, alpha);
        } else {
            if (is_dark) cairo_set_source_rgba(cr, 0.17, 0.17, 0.18, alpha);
            else cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, alpha);
        }
        cairo_fill_preserve(cr);

        /* Bordure nette */
        if (is_trav_current) {
            cairo_set_source_rgba(cr, 0.20, 0.62, 1.0, alpha);
            cairo_set_line_width(cr, 2.2);
        } else if (is_trav_visited || is_hl_green || is_all_green) {
            cairo_set_source_rgba(cr, 0.15, 0.65, 0.28, alpha);
            cairo_set_line_width(cr, 2.0);
        } else if (is_hl_amber) {
            cairo_set_source_rgba(cr, 0.85, 0.48, 0.0, alpha);
            cairo_set_line_width(cr, 2.0);
        } else {
            if (is_dark) cairo_set_source_rgba(cr, 0.20, 0.78, 0.35, 0.70 * alpha);
            else cairo_set_source_rgba(cr, 0.16, 0.72, 0.32, 0.85 * alpha);
            cairo_set_line_width(cr, 2.0);
        }
        cairo_stroke(cr);

        /* Valeur centrée */
        if (is_trav_current || is_trav_visited || is_hl_green || is_all_green || is_hl_amber) {
            cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, alpha);
        } else {
            if (is_dark) cairo_set_source_rgba(cr, 0.96, 0.96, 0.98, alpha);
            else cairo_set_source_rgba(cr, 0.11, 0.11, 0.12, alpha);
        }
        cairo_move_to(cr, nx - te.width * 0.5 - te.x_bearing, ny + te.height * 0.5);
        cairo_show_text(cr, rn[i].label);

        /* Petit badge ID discret décalé hors du cercle pour éviter tout chevauchement */
        char id_str[16];
        snprintf(id_str, sizeof(id_str), "#%d", nid);
        cairo_set_font_size(cr, 9.0);
        if (is_dark) cairo_set_source_rgba(cr, 0.65, 0.65, 0.70, 0.85 * alpha);
        else cairo_set_source_rgba(cr, 0.45, 0.45, 0.50, 0.85 * alpha);
        cairo_move_to(cr, rx + node_w + 4.0, ry + 4.0);
        cairo_show_text(cr, id_str);

        cairo_restore(cr);
    }

    free(rn);
    free(ln);
}

/* ─── Callbacks Utilisateur ─── */

static void stop_tree_animation(void) {
    if (tick_id != 0 && da_arbres) {
        gtk_widget_remove_tick_callback(da_arbres, tick_id);
        tick_id = 0;
    }
    if (trav_ids) {
        free(trav_ids);
        trav_ids = NULL;
        trav_count = 0;
    }
    anim_state = TREE_ANIM_IDLE;
}

static void on_tree_config_changed(GObject *obj, GParamSpec *pspec, gpointer d) {
    (void)obj; (void)pspec; (void)d;
    if (suppress_ui_signals || !arbre_actif) return;

    stop_tree_animation();
    clear_search_path();
    TreeKind kind = (gtk_drop_down_get_selected(dd_tree_kind) == 1) ? TREE_NARY : TREE_BINARY;
    TreeDataType dtype = (TreeDataType)gtk_drop_down_get_selected(dd_tree_dtype);

    arbre_changer_config(arbre_actif, kind, dtype);
    arbre_generer_aleatoire(arbre_actif, 7);

    const char *ph = placeholder_for_dtype(dtype);
    if (entry_create_val) gtk_entry_set_placeholder_text(GTK_ENTRY(entry_create_val), ph);
    if (entry_ins_val)    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_ins_val), ph);
    if (entry_mod_val)    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_mod_val), ph);
    if (entry_search_val) gtk_entry_set_placeholder_text(GTK_ENTRY(entry_search_val), ph);

    sync_node_dropdowns();
    refresh_all_sequences();
    rafraichir_dimensions_da();
    update_tree_info_bar("—", TRUE, t(STR_TREE_STATUS_READY));
}

static void on_tree_gen_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!arbre_actif) return;

    clear_search_path();
    snapshot_current_poses();
    int sz = spin_tree_size ? gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(spin_tree_size)) : 7;
    if (sz < 1) sz = 1;
    if (sz > 31) sz = 31;

    arbre_generer_aleatoire(arbre_actif, (size_t)sz);

    sync_node_dropdowns();
    refresh_all_sequences();
    rafraichir_dimensions_da();
    start_morph_animation(-2, 1, -1);
    update_tree_info_bar("O(h)", TRUE, t(STR_TREE_STATUS_READY));
}

static void on_tree_clear_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!arbre_actif) return;
    stop_tree_animation();
    clear_search_path();
    arbre_vider(arbre_actif);
    old_poses_count = 0;
    sync_node_dropdowns();
    refresh_all_sequences();
    rafraichir_dimensions_da();
    update_tree_info_bar("—", TRUE, t(STR_TREE_STATUS_EMPTY));
}

static void on_create_add_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!arbre_actif || !entry_create_val) return;

    const char *txt = gtk_editable_get_text(GTK_EDITABLE(entry_create_val));
    TreeValue val;
    if (!tree_value_parse(arbre_actif->dtype, txt, &val)) {
        update_tree_info_bar(NULL, FALSE, err_msg_for_dtype(arbre_actif->dtype));
        return;
    }

    clear_search_path();
    snapshot_current_poses();
    int new_id = arbre_inserer(arbre_actif, &val, -1, -1);
    if (new_id > 0) {
        gtk_editable_set_text(GTK_EDITABLE(entry_create_val), "");
        sync_node_dropdowns();
        refresh_all_sequences();
        rafraichir_dimensions_da();
        start_morph_animation(new_id, 1, new_id);
        update_tree_info_bar("O(h)", TRUE, t(STR_TREE_STATUS_INSERT_OK));
    } else {
        update_tree_info_bar(NULL, FALSE, t(STR_TREE_ERR_SLOT));
    }
}

static void on_crud_insert_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!arbre_actif || !entry_ins_val) return;

    const char *txt = gtk_editable_get_text(GTK_EDITABLE(entry_ins_val));
    TreeValue val;
    if (!tree_value_parse(arbre_actif->dtype, txt, &val)) {
        update_tree_info_bar(NULL, FALSE, err_msg_for_dtype(arbre_actif->dtype));
        return;
    }

    int parent_id = -1;
    if (dd_ins_parent) {
        guint psel = gtk_drop_down_get_selected(dd_ins_parent);
        if (psel > 0 && (size_t)(psel - 1) < node_list_count) {
            parent_id = node_list_cache[psel - 1].id;
        }
    }

    int pos = -1;
    if (arbre_actif->kind == TREE_BINARY && dd_ins_pos) {
        guint s = gtk_drop_down_get_selected(dd_ins_pos);
        if (s == 1) pos = 0;      /* Gauche */
        else if (s == 2) pos = 1; /* Droit */
    } else if (arbre_actif->kind == TREE_NARY && spin_nary_pos) {
        pos = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(spin_nary_pos));
    }

    clear_search_path();
    snapshot_current_poses();
    int new_id = arbre_inserer(arbre_actif, &val, parent_id, pos);
    if (new_id > 0) {
        sync_node_dropdowns();
        refresh_all_sequences();
        rafraichir_dimensions_da();
        start_morph_animation(new_id, 1, new_id);
        update_tree_info_bar("O(h)", TRUE, t(STR_TREE_STATUS_INSERT_OK));
    } else {
        update_tree_info_bar(NULL, FALSE, t(STR_TREE_ERR_SLOT));
    }
}

static int get_selected_target_id(void) {
    if (!dd_crud_target || node_list_count == 0) return -1;
    guint sel = gtk_drop_down_get_selected(dd_crud_target);
    if (sel < node_list_count) return node_list_cache[sel].id;
    return -1;
}

static void on_crud_modify_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!arbre_actif || arbre_actif->n == 0 || !entry_mod_val) {
        update_tree_info_bar("—", TRUE, t(STR_TREE_STATUS_EMPTY));
        return;
    }

    int target_id = get_selected_target_id();
    if (target_id < 0) return;

    const char *txt = gtk_editable_get_text(GTK_EDITABLE(entry_mod_val));
    TreeValue nval;
    if (!tree_value_parse(arbre_actif->dtype, txt, &nval)) {
        update_tree_info_bar(NULL, FALSE, err_msg_for_dtype(arbre_actif->dtype));
        return;
    }

    clear_search_path();
    snapshot_current_poses();
    if (arbre_modifier(arbre_actif, target_id, &nval)) {
        sync_node_dropdowns();
        refresh_all_sequences();
        rafraichir_dimensions_da();
        start_morph_animation(target_id, 2, -1);
        update_tree_info_bar("O(h)", FALSE, t(STR_TREE_STATUS_MOD_OK));
    }
}

static void on_crud_delete_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!arbre_actif || arbre_actif->n == 0) {
        update_tree_info_bar("—", TRUE, t(STR_TREE_STATUS_EMPTY));
        return;
    }

    int target_id = get_selected_target_id();
    if (target_id < 0) return;

    clear_search_path();
    snapshot_current_poses();
    if (arbre_supprimer_id(arbre_actif, target_id)) {
        sync_node_dropdowns();
        refresh_all_sequences();
        rafraichir_dimensions_da();
        start_morph_animation(-1, 0, -1);
        if (arbre_actif->n == 0) {
            update_tree_info_bar("—", TRUE, t(STR_TREE_STATUS_EMPTY));
        } else {
            update_tree_info_bar("O(h)", TRUE, t(STR_TREE_STATUS_DELETE_OK));
        }
    }
}

static void on_tree_search_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!arbre_actif || arbre_actif->n == 0) {
        update_tree_info_bar("—", TRUE, t(STR_TREE_STATUS_EMPTY));
        return;
    }
    if (!entry_search_val) return;

    const char *txt = gtk_editable_get_text(GTK_EDITABLE(entry_search_val));
    TreeValue val;
    if (!tree_value_parse(arbre_actif->dtype, txt, &val)) {
        clear_search_path();
        if (da_arbres) gtk_widget_queue_draw(da_arbres);
        update_tree_info_bar(NULL, FALSE, err_msg_for_dtype(arbre_actif->dtype));
        return;
    }

    size_t len = 0;
    int *path = arbre_chemin_vers_valeur(arbre_actif, &val, &len);
    if (!path || len == 0) {
        free(path);
        clear_search_path();
        if (da_arbres) gtk_widget_queue_draw(da_arbres);
        update_tree_info_bar("O(h)", FALSE, t(STR_TREE_STATUS_NOT_FOUND));
        return;
    }

    start_search_path_animation(path, len);
}

static void on_run_dfs_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!arbre_actif || arbre_actif->n == 0) {
        update_tree_info_bar("—", TRUE, t(STR_TREE_STATUS_EMPTY));
        return;
    }

    guint sel = dd_dfs_method ? gtk_drop_down_get_selected(dd_dfs_method) : 0;
    TreeTravType trav = TREE_TRAV_PREORDER;
    if (sel == 1) trav = TREE_TRAV_INORDER;
    else if (sel == 2) trav = TREE_TRAV_POSTORDER;

    size_t count = 0;
    int *ids = arbre_parcourir(arbre_actif, trav, &count);
    if (ids && count > 0) {
        start_traversal_animation(ids, count);
        update_tree_info_bar("O(n)", FALSE, t(STR_TREE_DFS_RUNNING));
    }
}

static void on_run_bfs_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!arbre_actif || arbre_actif->n == 0) {
        update_tree_info_bar("—", TRUE, t(STR_TREE_STATUS_EMPTY));
        return;
    }

    size_t count = 0;
    int *ids = arbre_parcourir(arbre_actif, TREE_TRAV_BFS, &count);
    if (ids && count > 0) {
        start_traversal_animation(ids, count);
        update_tree_info_bar("O(n)", FALSE, t(STR_TREE_BFS_RUNNING));
    }
}

static void on_order_tree_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!arbre_actif || arbre_actif->n == 0) {
        update_tree_info_bar("—", TRUE, t(STR_TREE_STATUS_EMPTY));
        return;
    }

    clear_search_path();
    snapshot_current_poses();
    if (arbre_ordonner(arbre_actif)) {
        sync_node_dropdowns();
        refresh_all_sequences();
        rafraichir_dimensions_da();
        start_morph_animation(-2, 1, -1);
        update_tree_info_bar("O(n log n)", FALSE, t(STR_TREE_STATUS_ORD_OK));
    }
}

static void on_convert_bin_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!arbre_actif || arbre_actif->kind != TREE_NARY || arbre_actif->n == 0) return;

    clear_search_path();
    snapshot_current_poses();
    if (arbre_convertir_naire_vers_binaire(arbre_actif)) {
        suppress_ui_signals = TRUE;
        if (dd_tree_kind) gtk_drop_down_set_selected(dd_tree_kind, 0);
        suppress_ui_signals = FALSE;

        sync_node_dropdowns();
        refresh_all_sequences();
        rafraichir_dimensions_da();
        start_morph_animation(-2, 1, -1);
        update_tree_info_bar("O(n)", FALSE, t(STR_TREE_STATUS_CONV_OK));
    }
}

static void on_tree_speed_changed(GtkRange *range, gpointer user_data) {
    (void)user_data;
    anim_speed = gtk_range_get_value(range);
    if (lbl_speed_val) {
        char buf[24];
        snprintf(buf, sizeof(buf), "%.1fx", anim_speed);
        gtk_label_set_text(GTK_LABEL(lbl_speed_val), buf);
    }
}

/* ─── Construction de la Vue Arbres (TP3) ─── */

GtkWidget* gui_arbres_creer_vue(void) {
    if (!arbre_actif) {
        arbre_actif = arbre_creer(TREE_BINARY, TREE_TYPE_INT);
        int init_vals[] = { 50, 30, 70, 20, 40, 60, 80 };
        for (size_t i = 0; i < sizeof(init_vals) / sizeof(init_vals[0]); ++i) {
            TreeValue tv;
            tv.type = TREE_TYPE_INT;
            tv.v.i = init_vals[i];
            arbre_inserer(arbre_actif, &tv, -1, -1);
        }
    }

    GtkWidget *main_hbox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);

    /* ═══ PANNEAU GAUCHE COMPACT (295px) ═══ */
    GtkWidget *scrolled_left = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled_left), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_size_request(scrolled_left, 295, -1);
    gtk_widget_set_hexpand(scrolled_left, FALSE);
    gtk_widget_add_css_class(scrolled_left, "panel-left-listes");

    GtkWidget *left_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_widget_set_margin_start(left_box, 10);
    gtk_widget_set_margin_end(left_box, 10);
    gtk_widget_set_margin_top(left_box, 10);
    gtk_widget_set_margin_bottom(left_box, 14);

    /* 01 CONFIGURATION & DONNÉES */
    GtkWidget *card_cfg = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_add_css_class(card_cfg, "macos-card");

    lbl_sec_config = gui_util_create_section_header(1, t(STR_TREE_SEC_CONFIG));
    gtk_box_append(GTK_BOX(card_cfg), lbl_sec_config);

    const char *kind_items[] = { t(STR_TREE_KIND_BINARY), t(STR_TREE_KIND_NARY), NULL };
    dd_tree_kind = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(kind_items)), NULL));
    g_signal_connect(dd_tree_kind, "notify::selected", G_CALLBACK(on_tree_config_changed), NULL);
    gtk_box_append(GTK_BOX(card_cfg), GTK_WIDGET(dd_tree_kind));

    const char *dtype_items[] = { t(STR_TREE_TYPE_INT), t(STR_TREE_TYPE_FLOAT), t(STR_TREE_TYPE_CHAR), t(STR_TREE_TYPE_STRING), NULL };
    dd_tree_dtype = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(dtype_items)), NULL));
    g_signal_connect(dd_tree_dtype, "notify::selected", G_CALLBACK(on_tree_config_changed), NULL);
    gtk_box_append(GTK_BOX(card_cfg), GTK_WIDGET(dd_tree_dtype));

    /* Mode Aléatoire : Taille + Générer / Vider */
    GtkWidget *row_rand = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    lbl_size = gtk_label_new(t(STR_TREE_LBL_SIZE));
    gtk_widget_add_css_class(lbl_size, "field-label");
    spin_tree_size = gtk_spin_button_new_with_range(1, 31, 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin_tree_size), 7);
    gtk_widget_set_hexpand(spin_tree_size, TRUE);
    gtk_box_append(GTK_BOX(row_rand), lbl_size);
    gtk_box_append(GTK_BOX(row_rand), spin_tree_size);
    gtk_box_append(GTK_BOX(card_cfg), row_rand);

    GtkWidget *row_gen_btns = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_set_homogeneous(GTK_BOX(row_gen_btns), TRUE);
    btn_tree_gen = gtk_button_new_with_label(t(STR_LIST_BTN_GENERATE));
    gtk_widget_add_css_class(btn_tree_gen, "btn-action");
    g_signal_connect(btn_tree_gen, "clicked", G_CALLBACK(on_tree_gen_clicked), NULL);

    btn_tree_clear = gtk_button_new_with_label(t(STR_TREE_BTN_CLEAR));
    gtk_widget_add_css_class(btn_tree_clear, "btn-action-delete");
    g_signal_connect(btn_tree_clear, "clicked", G_CALLBACK(on_tree_clear_clicked), NULL);

    gtk_box_append(GTK_BOX(row_gen_btns), btn_tree_gen);
    gtk_box_append(GTK_BOX(row_gen_btns), btn_tree_clear);
    gtk_box_append(GTK_BOX(card_cfg), row_gen_btns);

    /* Mode Manuel rapide : Créer / Ajouter */
    GtkWidget *row_create = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    entry_create_val = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_create_val), "ex: 42");
    gtk_widget_set_hexpand(entry_create_val, TRUE);
    g_signal_connect(entry_create_val, "activate", G_CALLBACK(on_create_add_clicked), NULL);

    btn_create_add = gtk_button_new_with_label(t(STR_TREE_BTN_CREATE_ADD));
    gtk_widget_add_css_class(btn_create_add, "btn-action-primary");
    g_signal_connect(btn_create_add, "clicked", G_CALLBACK(on_create_add_clicked), NULL);

    gtk_box_append(GTK_BOX(row_create), entry_create_val);
    gtk_box_append(GTK_BOX(row_create), btn_create_add);
    gtk_box_append(GTK_BOX(card_cfg), row_create);
    gtk_box_append(GTK_BOX(left_box), card_cfg);

    /* 02 OPÉRATIONS SUR LES NŒUDS (CRUD) */
    GtkWidget *card_crud = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_add_css_class(card_crud, "macos-card");

    lbl_sec_crud = gui_util_create_section_header(2, t(STR_TREE_SEC_CRUD));
    gtk_box_append(GTK_BOX(card_crud), lbl_sec_crud);

    /* Insérer avec Parent & Position */
    GtkWidget *row_iv = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    lbl_crud_val = gtk_label_new(t(STR_TREE_LBL_VALUE));
    gtk_widget_add_css_class(lbl_crud_val, "field-label");
    entry_ins_val = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_ins_val), "ex: 35");
    gtk_widget_set_hexpand(entry_ins_val, TRUE);
    gtk_box_append(GTK_BOX(row_iv), lbl_crud_val);
    gtk_box_append(GTK_BOX(row_iv), entry_ins_val);
    gtk_box_append(GTK_BOX(card_crud), row_iv);

    GtkWidget *row_ip = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    lbl_crud_parent = gtk_label_new(t(STR_TREE_LBL_PARENT));
    gtk_widget_add_css_class(lbl_crud_parent, "field-label");
    const char *empty_p[] = { t(STR_TREE_POS_AUTO_BST), NULL };
    dd_ins_parent = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(empty_p)), NULL));
    gtk_widget_set_hexpand(GTK_WIDGET(dd_ins_parent), TRUE);
    gtk_box_append(GTK_BOX(row_ip), lbl_crud_parent);
    gtk_box_append(GTK_BOX(row_ip), GTK_WIDGET(dd_ins_parent));
    gtk_box_append(GTK_BOX(card_crud), row_ip);

    GtkWidget *row_ipos = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    lbl_crud_pos = gtk_label_new(t(STR_TREE_LBL_POS));
    gtk_widget_add_css_class(lbl_crud_pos, "field-label");
    const char *pos_items[] = { t(STR_TREE_POS_AUTO_BST), t(STR_TREE_POS_LEFT), t(STR_TREE_POS_RIGHT), NULL };
    dd_ins_pos = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(pos_items)), NULL));
    gtk_widget_set_hexpand(GTK_WIDGET(dd_ins_pos), TRUE);

    spin_nary_pos = gtk_spin_button_new_with_range(-1, 20, 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin_nary_pos), -1);
    gtk_widget_set_hexpand(spin_nary_pos, TRUE);
    gtk_widget_set_visible(spin_nary_pos, FALSE);

    gtk_box_append(GTK_BOX(row_ipos), lbl_crud_pos);
    gtk_box_append(GTK_BOX(row_ipos), GTK_WIDGET(dd_ins_pos));
    gtk_box_append(GTK_BOX(row_ipos), spin_nary_pos);
    gtk_box_append(GTK_BOX(card_crud), row_ipos);

    btn_crud_insert = gtk_button_new_with_label(t(STR_BTN_INSERT));
    gtk_widget_add_css_class(btn_crud_insert, "btn-action-primary");
    g_signal_connect(btn_crud_insert, "clicked", G_CALLBACK(on_crud_insert_clicked), NULL);
    gtk_box_append(GTK_BOX(card_crud), btn_crud_insert);

    /* Modifier / Supprimer */
    GtkWidget *row_tgt = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    lbl_crud_target = gtk_label_new(t(STR_TREE_LBL_TARGET));
    gtk_widget_add_css_class(lbl_crud_target, "field-label");
    const char *empty_t[] = { "—", NULL };
    dd_crud_target = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(empty_t)), NULL));
    gtk_widget_set_hexpand(GTK_WIDGET(dd_crud_target), TRUE);
    gtk_box_append(GTK_BOX(row_tgt), lbl_crud_target);
    gtk_box_append(GTK_BOX(row_tgt), GTK_WIDGET(dd_crud_target));
    gtk_box_append(GTK_BOX(card_crud), row_tgt);

    GtkWidget *row_mod = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    lbl_crud_new_val = gtk_label_new(t(STR_TREE_LBL_NEW_VAL));
    gtk_widget_add_css_class(lbl_crud_new_val, "field-label");
    entry_mod_val = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_mod_val), "ex: 99");
    gtk_widget_set_hexpand(entry_mod_val, TRUE);
    gtk_box_append(GTK_BOX(row_mod), lbl_crud_new_val);
    gtk_box_append(GTK_BOX(row_mod), entry_mod_val);
    gtk_box_append(GTK_BOX(card_crud), row_mod);

    GtkWidget *row_md_btns = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_set_homogeneous(GTK_BOX(row_md_btns), TRUE);
    btn_crud_modify = gtk_button_new_with_label(t(STR_TREE_BTN_MODIFY));
    gtk_widget_add_css_class(btn_crud_modify, "btn-action");
    g_signal_connect(btn_crud_modify, "clicked", G_CALLBACK(on_crud_modify_clicked), NULL);

    btn_crud_delete = gtk_button_new_with_label(t(STR_BTN_DELETE));
    gtk_widget_add_css_class(btn_crud_delete, "btn-action-delete");
    g_signal_connect(btn_crud_delete, "clicked", G_CALLBACK(on_crud_delete_clicked), NULL);

    gtk_box_append(GTK_BOX(row_md_btns), btn_crud_modify);
    gtk_box_append(GTK_BOX(row_md_btns), btn_crud_delete);
    gtk_box_append(GTK_BOX(card_crud), row_md_btns);
    gtk_box_append(GTK_BOX(left_box), card_crud);

    /* 03 RECHERCHE, PARCOURS & TRANSFORMATIONS */
    GtkWidget *card_trav = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_add_css_class(card_trav, "macos-card");

    lbl_sec_trav = gui_util_create_section_header(3, t(STR_TREE_SEC_TRAV_TRANS));
    gtk_box_append(GTK_BOX(card_trav), lbl_sec_trav);

    GtkWidget *row_search = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    entry_search_val = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_search_val), "ex: 42");
    gtk_widget_set_hexpand(entry_search_val, TRUE);
    g_signal_connect(entry_search_val, "activate", G_CALLBACK(on_tree_search_clicked), NULL);

    btn_tree_search = gtk_button_new_with_label(t(STR_LIST_BTN_SEARCH));
    gtk_widget_add_css_class(btn_tree_search, "btn-action-primary");
    g_signal_connect(btn_tree_search, "clicked", G_CALLBACK(on_tree_search_clicked), NULL);

    gtk_box_append(GTK_BOX(row_search), entry_search_val);
    gtk_box_append(GTK_BOX(row_search), btn_tree_search);
    gtk_box_append(GTK_BOX(card_trav), row_search);

    GtkWidget *row_dfs = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    const char *dfs_items[] = { t(STR_TREE_TRAV_PRE), t(STR_TREE_TRAV_IN), t(STR_TREE_TRAV_POST), NULL };
    dd_dfs_method = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(dfs_items)), NULL));
    gtk_widget_set_hexpand(GTK_WIDGET(dd_dfs_method), TRUE);

    btn_run_dfs = gtk_button_new_with_label(t(STR_TREE_BTN_DFS));
    gtk_widget_add_css_class(btn_run_dfs, "btn-action-primary");
    g_signal_connect(btn_run_dfs, "clicked", G_CALLBACK(on_run_dfs_clicked), NULL);

    gtk_box_append(GTK_BOX(row_dfs), GTK_WIDGET(dd_dfs_method));
    gtk_box_append(GTK_BOX(row_dfs), btn_run_dfs);
    gtk_box_append(GTK_BOX(card_trav), row_dfs);

    btn_run_bfs = gtk_button_new_with_label(t(STR_TREE_BTN_BFS));
    gtk_widget_add_css_class(btn_run_bfs, "btn-action");
    g_signal_connect(btn_run_bfs, "clicked", G_CALLBACK(on_run_bfs_clicked), NULL);
    gtk_box_append(GTK_BOX(card_trav), btn_run_bfs);

    btn_order_tree = gtk_button_new_with_label(t(STR_TREE_BTN_ORDER));
    gtk_widget_add_css_class(btn_order_tree, "btn-action");
    g_signal_connect(btn_order_tree, "clicked", G_CALLBACK(on_order_tree_clicked), NULL);
    gtk_box_append(GTK_BOX(card_trav), btn_order_tree);

    btn_convert_bin = gtk_button_new_with_label(t(STR_TREE_BTN_CONVERT));
    gtk_widget_add_css_class(btn_convert_bin, "btn-action-primary");
    gtk_widget_set_sensitive(btn_convert_bin, FALSE);
    g_signal_connect(btn_convert_bin, "clicked", G_CALLBACK(on_convert_bin_clicked), NULL);
    gtk_box_append(GTK_BOX(card_trav), btn_convert_bin);

    gtk_box_append(GTK_BOX(left_box), card_trav);

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled_left), left_box);
    gtk_box_append(GTK_BOX(main_hbox), scrolled_left);

    /* ═══ ZONE DROITE : VISUALISATION CAIRO (~75%), SÉQUENCES & BARRE D'ÉTAT ═══ */
    GtkWidget *right_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_hexpand(right_box, TRUE);
    gtk_widget_set_vexpand(right_box, TRUE);

    scrolled_da = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled_da), GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_hexpand(scrolled_da, TRUE);
    gtk_widget_set_vexpand(scrolled_da, TRUE);

    da_arbres = gtk_drawing_area_new();
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(da_arbres), on_draw_arbres, NULL, NULL);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled_da), da_arbres);
    gtk_box_append(GTK_BOX(right_box), scrolled_da);

    /* Zone en lecture seule sous le canvas : séquences complètes avec défilement horizontal */
    GtkWidget *scrolled_seq = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled_seq), GTK_POLICY_AUTOMATIC, GTK_POLICY_NEVER);
    gtk_widget_add_css_class(scrolled_seq, "tree-sequences-bar");
    gtk_widget_set_margin_start(scrolled_seq, 14);
    gtk_widget_set_margin_end(scrolled_seq, 14);
    gtk_widget_set_margin_top(scrolled_seq, 4);

    GtkWidget *seq_grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(seq_grid), 2);
    gtk_grid_set_column_spacing(GTK_GRID(seq_grid), 10);

    static const StringId seq_key_ids[4] = {
        STR_TREE_SEQ_PRE_LBL, STR_TREE_SEQ_IN_LBL, STR_TREE_SEQ_POST_LBL, STR_TREE_SEQ_BFS_LBL
    };
    for (int k = 0; k < 4; ++k) {
        lbl_seq_keys[k] = gtk_label_new(t(seq_key_ids[k]));
        gtk_widget_add_css_class(lbl_seq_keys[k], "tree-seq-key");
        gtk_widget_set_halign(lbl_seq_keys[k], GTK_ALIGN_START);

        lbl_seq_vals[k] = gtk_label_new("—");
        gtk_widget_add_css_class(lbl_seq_vals[k], "tree-seq-val");
        gtk_widget_set_halign(lbl_seq_vals[k], GTK_ALIGN_START);
        gtk_label_set_selectable(GTK_LABEL(lbl_seq_vals[k]), TRUE);
        gtk_label_set_wrap(GTK_LABEL(lbl_seq_vals[k]), FALSE);

        gtk_grid_attach(GTK_GRID(seq_grid), lbl_seq_keys[k], 0, k, 1, 1);
        gtk_grid_attach(GTK_GRID(seq_grid), lbl_seq_vals[k], 1, k, 1, 1);
    }
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled_seq), seq_grid);
    gtk_box_append(GTK_BOX(right_box), scrolled_seq);

    GtkWidget *info_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_add_css_class(info_bar, "listes-info-bar");
    gtk_widget_set_margin_start(info_bar, 14);
    gtk_widget_set_margin_end(info_bar, 14);
    gtk_widget_set_margin_top(info_bar, 6);
    gtk_widget_set_margin_bottom(info_bar, 8);

    lbl_stat_size = gtk_label_new("Nœuds : 7");
    gtk_widget_add_css_class(lbl_stat_size, "badge-stat-n");

    lbl_stat_leaves = gtk_label_new("Feuilles : 4");
    gtk_widget_add_css_class(lbl_stat_leaves, "badge-stat-n");

    lbl_stat_depth = gtk_label_new("Profondeur : 3");
    gtk_widget_add_css_class(lbl_stat_depth, "badge-stat-n");
    gtk_widget_set_tooltip_text(lbl_stat_depth, t(STR_TREE_DEPTH_TOOLTIP));

    lbl_stat_type = gtk_label_new("Arbre Binaire · int");
    gtk_widget_add_css_class(lbl_stat_type, "badge-stat-n");

    lbl_stat_complexity = gtk_label_new("—");
    gtk_widget_add_css_class(lbl_stat_complexity, "badge-complexity");
    gtk_widget_add_css_class(lbl_stat_complexity, "badge-idle");

    lbl_stat_msg = gtk_label_new(t(STR_TREE_STATUS_READY));
    gtk_widget_add_css_class(lbl_stat_msg, "badge-stat-msg");
    gtk_widget_set_hexpand(lbl_stat_msg, TRUE);
    gtk_widget_set_halign(lbl_stat_msg, GTK_ALIGN_START);

    GtkWidget *speed_sep = gtk_separator_new(GTK_ORIENTATION_VERTICAL);

    lbl_speed_title = gtk_label_new(t(STR_LIST_SPEED_LBL));
    gtk_widget_add_css_class(lbl_speed_title, "field-label");
    gtk_widget_set_margin_top(lbl_speed_title, 0);
    gtk_widget_set_margin_bottom(lbl_speed_title, 0);

    GtkWidget *scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.5, 2.5, 0.1);
    gtk_range_set_value(GTK_RANGE(scale), 1.0);
    gtk_widget_set_size_request(scale, 105, -1);
    g_signal_connect(scale, "value-changed", G_CALLBACK(on_tree_speed_changed), NULL);

    lbl_speed_val = gtk_label_new("1.0x");
    gtk_widget_add_css_class(lbl_speed_val, "field-label");
    gtk_widget_set_margin_top(lbl_speed_val, 0);
    gtk_widget_set_margin_bottom(lbl_speed_val, 0);
    gtk_widget_set_size_request(lbl_speed_val, 34, -1);

    gtk_box_append(GTK_BOX(info_bar), lbl_stat_size);
    gtk_box_append(GTK_BOX(info_bar), lbl_stat_leaves);
    gtk_box_append(GTK_BOX(info_bar), lbl_stat_depth);
    gtk_box_append(GTK_BOX(info_bar), lbl_stat_type);
    gtk_box_append(GTK_BOX(info_bar), lbl_stat_complexity);
    gtk_box_append(GTK_BOX(info_bar), lbl_stat_msg);
    gtk_box_append(GTK_BOX(info_bar), speed_sep);
    gtk_box_append(GTK_BOX(info_bar), lbl_speed_title);
    gtk_box_append(GTK_BOX(info_bar), scale);
    gtk_box_append(GTK_BOX(info_bar), lbl_speed_val);
    gtk_box_append(GTK_BOX(right_box), info_bar);

    gtk_box_append(GTK_BOX(main_hbox), right_box);

    sync_node_dropdowns();
    refresh_all_sequences();
    rafraichir_dimensions_da();
    update_tree_info_bar("—", TRUE, t(STR_TREE_STATUS_READY));

    return main_hbox;
}

/* ─── Internationalisation & Thème ─── */

void gui_arbres_actualiser_langue(void) {
    suppress_ui_signals = TRUE;

    if (lbl_sec_config)  gui_util_update_section_header(lbl_sec_config, 1, t(STR_TREE_SEC_CONFIG));
    if (lbl_size)        gtk_label_set_text(GTK_LABEL(lbl_size), t(STR_TREE_LBL_SIZE));
    if (btn_tree_gen)    gtk_button_set_label(GTK_BUTTON(btn_tree_gen), t(STR_LIST_BTN_GENERATE));
    if (btn_tree_clear)  gtk_button_set_label(GTK_BUTTON(btn_tree_clear), t(STR_TREE_BTN_CLEAR));
    if (btn_create_add)  gtk_button_set_label(GTK_BUTTON(btn_create_add), t(STR_TREE_BTN_CREATE_ADD));

    if (lbl_sec_crud)    gui_util_update_section_header(lbl_sec_crud, 2, t(STR_TREE_SEC_CRUD));
    if (lbl_crud_val)    gtk_label_set_text(GTK_LABEL(lbl_crud_val), t(STR_TREE_LBL_VALUE));
    if (lbl_crud_parent) gtk_label_set_text(GTK_LABEL(lbl_crud_parent), t(STR_TREE_LBL_PARENT));
    if (lbl_crud_pos)    gtk_label_set_text(GTK_LABEL(lbl_crud_pos), t(STR_TREE_LBL_POS));
    if (btn_crud_insert) gtk_button_set_label(GTK_BUTTON(btn_crud_insert), t(STR_BTN_INSERT));
    if (lbl_crud_target) gtk_label_set_text(GTK_LABEL(lbl_crud_target), t(STR_TREE_LBL_TARGET));
    if (lbl_crud_new_val)gtk_label_set_text(GTK_LABEL(lbl_crud_new_val), t(STR_TREE_LBL_NEW_VAL));
    if (btn_crud_modify) gtk_button_set_label(GTK_BUTTON(btn_crud_modify), t(STR_TREE_BTN_MODIFY));
    if (btn_crud_delete) gtk_button_set_label(GTK_BUTTON(btn_crud_delete), t(STR_BTN_DELETE));

    if (lbl_sec_trav)    gui_util_update_section_header(lbl_sec_trav, 3, t(STR_TREE_SEC_TRAV_TRANS));
    if (btn_tree_search) gtk_button_set_label(GTK_BUTTON(btn_tree_search), t(STR_LIST_BTN_SEARCH));
    if (btn_run_dfs)     gtk_button_set_label(GTK_BUTTON(btn_run_dfs), t(STR_TREE_BTN_DFS));
    if (btn_run_bfs)     gtk_button_set_label(GTK_BUTTON(btn_run_bfs), t(STR_TREE_BTN_BFS));
    if (btn_order_tree)  gtk_button_set_label(GTK_BUTTON(btn_order_tree), t(STR_TREE_BTN_ORDER));
    if (btn_convert_bin) gtk_button_set_label(GTK_BUTTON(btn_convert_bin), t(STR_TREE_BTN_CONVERT));
    if (lbl_speed_title) gtk_label_set_text(GTK_LABEL(lbl_speed_title), t(STR_LIST_SPEED_LBL));
    if (lbl_stat_depth)  gtk_widget_set_tooltip_text(lbl_stat_depth, t(STR_TREE_DEPTH_TOOLTIP));

    static const StringId seq_key_ids[4] = {
        STR_TREE_SEQ_PRE_LBL, STR_TREE_SEQ_IN_LBL, STR_TREE_SEQ_POST_LBL, STR_TREE_SEQ_BFS_LBL
    };
    for (int k = 0; k < 4; ++k) {
        if (lbl_seq_keys[k]) gtk_label_set_text(GTK_LABEL(lbl_seq_keys[k]), t(seq_key_ids[k]));
    }

    if (arbre_actif) {
        const char *ph = placeholder_for_dtype(arbre_actif->dtype);
        if (entry_create_val) gtk_entry_set_placeholder_text(GTK_ENTRY(entry_create_val), ph);
        if (entry_ins_val)    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_ins_val), ph);
        if (entry_mod_val)    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_mod_val), ph);
        if (entry_search_val) gtk_entry_set_placeholder_text(GTK_ENTRY(entry_search_val), ph);
    }

    if (dd_tree_kind) {
        guint sel = gtk_drop_down_get_selected(dd_tree_kind);
        const char *k_opts[] = { t(STR_TREE_KIND_BINARY), t(STR_TREE_KIND_NARY), NULL };
        gtk_drop_down_set_model(dd_tree_kind, G_LIST_MODEL(gtk_string_list_new(k_opts)));
        gtk_drop_down_set_selected(dd_tree_kind, sel);
    }
    if (dd_tree_dtype) {
        guint sel = gtk_drop_down_get_selected(dd_tree_dtype);
        const char *d_opts[] = { t(STR_TREE_TYPE_INT), t(STR_TREE_TYPE_FLOAT), t(STR_TREE_TYPE_CHAR), t(STR_TREE_TYPE_STRING), NULL };
        gtk_drop_down_set_model(dd_tree_dtype, G_LIST_MODEL(gtk_string_list_new(d_opts)));
        gtk_drop_down_set_selected(dd_tree_dtype, sel);
    }
    if (dd_ins_pos) {
        guint sel = gtk_drop_down_get_selected(dd_ins_pos);
        const char *p_opts[] = { t(STR_TREE_POS_AUTO_BST), t(STR_TREE_POS_LEFT), t(STR_TREE_POS_RIGHT), NULL };
        gtk_drop_down_set_model(dd_ins_pos, G_LIST_MODEL(gtk_string_list_new(p_opts)));
        gtk_drop_down_set_selected(dd_ins_pos, sel);
    }
    if (dd_dfs_method) {
        guint sel = gtk_drop_down_get_selected(dd_dfs_method);
        const char *t_opts[] = { t(STR_TREE_TRAV_PRE), t(STR_TREE_TRAV_IN), t(STR_TREE_TRAV_POST), NULL };
        gtk_drop_down_set_model(dd_dfs_method, G_LIST_MODEL(gtk_string_list_new(t_opts)));
        gtk_drop_down_set_selected(dd_dfs_method, sel);
    }

    suppress_ui_signals = FALSE;

    sync_node_dropdowns();
    update_tree_info_bar(NULL, TRUE, NULL);
    if (da_arbres) gtk_widget_queue_draw(da_arbres);
}

void gui_arbres_actualiser_theme(void) {
    if (da_arbres) gtk_widget_queue_draw(da_arbres);
}

void gui_arbres_cleanup(void) {
    stop_tree_animation();
    clear_search_path();
    if (arbre_actif) {
        arbre_liberer(arbre_actif);
        arbre_actif = NULL;
    }
}
