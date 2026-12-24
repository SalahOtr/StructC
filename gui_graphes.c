/*
 * gui_graphes.c — Module graphique et interactif « Graphes & Plus Courts Chemins » (TP4)
 *
 * - Panneau latéral gauche compact (295px, hexpand = FALSE)
 * - Constructeur de graphe pondéré (+ ou -), orienté / non orienté
 * - Sommets typés : int, float, char, string
 * - Interaction souris directe (GtkGestureDrag) pour déplacer les sommets sur le canvas
 * - Algorithmes : Dijkstra (détection poids négatif) et Bellman-Ford (détection cycle négatif)
 * - Animation 60 FPS (gtk_widget_add_tick_callback) du relâchement des arêtes et chemin final émeraude
 */

#include "gui_graphes.h"
#include "graphes.h"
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

/* ─── État principal ─── */
static Graphe *graphe_actif = NULL;
static gboolean suppress_ui_signals = FALSE;

/* ─── Widgets Panneau Gauche ─── */
static GtkWidget *lbl_sec_config = NULL;
static GtkWidget *lbl_vtype = NULL;
static GtkDropDown *dd_vtype = NULL;
static GtkDropDown *dd_orient = NULL;

static GtkWidget *entry_vertex_val = NULL;
static GtkWidget *btn_add_vertex = NULL;
static GtkDropDown *dd_del_vertex = NULL;
static GtkWidget *btn_del_vertex = NULL;

static GtkWidget *lbl_edge_src = NULL;
static GtkDropDown *dd_edge_src = NULL;
static GtkWidget *lbl_edge_dst = NULL;
static GtkDropDown *dd_edge_dst = NULL;
static GtkWidget *lbl_edge_weight = NULL;
static GtkWidget *entry_edge_weight = NULL;
static GtkWidget *btn_add_edge = NULL;
static GtkWidget *btn_del_edge = NULL;

static GtkWidget *btn_random_graph = NULL;
static GtkWidget *btn_clear_graph = NULL;
static GtkWidget *btn_demo_neg = NULL;

static GtkWidget *lbl_sec_shortest = NULL;
static GtkWidget *lbl_sp_start = NULL;
static GtkDropDown *dd_sp_start = NULL;
static GtkWidget *lbl_sp_end = NULL;
static GtkDropDown *dd_sp_end = NULL;
static GtkDropDown *dd_sp_algo = NULL;
static GtkWidget *btn_compute_sp = NULL;

static GtkWidget *lbl_speed_title = NULL;
static GtkWidget *lbl_speed_val = NULL;

/* ─── Widgets Canvas & Barre d'état ─── */
static GtkWidget *da_graphes = NULL;
static GtkWidget *lbl_stat_v = NULL;
static GtkWidget *lbl_stat_e = NULL;
static GtkWidget *lbl_stat_conn = NULL;
static GtkWidget *lbl_stat_comp = NULL;
static GtkWidget *lbl_stat_msg = NULL;
static GtkWidget *btn_details_popover = NULL;
static GtkWidget *lbl_details_popover = NULL;

/* ─── Interaction Souris (GtkGestureDrag) ─── */
static int dragged_vertex_idx = -1;
static double drag_start_canvas_x = 0.0;
static double drag_start_canvas_y = 0.0;
static double drag_orig_norm_x = 0.0;
static double drag_orig_norm_y = 0.0;

/* ─── État d'animation Plus Court Chemin (60 FPS) ─── */
static ShortestPathResult *sp_result = NULL;
static gboolean sp_anim_running = FALSE;
static gboolean sp_anim_finished = FALSE;
static size_t sp_anim_step = 0;
static guint graph_tick_id = 0;
static gint64 graph_anim_start_us = 0;
static double graph_anim_speed = 1.0;

/* Distances progressives affichées pendant l'animation */
static double live_dist[MAX_GRAPH_VERTICES];
static bool live_known[MAX_GRAPH_VERTICES];

/* ─── Utilitaires ─── */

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

static void format_weight(double w, char *buf, size_t sz) {
    snprintf(buf, sz, "%.2f", w);
    char *dot = strchr(buf, '.');
    if (dot) {
        size_t len = strlen(buf);
        while (len > 0 && buf[len - 1] == '0') buf[--len] = '\0';
        if (len > 0 && buf[len - 1] == '.') buf[--len] = '\0';
    }
    if (strcmp(buf, "-0") == 0) snprintf(buf, sz, "0");
}

static void clear_sp_state(void) {
    if (graph_tick_id != 0 && da_graphes) {
        gtk_widget_remove_tick_callback(da_graphes, graph_tick_id);
        graph_tick_id = 0;
    }
    if (sp_result) {
        graphe_liberer_resultat(sp_result);
        sp_result = NULL;
    }
    sp_anim_running = FALSE;
    sp_anim_finished = FALSE;
    sp_anim_step = 0;
    for (int i = 0; i < MAX_GRAPH_VERTICES; ++i) {
        live_dist[i] = 0.0;
        live_known[i] = false;
    }
}

static void get_canvas_bounds(int width, int height, double *mx, double *my, double *aw, double *ah) {
    *mx = 58.0;
    *my = 52.0;
    *aw = (double)width - 2.0 * (*mx);
    *ah = (double)height - 2.0 * (*my);
    if (*aw < 220.0) *aw = 220.0;
    if (*ah < 220.0) *ah = 220.0;
}

static const char* placeholder_for_graph_dtype(GraphDataType dt) {
    LangId l = i18n_get_lang();
    const char *pfx = (l == LANG_AR) ? "مثال: " : ((l == LANG_EN) ? "e.g. " : "ex: ");
    static char ph_buf[48];
    switch (dt) {
        case GRAPH_TYPE_INT:    snprintf(ph_buf, sizeof(ph_buf), "%s10", pfx); break;
        case GRAPH_TYPE_FLOAT:  snprintf(ph_buf, sizeof(ph_buf), "%s3.14", pfx); break;
        case GRAPH_TYPE_CHAR:   snprintf(ph_buf, sizeof(ph_buf), "%sA", pfx); break;
        case GRAPH_TYPE_STRING: snprintf(ph_buf, sizeof(ph_buf), "%sRabat", pfx); break;
        default:                snprintf(ph_buf, sizeof(ph_buf), "%sA", pfx); break;
    }
    return ph_buf;
}

static void update_vertex_entry_config(GraphDataType dt) {
    if (!entry_vertex_val) return;
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_vertex_val), placeholder_for_graph_dtype(dt));
    if (dt == GRAPH_TYPE_CHAR) {
        const char *cur = gtk_editable_get_text(GTK_EDITABLE(entry_vertex_val));
        if (cur && strlen(cur) > 1) gtk_editable_set_text(GTK_EDITABLE(entry_vertex_val), "");
        gtk_entry_set_max_length(GTK_ENTRY(entry_vertex_val), 1);
    } else {
        gtk_entry_set_max_length(GTK_ENTRY(entry_vertex_val), 31);
    }
}

static const char* err_msg_for_graph_dtype(GraphDataType dt) {
    switch (dt) {
        case GRAPH_TYPE_INT:    return t(STR_TREE_ERR_INT);
        case GRAPH_TYPE_FLOAT:  return t(STR_TREE_ERR_FLOAT);
        case GRAPH_TYPE_CHAR:   return t(STR_TREE_ERR_CHAR);
        case GRAPH_TYPE_STRING: return t(STR_TREE_ERR_STRING);
        default:                return t(STR_GRAPH_ERR_VERTEX);
    }
}

static void refresh_details_popover(void) {
    if (!lbl_details_popover) return;
    if (!graphe_actif || !sp_result) {
        gtk_label_set_text(GTK_LABEL(lbl_details_popover), t(STR_GRAPH_DETAILS_EMPTY));
        return;
    }
    if (sp_result->status == SP_STATUS_ERR_NEGATIVE_WEIGHT_DIJKSTRA) {
        gtk_label_set_text(GTK_LABEL(lbl_details_popover), t(STR_GRAPH_ERR_NEG_DIJKSTRA));
        return;
    }

    const char *algo_name = (sp_result->algo == SP_ALGO_DIJKSTRA) ? "Dijkstra" : "Bellman-Ford";
    const char *src_lbl = (sp_result->start_idx >= 0 && (size_t)sp_result->start_idx < graphe_actif->nb_sommets)
                        ? graphe_actif->sommets[sp_result->start_idx].label : "?";

    GString *gs = g_string_new("");
    g_string_append_printf(gs, t(STR_GRAPH_DETAILS_TITLE), src_lbl, algo_name);
    g_string_append(gs, "\n");

    if (sp_result->status == SP_STATUS_ERR_NEGATIVE_CYCLE) {
        g_string_append(gs, "\n");
        g_string_append(gs, t(STR_GRAPH_ERR_NEG_CYCLE));
        if (sp_result->neg_cycle_len > 0) {
            g_string_append(gs, "\n[");
            for (size_t i = sp_result->neg_cycle_len; i > 0; --i) {
                int idx = sp_result->neg_cycle_nodes[i - 1];
                if (idx >= 0 && (size_t)idx < graphe_actif->nb_sommets) {
                    g_string_append(gs, graphe_actif->sommets[idx].label);
                    if (i > 1) g_string_append(gs, " → ");
                }
            }
            g_string_append(gs, "]\n");
        }
    }

    for (size_t i = 0; i < graphe_actif->nb_sommets; ++i) {
        char dbuf[32];
        if (sp_result->reachable[i]) format_weight(sp_result->distances[i], dbuf, sizeof(dbuf));
        else snprintf(dbuf, sizeof(dbuf), "∞");
        g_string_append_printf(gs, "\n• %s : %s", graphe_actif->sommets[i].label, dbuf);
    }

    gtk_label_set_text(GTK_LABEL(lbl_details_popover), gs->str);
    g_string_free(gs, TRUE);
}

static void sync_vertex_dropdowns(void) {
    if (!graphe_actif) return;
    suppress_ui_signals = TRUE;

    const char *v_opts[MAX_GRAPH_VERTICES + 2];
    size_t n = graphe_actif->nb_sommets;
    if (n == 0) {
        v_opts[0] = "—";
        v_opts[1] = NULL;
    } else {
        for (size_t i = 0; i < n; ++i) {
            v_opts[i] = graphe_actif->sommets[i].label;
        }
        v_opts[n] = NULL;
    }

    GtkDropDown *dds[3] = { dd_del_vertex, dd_edge_src, dd_edge_dst };
    for (int k = 0; k < 3; ++k) {
        if (!dds[k]) continue;
        guint prev = gtk_drop_down_get_selected(dds[k]);
        gtk_drop_down_set_model(dds[k], G_LIST_MODEL(gtk_string_list_new(v_opts)));
        guint def_idx = (k == 2 && n > 1) ? 1 : 0;
        gtk_drop_down_set_selected(dds[k], (n > 0 && prev < n) ? prev : def_idx);
    }

    if (dd_sp_start) {
        guint prev = gtk_drop_down_get_selected(dd_sp_start);
        gtk_drop_down_set_model(dd_sp_start, G_LIST_MODEL(gtk_string_list_new(v_opts)));
        gtk_drop_down_set_selected(dd_sp_start, (n > 0 && prev < n) ? prev : 0);
    }

    if (dd_sp_end) {
        const char *end_opts[MAX_GRAPH_VERTICES + 3];
        if (n == 0) {
            end_opts[0] = "—";
            end_opts[1] = NULL;
        } else {
            for (size_t i = 0; i < n; ++i) {
                end_opts[i] = graphe_actif->sommets[i].label;
            }
            end_opts[n] = t(STR_GRAPH_ALL_NODES);
            end_opts[n + 1] = NULL;
        }
        guint prev = gtk_drop_down_get_selected(dd_sp_end);
        gtk_drop_down_set_model(dd_sp_end, G_LIST_MODEL(gtk_string_list_new(end_opts)));
        guint def_end = (n > 1) ? (guint)(n - 1) : 0;
        gtk_drop_down_set_selected(dd_sp_end, (n > 0 && prev <= n) ? prev : def_end);
    }

    suppress_ui_signals = FALSE;
}

static void update_graph_info_bar(const char *complexity_str, gboolean is_ok_badge, const char *msg) {
    if (!graphe_actif) return;

    if (lbl_stat_v) {
        char buf[64];
        snprintf(buf, sizeof(buf), "%s %zu", t(STR_GRAPH_STAT_VERTICES), graphe_actif->nb_sommets);
        gtk_label_set_text(GTK_LABEL(lbl_stat_v), buf);
    }
    if (lbl_stat_e) {
        char buf[64];
        snprintf(buf, sizeof(buf), "%s %zu", t(STR_GRAPH_STAT_EDGES), graphe_nb_aretes(graphe_actif));
        gtk_label_set_text(GTK_LABEL(lbl_stat_e), buf);
    }
    if (lbl_stat_conn) {
        if (!graphe_actif->est_oriente) {
            bool conn = graphe_est_connexe(graphe_actif);
            gtk_label_set_text(GTK_LABEL(lbl_stat_conn), conn ? t(STR_GRAPH_STAT_CONNECTED) : t(STR_GRAPH_STAT_DISCONNECTED));
        } else if (graphe_actif->nb_sommets == 0) {
            gtk_label_set_text(GTK_LABEL(lbl_stat_conn), t(STR_GRAPH_STAT_CONNECTED));
        } else {
            int src_idx = dd_sp_start ? (int)gtk_drop_down_get_selected(dd_sp_start) : 0;
            if (src_idx < 0 || (size_t)src_idx >= graphe_actif->nb_sommets) src_idx = 0;

            size_t nb_vis = 0;
            int *vis = graphe_parcours_bfs(graphe_actif, src_idx, &nb_vis);
            bool seen[MAX_GRAPH_VERTICES] = { false };
            if (vis) {
                for (size_t k = 0; k < nb_vis; ++k) {
                    if (vis[k] >= 0 && vis[k] < MAX_GRAPH_VERTICES) seen[vis[k]] = true;
                }
                free(vis);
            }
            GString *unreach = g_string_new("");
            for (size_t i = 0; i < graphe_actif->nb_sommets; ++i) {
                if (!seen[i]) {
                    if (unreach->len > 0) g_string_append(unreach, ", ");
                    g_string_append(unreach, graphe_actif->sommets[i].label);
                }
            }
            if (unreach->len == 0) {
                gtk_label_set_text(GTK_LABEL(lbl_stat_conn), t(STR_GRAPH_STAT_CONNECTED));
            } else {
                char buf[256];
                snprintf(buf, sizeof(buf), t(STR_GRAPH_STAT_UNREACH_SRC), unreach->str);
                gtk_label_set_text(GTK_LABEL(lbl_stat_conn), buf);
            }
            g_string_free(unreach, TRUE);
        }
    }
    if (lbl_stat_comp && complexity_str) {
        gtk_label_set_text(GTK_LABEL(lbl_stat_comp), complexity_str);
        gtk_widget_remove_css_class(lbl_stat_comp, "badge-o1");
        gtk_widget_remove_css_class(lbl_stat_comp, "badge-on");
        gtk_widget_add_css_class(lbl_stat_comp, is_ok_badge ? "badge-o1" : "badge-on");
    }
    if (lbl_stat_msg && msg) {
        gtk_label_set_text(GTK_LABEL(lbl_stat_msg), msg);
    }
    refresh_details_popover();
}

static void format_final_sp_message(void) {
    if (!sp_result || !graphe_actif) return;

    const char *comp = (sp_result->algo == SP_ALGO_DIJKSTRA) ? "O((V+E) log V)" : "O(V · E)";

    if (sp_result->status == SP_STATUS_ERR_NEGATIVE_CYCLE) {
        GString *gs = g_string_new(t(STR_GRAPH_ERR_NEG_CYCLE));
        if (sp_result->neg_cycle_len > 0) {
            g_string_append(gs, " [");
            for (size_t i = sp_result->neg_cycle_len; i > 0; --i) {
                int idx = sp_result->neg_cycle_nodes[i - 1];
                if (idx >= 0 && (size_t)idx < graphe_actif->nb_sommets) {
                    g_string_append(gs, graphe_actif->sommets[idx].label);
                    if (i > 1) g_string_append(gs, " → ");
                }
            }
            g_string_append(gs, "]");
        }
        update_graph_info_bar(comp, FALSE, gs->str);
        g_string_free(gs, TRUE);
        return;
    }

    if (sp_result->status == SP_STATUS_ERR_UNREACHABLE) {
        update_graph_info_bar(comp, FALSE, t(STR_GRAPH_ERR_UNREACHABLE));
        return;
    }

    if (sp_result->status == SP_STATUS_OK) {
        if (sp_result->end_idx >= 0 && sp_result->path_len > 0) {
            char cost_buf[32];
            format_weight(sp_result->total_cost, cost_buf, sizeof(cost_buf));

            GString *gs = g_string_new(t(STR_GRAPH_STATUS_SP_OK));
            g_string_append(gs, " ");
            for (size_t i = 0; i < sp_result->path_len; ++i) {
                int idx = sp_result->path[i];
                g_string_append(gs, graphe_actif->sommets[idx].label);
                if (i + 1 < sp_result->path_len) g_string_append(gs, " → ");
            }
            g_string_append_printf(gs, "  (%s %s)", t(STR_GRAPH_STATUS_COST), cost_buf);
            update_graph_info_bar(comp, TRUE, gs->str);
            g_string_free(gs, TRUE);
        } else {
            /* Tous les sommets */
            GString *gs = g_string_new(t(STR_GRAPH_STATUS_SP_OK));
            g_string_append(gs, " ");
            for (size_t i = 0; i < graphe_actif->nb_sommets; ++i) {
                char d_buf[32];
                if (sp_result->reachable[i]) format_weight(sp_result->distances[i], d_buf, sizeof(d_buf));
                else snprintf(d_buf, sizeof(d_buf), "∞");
                g_string_append_printf(gs, "%s:%s", graphe_actif->sommets[i].label, d_buf);
                if (i + 1 < graphe_actif->nb_sommets) g_string_append(gs, ", ");
            }
            update_graph_info_bar(comp, TRUE, gs->str);
            g_string_free(gs, TRUE);
        }
    }
}

/* ─── Animation 60 FPS du Cheminement ─── */

static gboolean on_graph_tick(GtkWidget *widget, GdkFrameClock *clock, gpointer user_data) {
    (void)widget; (void)user_data;
    if (!sp_anim_running || !sp_result) {
        graph_tick_id = 0;
        return G_SOURCE_REMOVE;
    }

    gint64 now = gdk_frame_clock_get_frame_time(clock);
    if (graph_anim_start_us == 0) graph_anim_start_us = now;

    double step_dur = 360000.0 / graph_anim_speed;
    if (sp_result->nb_steps > 25) {
        step_dur = 220000.0 / graph_anim_speed;
    }
    double elapsed = (double)(now - graph_anim_start_us);
    size_t next_step = (size_t)(elapsed / step_dur);

    if (next_step >= sp_result->nb_steps) {
        sp_anim_step = sp_result->nb_steps;
        for (size_t i = 0; i < graphe_actif->nb_sommets; ++i) {
            live_known[i] = sp_result->reachable[i];
            live_dist[i] = sp_result->distances[i];
        }
        sp_anim_running = FALSE;
        sp_anim_finished = TRUE;
        graph_tick_id = 0;
        format_final_sp_message();
        gtk_widget_queue_draw(da_graphes);
        return G_SOURCE_REMOVE;
    }

    if (next_step != sp_anim_step || sp_anim_step == 0) {
        sp_anim_step = next_step;
        for (int i = 0; i < MAX_GRAPH_VERTICES; ++i) live_known[i] = false;
        live_known[sp_result->start_idx] = true;
        live_dist[sp_result->start_idx] = 0.0;
        for (size_t s = 0; s <= sp_anim_step && s < sp_result->nb_steps; ++s) {
            const PathAnimStep *st = &sp_result->steps[s];
            if (st->edge_v >= 0 && st->relaxed) {
                live_known[st->edge_v] = true;
                live_dist[st->edge_v] = st->dist_v;
            }
        }
    }

    gtk_widget_queue_draw(da_graphes);
    return G_SOURCE_CONTINUE;
}

/* ─── Helpers Visuels pour Chemin Final & Cycle Négatif ─── */

static gboolean is_edge_on_final_path(int u, int v) {
    if (!sp_result || !sp_anim_finished || sp_result->status != SP_STATUS_OK) return FALSE;
    if (sp_result->end_idx >= 0) {
        for (size_t i = 0; i + 1 < sp_result->path_len; ++i) {
            int a = sp_result->path[i];
            int b = sp_result->path[i + 1];
            if (a == u && b == v) return TRUE;
            if (!graphe_actif->est_oriente && a == v && b == u) return TRUE;
        }
        return FALSE;
    } else {
        /* Mode Tous les sommets : arbre des plus courts chemins */
        if (sp_result->parent[v] == u) return TRUE;
        if (!graphe_actif->est_oriente && sp_result->parent[u] == v) return TRUE;
        return FALSE;
    }
}

static gboolean is_node_on_final_path(int idx) {
    if (!sp_result || !sp_anim_finished || sp_result->status != SP_STATUS_OK) return FALSE;
    if (sp_result->end_idx >= 0) {
        for (size_t i = 0; i < sp_result->path_len; ++i) {
            if (sp_result->path[i] == idx) return TRUE;
        }
        return FALSE;
    } else {
        return sp_result->reachable[idx];
    }
}

static gboolean is_node_in_neg_cycle(int idx) {
    if (!sp_result || !sp_anim_finished || sp_result->status != SP_STATUS_ERR_NEGATIVE_CYCLE) return FALSE;
    for (size_t i = 0; i < sp_result->neg_cycle_len; ++i) {
        if (sp_result->neg_cycle_nodes[i] == idx) return TRUE;
    }
    return FALSE;
}

/* ─── Rendu Cairo Interactif du Graphe ─── */

static void on_draw_graphes(GtkDrawingArea *da, cairo_t *cr, int width, int height, gpointer user_data) {
    (void)da; (void)user_data;
    int is_dark = gui_trilab_get_theme();

    if (is_dark) cairo_set_source_rgb(cr, 0.11, 0.11, 0.12);
    else cairo_set_source_rgb(cr, 0.98, 0.98, 0.99);
    cairo_paint(cr);

    if (!graphe_actif || graphe_actif->nb_sommets == 0) {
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
        const char *msg = t(STR_GRAPH_EMPTY);
        cairo_text_extents(cr, msg, &te);
        cairo_move_to(cr, cx - te.width * 0.5, cy + te.height * 0.5);
        cairo_show_text(cr, msg);
        cairo_restore(cr);
        return;
    }

    double mx, my, aw, ah;
    get_canvas_bounds(width, height, &mx, &my, &aw, &ah);
    double node_r = 22.0;

    const PathAnimStep *cur_step = NULL;
    if (sp_anim_running && sp_result && sp_anim_step < sp_result->nb_steps) {
        cur_step = &sp_result->steps[sp_anim_step];
    }

    /* 1. Tracer les arêtes en 2 passes (normales d'abord, puis surbrillance) et badges en 2 passes */
    typedef struct {
        size_t u, v;
        double x1, y1, x2, y2;
        double ctrl_x, ctrl_y;
        double badge_x, badge_y;
        double dx, dy;
        gboolean has_bidir;
        gboolean is_final;
        gboolean is_active;
        gboolean is_neg_cycle;
        gboolean relaxed;
    } DrawEdge;

    DrawEdge edges_buf[MAX_GRAPH_VERTICES * MAX_GRAPH_VERTICES];
    size_t nb_draw_edges = 0;

    for (size_t i = 0; i < graphe_actif->nb_sommets; ++i) {
        size_t j_start = graphe_actif->est_oriente ? 0 : i + 1;
        for (size_t j = j_start; j < graphe_actif->nb_sommets; ++j) {
            if (!graphe_actif->adj[i][j]) continue;

            double x1 = mx + graphe_actif->sommets[i].x * aw;
            double y1 = my + graphe_actif->sommets[i].y * ah;
            double x2 = mx + graphe_actif->sommets[j].x * aw;
            double y2 = my + graphe_actif->sommets[j].y * ah;

            double dx = x2 - x1;
            double dy = y2 - y1;
            double len = sqrt(dx * dx + dy * dy);
            if (len < 1.0) continue;
            double ux = dx / len;
            double uy = dy / len;

            gboolean has_bidir = (graphe_actif->est_oriente && graphe_actif->adj[j][i]);
            double curve_off = has_bidir ? 38.0 : 0.0;
            double nx_perp = -uy;
            double ny_perp = ux;

            double ctrl_x = (x1 + x2) * 0.5 + nx_perp * curve_off;
            double ctrl_y = (y1 + y2) * 0.5 + ny_perp * curve_off;

            double t_w = has_bidir ? 0.43 : 0.50;
            double mt = 1.0 - t_w;
            double badge_x = has_bidir ? (mt * mt * x1 + 2.0 * mt * t_w * ctrl_x + t_w * t_w * x2) : ((x1 + x2) * 0.5);
            double badge_y = has_bidir ? (mt * mt * y1 + 2.0 * mt * t_w * ctrl_y + t_w * t_w * y2) : ((y1 + y2) * 0.5);

            gboolean is_final_edge = is_edge_on_final_path((int)i, (int)j);
            gboolean is_active_edge = (cur_step && cur_step->edge_u == (int)i && cur_step->edge_v == (int)j);
            if (!is_active_edge && !graphe_actif->est_oriente && cur_step &&
                cur_step->edge_u == (int)j && cur_step->edge_v == (int)i) {
                is_active_edge = TRUE;
            }
            gboolean is_neg_cycle_edge = (is_node_in_neg_cycle((int)i) && is_node_in_neg_cycle((int)j));

            DrawEdge *de = &edges_buf[nb_draw_edges++];
            de->u = i; de->v = j;
            de->x1 = x1; de->y1 = y1; de->x2 = x2; de->y2 = y2;
            de->ctrl_x = ctrl_x; de->ctrl_y = ctrl_y;
            de->badge_x = badge_x; de->badge_y = badge_y;
            de->dx = dx; de->dy = dy;
            de->has_bidir = has_bidir;
            de->is_final = is_final_edge;
            de->is_active = is_active_edge;
            de->is_neg_cycle = is_neg_cycle_edge;
            de->relaxed = (cur_step && cur_step->relaxed) ? TRUE : FALSE;
        }
    }

    /* Passe 1a & 1b : Tracé des lignes et flèches (normales puis surbrillance) */
    for (int pass = 0; pass < 2; ++pass) {
        for (size_t e = 0; e < nb_draw_edges; ++e) {
            const DrawEdge *de = &edges_buf[e];
            gboolean is_hl = (de->is_final || de->is_active || de->is_neg_cycle);
            if ((pass == 0 && is_hl) || (pass == 1 && !is_hl)) continue;

            cairo_save(cr);
            if (de->is_final) {
                cairo_set_source_rgba(cr, 0.06, 0.73, 0.51, 0.28);
                cairo_set_line_width(cr, 10.0);
                cairo_move_to(cr, de->x1, de->y1);
                if (de->has_bidir) cairo_curve_to(cr, de->ctrl_x, de->ctrl_y, de->ctrl_x, de->ctrl_y, de->x2, de->y2);
                else cairo_line_to(cr, de->x2, de->y2);
                cairo_stroke(cr);

                cairo_set_source_rgba(cr, 0.06, 0.73, 0.51, 1.0);
                cairo_set_line_width(cr, 4.2);
            } else if (de->is_neg_cycle) {
                cairo_set_source_rgba(cr, 1.0, 0.23, 0.19, 0.95);
                cairo_set_line_width(cr, 3.6);
            } else if (de->is_active) {
                if (de->relaxed) cairo_set_source_rgba(cr, 0.0, 0.48, 1.0, 0.95);
                else cairo_set_source_rgba(cr, 1.0, 0.58, 0.0, 0.95);
                cairo_set_line_width(cr, 3.4);
            } else {
                if (is_dark) cairo_set_source_rgba(cr, 0.42, 0.46, 0.52, 0.80);
                else cairo_set_source_rgba(cr, 0.62, 0.65, 0.72, 0.85);
                cairo_set_line_width(cr, 2.0);
            }

            cairo_move_to(cr, de->x1, de->y1);
            if (de->has_bidir) cairo_curve_to(cr, de->ctrl_x, de->ctrl_y, de->ctrl_x, de->ctrl_y, de->x2, de->y2);
            else cairo_line_to(cr, de->x2, de->y2);
            cairo_stroke(cr);

            if (graphe_actif->est_oriente) {
                double dir_x = de->has_bidir ? (de->x2 - de->ctrl_x) : de->dx;
                double dir_y = de->has_bidir ? (de->y2 - de->ctrl_y) : de->dy;
                double angle = atan2(dir_y, dir_x);
                double tip_x = de->x2 - cos(angle) * (node_r + 2.0);
                double tip_y = de->y2 - sin(angle) * (node_r + 2.0);
                draw_arrow_head(cr, tip_x, tip_y, angle, de->is_final ? 11.0 : 9.0);
            }
            cairo_restore(cr);
        }
    }

    /* Passe 2a & 2b : Badges de poids (normaux d'abord, chemin en surbrillance en dernier) */
    for (int pass = 0; pass < 2; ++pass) {
        for (size_t e = 0; e < nb_draw_edges; ++e) {
            const DrawEdge *de = &edges_buf[e];
            gboolean is_hl = (de->is_final || de->is_active);
            if ((pass == 0 && is_hl) || (pass == 1 && !is_hl)) continue;

            cairo_save(cr);
            char w_str[32];
            format_weight(graphe_actif->poids[de->u][de->v], w_str, sizeof(w_str));
            cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
            cairo_set_font_size(cr, 11.0);
            cairo_text_extents_t wte;
            cairo_text_extents(cr, w_str, &wte);

            double bw = wte.width + 12.0;
            if (bw < 22.0) bw = 22.0;
            double bh = 19.0;
            double bx = de->badge_x - bw * 0.5;
            double by = de->badge_y - bh * 0.5;

            gboolean is_neg_w = (graphe_actif->poids[de->u][de->v] < 0.0);
            cairo_rounded_rect(cr, bx, by, bw, bh, 6.0);
            if (de->is_final) {
                cairo_set_source_rgb(cr, 0.06, 0.73, 0.51);
            } else if (is_neg_w) {
                cairo_set_source_rgb(cr, is_dark ? 0.38 : 1.0, is_dark ? 0.14 : 0.90, is_dark ? 0.14 : 0.90);
            } else {
                cairo_set_source_rgb(cr, is_dark ? 0.19 : 1.0, is_dark ? 0.19 : 1.0, is_dark ? 0.21 : 1.0);
            }
            cairo_fill_preserve(cr);

            if (de->is_final) {
                cairo_set_source_rgb(cr, 0.04, 0.58, 0.40);
            } else if (is_neg_w) {
                cairo_set_source_rgb(cr, 1.0, 0.23, 0.19);
            } else {
                cairo_set_source_rgba(cr, is_dark ? 0.35 : 0.78, is_dark ? 0.35 : 0.80, is_dark ? 0.38 : 0.84, 1.0);
            }
            cairo_set_line_width(cr, 1.2);
            cairo_stroke(cr);

            if (de->is_final) {
                cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
            } else if (is_neg_w) {
                cairo_set_source_rgb(cr, is_dark ? 1.0 : 0.85, is_dark ? 0.45 : 0.12, is_dark ? 0.40 : 0.12);
            } else {
                cairo_set_source_rgb(cr, is_dark ? 0.92 : 0.15, is_dark ? 0.92 : 0.15, is_dark ? 0.95 : 0.18);
            }
            cairo_move_to(cr, de->badge_x - wte.width * 0.5 - wte.x_bearing, de->badge_y + wte.height * 0.5);
            cairo_show_text(cr, w_str);
            cairo_restore(cr);
        }
    }

    /* 2. Tracer les sommets */
    for (size_t i = 0; i < graphe_actif->nb_sommets; ++i) {
        double nx = mx + graphe_actif->sommets[i].x * aw;
        double ny = my + graphe_actif->sommets[i].y * ah;

        gboolean is_dragging = ((int)i == dragged_vertex_idx);
        gboolean is_curr = (cur_step && cur_step->current_node == (int)i);
        gboolean is_edge_dst = (cur_step && cur_step->edge_v == (int)i);
        gboolean is_final_node = is_node_on_final_path((int)i);
        gboolean is_neg_node = is_node_in_neg_cycle((int)i);

        cairo_save(cr);

        /* Halos d'animation */
        if (is_final_node) {
            cairo_arc(cr, nx, ny, node_r + 7.0, 0, 2.0 * M_PI);
            cairo_set_source_rgba(cr, 0.06, 0.73, 0.51, 0.32);
            cairo_fill(cr);
        } else if (is_neg_node) {
            cairo_arc(cr, nx, ny, node_r + 7.0, 0, 2.0 * M_PI);
            cairo_set_source_rgba(cr, 1.0, 0.23, 0.19, 0.35);
            cairo_fill(cr);
        } else if (is_curr || is_dragging) {
            cairo_arc(cr, nx, ny, node_r + 7.0, 0, 2.0 * M_PI);
            cairo_set_source_rgba(cr, 0.0, 0.48, 1.0, 0.35);
            cairo_fill(cr);
        } else if (is_edge_dst) {
            cairo_arc(cr, nx, ny, node_r + 6.0, 0, 2.0 * M_PI);
            cairo_set_source_rgba(cr, 1.0, 0.58, 0.0, 0.35);
            cairo_fill(cr);
        }

        /* Ombre douce */
        cairo_arc(cr, nx + 1.0, ny + 2.5, node_r, 0, 2.0 * M_PI);
        cairo_set_source_rgba(cr, 0, 0, 0, is_dark ? 0.42 : 0.10);
        cairo_fill(cr);

        /* Corps du sommet */
        cairo_arc(cr, nx, ny, node_r, 0, 2.0 * M_PI);
        if (is_final_node) {
            cairo_set_source_rgb(cr, 0.06, 0.73, 0.51);
        } else if (is_neg_node) {
            cairo_set_source_rgb(cr, 1.0, 0.23, 0.19);
        } else if (is_curr) {
            cairo_set_source_rgb(cr, 0.0, 0.48, 1.0);
        } else if (is_edge_dst) {
            cairo_set_source_rgb(cr, 1.0, 0.58, 0.0);
        } else {
            if (is_dark) cairo_set_source_rgb(cr, 0.17, 0.17, 0.19);
            else cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
        }
        cairo_fill_preserve(cr);

        /* Bordure */
        if (is_final_node) cairo_set_source_rgb(cr, 0.04, 0.58, 0.40);
        else if (is_neg_node) cairo_set_source_rgb(cr, 0.80, 0.15, 0.12);
        else if (is_curr || is_dragging) cairo_set_source_rgb(cr, 0.0, 0.48, 1.0);
        else if (is_edge_dst) cairo_set_source_rgb(cr, 0.85, 0.48, 0.0);
        else cairo_set_source_rgba(cr, 0.20, 0.72, 0.88, 0.90);
        cairo_set_line_width(cr, 2.2);
        cairo_stroke(cr);

        /* Label typé du sommet */
        cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
        size_t lbl_len = strlen(graphe_actif->sommets[i].label);
        cairo_set_font_size(cr, (lbl_len > 4) ? 10.5 : 13.5);

        if (is_final_node || is_neg_node || is_curr || is_edge_dst) {
            cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
        } else {
            if (is_dark) cairo_set_source_rgb(cr, 0.95, 0.95, 0.98);
            else cairo_set_source_rgb(cr, 0.11, 0.11, 0.12);
        }

        cairo_text_extents_t te;
        cairo_text_extents(cr, graphe_actif->sommets[i].label, &te);
        cairo_move_to(cr, nx - te.width * 0.5 - te.x_bearing, ny + te.height * 0.5);
        cairo_show_text(cr, graphe_actif->sommets[i].label);

        cairo_restore(cr);
    }

    /* 3. Étiquettes de distance d=... dessinées en dernier sur fond pill opaque assorti au thème */
    if ((sp_anim_running || sp_anim_finished) && sp_result &&
        sp_result->status != SP_STATUS_ERR_NEGATIVE_WEIGHT_DIJKSTRA) {
        for (size_t i = 0; i < graphe_actif->nb_sommets; ++i) {
            double nx = mx + graphe_actif->sommets[i].x * aw;
            double ny = my + graphe_actif->sommets[i].y * ah;
            gboolean is_final_node = is_node_on_final_path((int)i);

            char dbuf[32];
            if (live_known[i]) {
                char num[24];
                format_weight(live_dist[i], num, sizeof(num));
                snprintf(dbuf, sizeof(dbuf), "d=%s", num);
            } else {
                snprintf(dbuf, sizeof(dbuf), "d=∞");
            }

            cairo_save(cr);
            cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
            cairo_set_font_size(cr, 10.0);
            cairo_text_extents_t dte;
            cairo_text_extents(cr, dbuf, &dte);

            double pw = dte.width + 10.0;
            if (pw < 28.0) pw = 28.0;
            double ph = 16.0;
            double px = nx - pw * 0.5;
            double py = ny + node_r + 4.0;

            cairo_rounded_rect(cr, px, py, pw, ph, 5.0);
            if (is_dark) cairo_set_source_rgb(cr, 0.14, 0.14, 0.16);
            else         cairo_set_source_rgb(cr, 1.0, 1.0, 1.0);
            cairo_fill_preserve(cr);

            if (is_final_node) cairo_set_source_rgb(cr, 0.06, 0.73, 0.51);
            else if (is_dark)  cairo_set_source_rgb(cr, 0.34, 0.34, 0.38);
            else               cairo_set_source_rgb(cr, 0.78, 0.80, 0.84);
            cairo_set_line_width(cr, 1.1);
            cairo_stroke(cr);

            if (is_final_node) cairo_set_source_rgb(cr, 0.06, 0.73, 0.51);
            else if (is_dark)  cairo_set_source_rgb(cr, 0.86, 0.88, 0.92);
            else               cairo_set_source_rgb(cr, 0.22, 0.24, 0.28);

            cairo_move_to(cr, nx - dte.width * 0.5 - dte.x_bearing, py + ph * 0.5 + dte.height * 0.5 - 0.5);
            cairo_show_text(cr, dbuf);
            cairo_restore(cr);
        }
    }
}

/* ─── Interaction Souris (GtkGestureDrag) ─── */

static void on_canvas_drag_begin(GtkGestureDrag *gesture, double start_x, double start_y, gpointer user_data) {
    (void)gesture; (void)user_data;
    if (!graphe_actif || !da_graphes) return;

    int width = gtk_widget_get_width(da_graphes);
    int height = gtk_widget_get_height(da_graphes);
    double mx, my, aw, ah;
    get_canvas_bounds(width, height, &mx, &my, &aw, &ah);

    dragged_vertex_idx = -1;
    double best_d2 = 28.0 * 28.0;

    for (size_t i = 0; i < graphe_actif->nb_sommets; ++i) {
        double vx = mx + graphe_actif->sommets[i].x * aw;
        double vy = my + graphe_actif->sommets[i].y * ah;
        double dx = start_x - vx;
        double dy = start_y - vy;
        double d2 = dx * dx + dy * dy;
        if (d2 <= best_d2) {
            best_d2 = d2;
            dragged_vertex_idx = (int)i;
        }
    }

    if (dragged_vertex_idx >= 0) {
        drag_start_canvas_x = start_x;
        drag_start_canvas_y = start_y;
        drag_orig_norm_x = graphe_actif->sommets[dragged_vertex_idx].x;
        drag_orig_norm_y = graphe_actif->sommets[dragged_vertex_idx].y;
        gtk_widget_set_cursor_from_name(da_graphes, "grabbing");
        gtk_widget_queue_draw(da_graphes);
    }
}

static void on_canvas_drag_update(GtkGestureDrag *gesture, double offset_x, double offset_y, gpointer user_data) {
    (void)gesture; (void)user_data;
    if (dragged_vertex_idx < 0 || !graphe_actif || (size_t)dragged_vertex_idx >= graphe_actif->nb_sommets) return;

    int width = gtk_widget_get_width(da_graphes);
    int height = gtk_widget_get_height(da_graphes);
    double mx, my, aw, ah;
    get_canvas_bounds(width, height, &mx, &my, &aw, &ah);

    double nx = drag_orig_norm_x + offset_x / aw;
    double ny = drag_orig_norm_y + offset_y / ah;
    if (nx < 0.05) nx = 0.05;
    if (nx > 0.95) nx = 0.95;
    if (ny < 0.07) ny = 0.07;
    if (ny > 0.93) ny = 0.93;

    graphe_actif->sommets[dragged_vertex_idx].x = nx;
    graphe_actif->sommets[dragged_vertex_idx].y = ny;
    (void)drag_start_canvas_x;
    (void)drag_start_canvas_y;

    gtk_widget_queue_draw(da_graphes);
}

static void on_canvas_drag_end(GtkGestureDrag *gesture, double offset_x, double offset_y, gpointer user_data) {
    (void)gesture; (void)offset_x; (void)offset_y; (void)user_data;
    dragged_vertex_idx = -1;
    if (da_graphes) {
        gtk_widget_set_cursor_from_name(da_graphes, "grab");
        gtk_widget_queue_draw(da_graphes);
    }
}

/* ─── Callbacks Panneau Gauche ─── */

static void on_vtype_changed(GObject *o, GParamSpec *p, gpointer d) {
    (void)o; (void)p; (void)d;
    if (suppress_ui_signals || !graphe_actif) return;

    clear_sp_state();
    GraphDataType dt = (GraphDataType)gtk_drop_down_get_selected(dd_vtype);
    graphe_changer_type(graphe_actif, dt);
    graphe_preset_reseau(graphe_actif);

    update_vertex_entry_config(dt);

    sync_vertex_dropdowns();
    update_graph_info_bar("O(V + E)", TRUE, t(STR_GRAPH_STATUS_DRAG_HINT));
    if (da_graphes) gtk_widget_queue_draw(da_graphes);
}

static void on_orient_changed(GObject *o, GParamSpec *p, gpointer d) {
    (void)o; (void)p; (void)d;
    if (suppress_ui_signals || !graphe_actif) return;

    clear_sp_state();
    bool oriented = (gtk_drop_down_get_selected(dd_orient) == 1);
    graphe_set_orientation(graphe_actif, oriented);
    update_graph_info_bar("O(V + E)", TRUE, t(STR_GRAPH_STATUS_READY));
    if (da_graphes) gtk_widget_queue_draw(da_graphes);
}

static void on_sp_start_changed(GObject *o, GParamSpec *p, gpointer d) {
    (void)o; (void)p; (void)d;
    if (suppress_ui_signals || !graphe_actif) return;
    if (graphe_actif->est_oriente) {
        update_graph_info_bar(NULL, TRUE, NULL);
    }
}

static void on_add_vertex_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!graphe_actif || !entry_vertex_val) return;

    const char *txt = gtk_editable_get_text(GTK_EDITABLE(entry_vertex_val));

    double angle = ((double)graphe_actif->nb_sommets) * 1.1;
    double rx = 0.50 + 0.30 * cos(angle);
    double ry = 0.50 + 0.28 * sin(angle);

    int rc = graphe_ajouter_sommet(graphe_actif, txt, rx, ry);
    if (rc >= 0) {
        clear_sp_state();
        gtk_editable_set_text(GTK_EDITABLE(entry_vertex_val), "");
        sync_vertex_dropdowns();
        update_graph_info_bar("O(1)", TRUE, t(STR_GRAPH_STATUS_READY));
        if (da_graphes) gtk_widget_queue_draw(da_graphes);
    } else if (rc == -1) {
        update_graph_info_bar("O(1)", FALSE, t(STR_GRAPH_ERR_FULL));
    } else if (rc == -3) {
        update_graph_info_bar("O(1)", FALSE, t(STR_GRAPH_ERR_DUP_VERTEX));
    } else {
        update_graph_info_bar("O(1)", FALSE, err_msg_for_graph_dtype(graphe_actif->dtype));
    }
}

static void on_del_vertex_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!graphe_actif || graphe_actif->nb_sommets == 0 || !dd_del_vertex) return;

    clear_sp_state();
    guint sel = gtk_drop_down_get_selected(dd_del_vertex);
    if (sel < graphe_actif->nb_sommets) {
        graphe_supprimer_sommet(graphe_actif, (int)sel);
        sync_vertex_dropdowns();
        update_graph_info_bar("O(V)", TRUE,
                              graphe_actif->nb_sommets == 0 ? t(STR_GRAPH_EMPTY) : t(STR_GRAPH_STATUS_READY));
        if (da_graphes) gtk_widget_queue_draw(da_graphes);
    }
}

static void on_add_edge_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!graphe_actif || graphe_actif->nb_sommets < 2) return;

    double w = 1.0;
    if (entry_edge_weight) {
        const char *w_txt = gtk_editable_get_text(GTK_EDITABLE(entry_edge_weight));
        if (!graphe_parser_poids(w_txt, &w)) {
            update_graph_info_bar("O(1)", FALSE, t(STR_GRAPH_ERR_WEIGHT));
            return;
        }
    }

    int u = (int)gtk_drop_down_get_selected(dd_edge_src);
    int v = (int)gtk_drop_down_get_selected(dd_edge_dst);
    if (u == v) {
        update_graph_info_bar("O(1)", FALSE, t(STR_GRAPH_ERR_SELF_LOOP));
        return;
    }
    if (graphe_actif->adj[u][v] || (!graphe_actif->est_oriente && graphe_actif->adj[v][u])) {
        update_graph_info_bar("O(1)", FALSE, t(STR_GRAPH_ERR_EDGE_DUP));
        return;
    }

    if (graphe_ajouter_arete(graphe_actif, u, v, w)) {
        clear_sp_state();
        update_graph_info_bar("O(1)", TRUE, t(STR_GRAPH_STATUS_READY));
        if (da_graphes) gtk_widget_queue_draw(da_graphes);
    } else {
        update_graph_info_bar("O(1)", FALSE, t(STR_GRAPH_ERR_EDGE));
    }
}

static void on_del_edge_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!graphe_actif || graphe_actif->nb_sommets < 2) return;

    int u = (int)gtk_drop_down_get_selected(dd_edge_src);
    int v = (int)gtk_drop_down_get_selected(dd_edge_dst);

    if (graphe_supprimer_arete(graphe_actif, u, v)) {
        clear_sp_state();
        update_graph_info_bar("O(1)", TRUE, t(STR_GRAPH_STATUS_READY));
        if (da_graphes) gtk_widget_queue_draw(da_graphes);
    } else {
        update_graph_info_bar("O(1)", FALSE, t(STR_GRAPH_ERR_NO_EDGE));
    }
}

static void on_random_graph_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!graphe_actif) return;

    clear_sp_state();
    graphe_generer_aleatoire(graphe_actif, 7, false);
    sync_vertex_dropdowns();
    update_graph_info_bar("O(V + E)", TRUE, t(STR_GRAPH_STATUS_DRAG_HINT));
    if (da_graphes) gtk_widget_queue_draw(da_graphes);
}

static void on_clear_graph_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!graphe_actif) return;

    clear_sp_state();
    graphe_vider(graphe_actif);
    sync_vertex_dropdowns();
    update_graph_info_bar("O(1)", TRUE, t(STR_GRAPH_EMPTY));
    if (da_graphes) gtk_widget_queue_draw(da_graphes);
}

static void on_demo_neg_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!graphe_actif) return;

    clear_sp_state();
    graphe_preset_demo_negatif(graphe_actif);

    suppress_ui_signals = TRUE;
    if (dd_orient) gtk_drop_down_set_selected(dd_orient, 1);
    suppress_ui_signals = FALSE;

    sync_vertex_dropdowns();
    suppress_ui_signals = TRUE;
    if (dd_sp_start) gtk_drop_down_set_selected(dd_sp_start, 0);
    if (dd_sp_end)   gtk_drop_down_set_selected(dd_sp_end, 4);
    suppress_ui_signals = FALSE;

    update_graph_info_bar("O(V + E)", TRUE, t(STR_GRAPH_STATUS_DEMO_NEG));
    if (da_graphes) gtk_widget_queue_draw(da_graphes);
}

static void on_compute_sp_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (!graphe_actif || graphe_actif->nb_sommets == 0) {
        update_graph_info_bar("O(1)", FALSE, t(STR_GRAPH_EMPTY));
        return;
    }

    int start_idx = (int)gtk_drop_down_get_selected(dd_sp_start);
    guint end_sel = gtk_drop_down_get_selected(dd_sp_end);
    int end_idx = (end_sel < graphe_actif->nb_sommets) ? (int)end_sel : -1;

    if (end_idx >= 0 && start_idx == end_idx) {
        update_graph_info_bar("O(1)", FALSE, t(STR_GRAPH_ERR_SAME_SRC_DST));
        return;
    }

    clear_sp_state();
    ShortestPathAlgo algo = (gtk_drop_down_get_selected(dd_sp_algo) == 1) ? SP_ALGO_BELLMAN_FORD : SP_ALGO_DIJKSTRA;

    if (algo == SP_ALGO_DIJKSTRA) {
        sp_result = graphe_calculer_dijkstra(graphe_actif, start_idx, end_idx);
    } else {
        sp_result = graphe_calculer_bellman_ford(graphe_actif, start_idx, end_idx);
    }

    if (!sp_result) return;

    if (sp_result->status == SP_STATUS_ERR_NEGATIVE_WEIGHT_DIJKSTRA) {
        update_graph_info_bar("O((V+E) log V)", FALSE, t(STR_GRAPH_ERR_NEG_DIJKSTRA));
        if (da_graphes) gtk_widget_queue_draw(da_graphes);
        return;
    }

    if (sp_result->nb_steps == 0) {
        sp_anim_finished = TRUE;
        for (size_t i = 0; i < graphe_actif->nb_sommets; ++i) {
            live_known[i] = sp_result->reachable[i];
            live_dist[i] = sp_result->distances[i];
        }
        format_final_sp_message();
        if (da_graphes) gtk_widget_queue_draw(da_graphes);
        return;
    }

    live_known[start_idx] = true;
    live_dist[start_idx] = 0.0;
    sp_anim_running = TRUE;
    sp_anim_finished = FALSE;
    sp_anim_step = 0;
    graph_anim_start_us = 0;

    update_graph_info_bar(algo == SP_ALGO_DIJKSTRA ? "O((V+E) log V)" : "O(V · E)", TRUE, t(STR_GRAPH_STATUS_COMPUTING));

    if (da_graphes) {
        graph_tick_id = gtk_widget_add_tick_callback(da_graphes, on_graph_tick, NULL, NULL);
        gtk_widget_queue_draw(da_graphes);
    }
}

static void on_graph_speed_changed(GtkRange *range, gpointer user_data) {
    (void)user_data;
    graph_anim_speed = gtk_range_get_value(range);
    if (lbl_speed_val) {
        char buf[24];
        snprintf(buf, sizeof(buf), "%.1fx", graph_anim_speed);
        gtk_label_set_text(GTK_LABEL(lbl_speed_val), buf);
    }
}

/* ─── Construction de la Vue Graphes (TP4) ─── */

GtkWidget* gui_graphes_creer_vue(void) {
    if (!graphe_actif) {
        graphe_actif = graphe_creer(false, GRAPH_TYPE_CHAR);
        graphe_preset_reseau(graphe_actif);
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

    /* 01 CONFIGURATION & CONSTRUCTION DU GRAPHE */
    GtkWidget *card_cfg = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_add_css_class(card_cfg, "macos-card");

    lbl_sec_config = gui_util_create_section_header(1, t(STR_GRAPH_SEC_CONFIG));
    gtk_box_append(GTK_BOX(card_cfg), lbl_sec_config);

    GtkWidget *row_vt = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    lbl_vtype = gtk_label_new(t(STR_GRAPH_LBL_VTYPE));
    gtk_widget_add_css_class(lbl_vtype, "field-label");
    const char *vt_items[] = { t(STR_TREE_TYPE_INT), t(STR_TREE_TYPE_FLOAT), t(STR_TREE_TYPE_CHAR), t(STR_TREE_TYPE_STRING), NULL };
    dd_vtype = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(vt_items)), NULL));
    gtk_drop_down_set_selected(dd_vtype, 2); /* Char (A..F) par défaut */
    gtk_widget_set_hexpand(GTK_WIDGET(dd_vtype), TRUE);
    g_signal_connect(dd_vtype, "notify::selected", G_CALLBACK(on_vtype_changed), NULL);
    gtk_box_append(GTK_BOX(row_vt), lbl_vtype);
    gtk_box_append(GTK_BOX(row_vt), GTK_WIDGET(dd_vtype));
    gtk_box_append(GTK_BOX(card_cfg), row_vt);

    const char *orient_items[] = { t(STR_GRAPH_TYPE_UNDIRECTED), t(STR_GRAPH_TYPE_DIRECTED), NULL };
    dd_orient = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(orient_items)), NULL));
    g_signal_connect(dd_orient, "notify::selected", G_CALLBACK(on_orient_changed), NULL);
    gtk_box_append(GTK_BOX(card_cfg), GTK_WIDGET(dd_orient));

    /* Gestion des sommets */
    GtkWidget *row_add_v = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    entry_vertex_val = gtk_entry_new();
    gtk_widget_set_hexpand(entry_vertex_val, TRUE);
    update_vertex_entry_config(GRAPH_TYPE_CHAR);
    g_signal_connect(entry_vertex_val, "activate", G_CALLBACK(on_add_vertex_clicked), NULL);

    btn_add_vertex = gtk_button_new_with_label(t(STR_GRAPH_BTN_ADD_VERTEX));
    gtk_widget_add_css_class(btn_add_vertex, "btn-action-primary");
    g_signal_connect(btn_add_vertex, "clicked", G_CALLBACK(on_add_vertex_clicked), NULL);

    gtk_box_append(GTK_BOX(row_add_v), entry_vertex_val);
    gtk_box_append(GTK_BOX(row_add_v), btn_add_vertex);
    gtk_box_append(GTK_BOX(card_cfg), row_add_v);

    GtkWidget *row_del_v = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    const char *empty_v[] = { "—", NULL };
    dd_del_vertex = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(empty_v)), NULL));
    gtk_widget_set_hexpand(GTK_WIDGET(dd_del_vertex), TRUE);

    btn_del_vertex = gtk_button_new_with_label(t(STR_GRAPH_BTN_DEL_VERTEX));
    gtk_widget_add_css_class(btn_del_vertex, "btn-action-delete");
    g_signal_connect(btn_del_vertex, "clicked", G_CALLBACK(on_del_vertex_clicked), NULL);

    gtk_box_append(GTK_BOX(row_del_v), GTK_WIDGET(dd_del_vertex));
    gtk_box_append(GTK_BOX(row_del_v), btn_del_vertex);
    gtk_box_append(GTK_BOX(card_cfg), row_del_v);

    /* Gestion des arêtes pondérées (+ et -) */
    GtkWidget *row_src_dst = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    lbl_edge_src = gtk_label_new(t(STR_GRAPH_LBL_SRC));
    gtk_widget_add_css_class(lbl_edge_src, "field-label");
    dd_edge_src = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(empty_v)), NULL));
    gtk_widget_set_hexpand(GTK_WIDGET(dd_edge_src), TRUE);

    lbl_edge_dst = gtk_label_new(t(STR_GRAPH_LBL_DST));
    gtk_widget_add_css_class(lbl_edge_dst, "field-label");
    dd_edge_dst = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(empty_v)), NULL));
    gtk_widget_set_hexpand(GTK_WIDGET(dd_edge_dst), TRUE);

    gtk_box_append(GTK_BOX(row_src_dst), lbl_edge_src);
    gtk_box_append(GTK_BOX(row_src_dst), GTK_WIDGET(dd_edge_src));
    gtk_box_append(GTK_BOX(row_src_dst), lbl_edge_dst);
    gtk_box_append(GTK_BOX(row_src_dst), GTK_WIDGET(dd_edge_dst));
    gtk_box_append(GTK_BOX(card_cfg), row_src_dst);

    GtkWidget *row_w = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    lbl_edge_weight = gtk_label_new(t(STR_GRAPH_LBL_WEIGHT));
    gtk_widget_add_css_class(lbl_edge_weight, "field-label");
    entry_edge_weight = gtk_entry_new();
    gtk_editable_set_text(GTK_EDITABLE(entry_edge_weight), "4");
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_edge_weight), "ex: 4.5 / -2");
    gtk_widget_set_hexpand(entry_edge_weight, TRUE);
    gtk_box_append(GTK_BOX(row_w), lbl_edge_weight);
    gtk_box_append(GTK_BOX(row_w), entry_edge_weight);
    gtk_box_append(GTK_BOX(card_cfg), row_w);

    GtkWidget *row_e_btns = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_set_homogeneous(GTK_BOX(row_e_btns), TRUE);
    btn_add_edge = gtk_button_new_with_label(t(STR_GRAPH_BTN_ADD_EDGE));
    gtk_widget_add_css_class(btn_add_edge, "btn-action-primary");
    g_signal_connect(btn_add_edge, "clicked", G_CALLBACK(on_add_edge_clicked), NULL);

    btn_del_edge = gtk_button_new_with_label(t(STR_GRAPH_BTN_DEL_EDGE));
    gtk_widget_add_css_class(btn_del_edge, "btn-action");
    g_signal_connect(btn_del_edge, "clicked", G_CALLBACK(on_del_edge_clicked), NULL);

    gtk_box_append(GTK_BOX(row_e_btns), btn_add_edge);
    gtk_box_append(GTK_BOX(row_e_btns), btn_del_edge);
    gtk_box_append(GTK_BOX(card_cfg), row_e_btns);

    /* Boutons rapides : Aléatoire & Vider */
    GtkWidget *row_quick = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_set_homogeneous(GTK_BOX(row_quick), TRUE);
    btn_random_graph = gtk_button_new_with_label(t(STR_GRAPH_BTN_RANDOM));
    gtk_widget_add_css_class(btn_random_graph, "btn-action");
    g_signal_connect(btn_random_graph, "clicked", G_CALLBACK(on_random_graph_clicked), NULL);

    btn_clear_graph = gtk_button_new_with_label(t(STR_GRAPH_BTN_CLEAR));
    gtk_widget_add_css_class(btn_clear_graph, "btn-action-delete");
    g_signal_connect(btn_clear_graph, "clicked", G_CALLBACK(on_clear_graph_clicked), NULL);

    gtk_box_append(GTK_BOX(row_quick), btn_random_graph);
    gtk_box_append(GTK_BOX(row_quick), btn_clear_graph);
    gtk_box_append(GTK_BOX(card_cfg), row_quick);

    btn_demo_neg = gtk_button_new_with_label(t(STR_GRAPH_BTN_DEMO_NEG));
    gtk_widget_add_css_class(btn_demo_neg, "btn-action");
    g_signal_connect(btn_demo_neg, "clicked", G_CALLBACK(on_demo_neg_clicked), NULL);
    gtk_box_append(GTK_BOX(card_cfg), btn_demo_neg);

    gtk_box_append(GTK_BOX(left_box), card_cfg);

    /* 02 CHEMIN MINIMUM (PLUS COURT CHEMIN) */
    GtkWidget *card_sp = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_widget_add_css_class(card_sp, "macos-card");

    lbl_sec_shortest = gui_util_create_section_header(2, t(STR_GRAPH_SEC_SHORTEST));
    gtk_box_append(GTK_BOX(card_sp), lbl_sec_shortest);

    GtkWidget *row_sp1 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    lbl_sp_start = gtk_label_new(t(STR_GRAPH_LBL_START));
    gtk_widget_add_css_class(lbl_sp_start, "field-label");
    dd_sp_start = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(empty_v)), NULL));
    gtk_widget_set_hexpand(GTK_WIDGET(dd_sp_start), TRUE);
    g_signal_connect(dd_sp_start, "notify::selected", G_CALLBACK(on_sp_start_changed), NULL);
    gtk_box_append(GTK_BOX(row_sp1), lbl_sp_start);
    gtk_box_append(GTK_BOX(row_sp1), GTK_WIDGET(dd_sp_start));
    gtk_box_append(GTK_BOX(card_sp), row_sp1);

    GtkWidget *row_sp2 = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    lbl_sp_end = gtk_label_new(t(STR_GRAPH_LBL_END));
    gtk_widget_add_css_class(lbl_sp_end, "field-label");
    dd_sp_end = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(empty_v)), NULL));
    gtk_widget_set_hexpand(GTK_WIDGET(dd_sp_end), TRUE);
    gtk_box_append(GTK_BOX(row_sp2), lbl_sp_end);
    gtk_box_append(GTK_BOX(row_sp2), GTK_WIDGET(dd_sp_end));
    gtk_box_append(GTK_BOX(card_sp), row_sp2);

    const char *sp_algos[] = { t(STR_GRAPH_ALGO_DIJKSTRA), t(STR_GRAPH_ALGO_BELLMAN), NULL };
    dd_sp_algo = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(sp_algos)), NULL));
    gtk_box_append(GTK_BOX(card_sp), GTK_WIDGET(dd_sp_algo));

    btn_compute_sp = gtk_button_new_with_label(t(STR_GRAPH_BTN_COMPUTE));
    gtk_widget_add_css_class(btn_compute_sp, "btn-lancer");
    g_signal_connect(btn_compute_sp, "clicked", G_CALLBACK(on_compute_sp_clicked), NULL);
    gtk_box_append(GTK_BOX(card_sp), btn_compute_sp);

    gtk_box_append(GTK_BOX(left_box), card_sp);

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled_left), left_box);
    gtk_box_append(GTK_BOX(main_hbox), scrolled_left);

    /* ═══ ZONE DROITE : VISUALISATION CAIRO INTERACTIVE (~75%) ═══ */
    GtkWidget *right_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_hexpand(right_box, TRUE);
    gtk_widget_set_vexpand(right_box, TRUE);

    da_graphes = gtk_drawing_area_new();
    gtk_widget_set_hexpand(da_graphes, TRUE);
    gtk_widget_set_vexpand(da_graphes, TRUE);
    gtk_widget_set_cursor_from_name(da_graphes, "grab");
    gtk_drawing_area_set_draw_func(GTK_DRAWING_AREA(da_graphes), on_draw_graphes, NULL, NULL);

    /* Interaction souris : cliquer-glisser les sommets */
    GtkGesture *drag = gtk_gesture_drag_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(drag), GDK_BUTTON_PRIMARY);
    g_signal_connect(drag, "drag-begin", G_CALLBACK(on_canvas_drag_begin), NULL);
    g_signal_connect(drag, "drag-update", G_CALLBACK(on_canvas_drag_update), NULL);
    g_signal_connect(drag, "drag-end", G_CALLBACK(on_canvas_drag_end), NULL);
    gtk_widget_add_controller(da_graphes, GTK_EVENT_CONTROLLER(drag));

    gtk_box_append(GTK_BOX(right_box), da_graphes);

    /* Barre d'état inférieure + Popover Détails + Curseur de vitesse */
    GtkWidget *info_bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_add_css_class(info_bar, "listes-info-bar");
    gtk_widget_set_margin_start(info_bar, 14);
    gtk_widget_set_margin_end(info_bar, 14);
    gtk_widget_set_margin_top(info_bar, 6);
    gtk_widget_set_margin_bottom(info_bar, 8);

    lbl_stat_v = gtk_label_new("Sommets : 6");
    gtk_widget_add_css_class(lbl_stat_v, "badge-stat-n");

    lbl_stat_e = gtk_label_new("Arêtes : 8");
    gtk_widget_add_css_class(lbl_stat_e, "badge-stat-n");

    lbl_stat_conn = gtk_label_new("✔ Connexe");
    gtk_widget_add_css_class(lbl_stat_conn, "badge-stat-n");

    lbl_stat_comp = gtk_label_new("O(V + E)");
    gtk_widget_add_css_class(lbl_stat_comp, "badge-complexity");
    gtk_widget_add_css_class(lbl_stat_comp, "badge-o1");

    lbl_stat_msg = gtk_label_new(t(STR_GRAPH_STATUS_DRAG_HINT));
    gtk_widget_add_css_class(lbl_stat_msg, "badge-stat-msg");
    gtk_widget_set_hexpand(lbl_stat_msg, TRUE);
    gtk_widget_set_halign(lbl_stat_msg, GTK_ALIGN_START);
    gtk_label_set_wrap(GTK_LABEL(lbl_stat_msg), TRUE);

    btn_details_popover = gtk_menu_button_new();
    gtk_menu_button_set_label(GTK_MENU_BUTTON(btn_details_popover), t(STR_GRAPH_BTN_DETAILS));
    gtk_widget_add_css_class(btn_details_popover, "btn-action");
    GtkWidget *popover = gtk_popover_new();
    lbl_details_popover = gtk_label_new(t(STR_GRAPH_DETAILS_EMPTY));
    gtk_label_set_selectable(GTK_LABEL(lbl_details_popover), TRUE);
    gtk_widget_set_margin_start(lbl_details_popover, 10);
    gtk_widget_set_margin_end(lbl_details_popover, 10);
    gtk_widget_set_margin_top(lbl_details_popover, 8);
    gtk_widget_set_margin_bottom(lbl_details_popover, 8);
    gtk_popover_set_child(GTK_POPOVER(popover), lbl_details_popover);
    gtk_menu_button_set_popover(GTK_MENU_BUTTON(btn_details_popover), popover);

    GtkWidget *speed_sep = gtk_separator_new(GTK_ORIENTATION_VERTICAL);

    lbl_speed_title = gtk_label_new(t(STR_LIST_SPEED_LBL));
    gtk_widget_add_css_class(lbl_speed_title, "field-label");
    gtk_widget_set_margin_top(lbl_speed_title, 0);
    gtk_widget_set_margin_bottom(lbl_speed_title, 0);

    GtkWidget *scale = gtk_scale_new_with_range(GTK_ORIENTATION_HORIZONTAL, 0.5, 2.5, 0.1);
    gtk_range_set_value(GTK_RANGE(scale), 1.0);
    gtk_widget_set_size_request(scale, 105, -1);
    g_signal_connect(scale, "value-changed", G_CALLBACK(on_graph_speed_changed), NULL);

    lbl_speed_val = gtk_label_new("1.0x");
    gtk_widget_add_css_class(lbl_speed_val, "field-label");
    gtk_widget_set_margin_top(lbl_speed_val, 0);
    gtk_widget_set_margin_bottom(lbl_speed_val, 0);
    gtk_widget_set_size_request(lbl_speed_val, 34, -1);

    gtk_box_append(GTK_BOX(info_bar), lbl_stat_v);
    gtk_box_append(GTK_BOX(info_bar), lbl_stat_e);
    gtk_box_append(GTK_BOX(info_bar), lbl_stat_conn);
    gtk_box_append(GTK_BOX(info_bar), lbl_stat_comp);
    gtk_box_append(GTK_BOX(info_bar), lbl_stat_msg);
    gtk_box_append(GTK_BOX(info_bar), btn_details_popover);
    gtk_box_append(GTK_BOX(info_bar), speed_sep);
    gtk_box_append(GTK_BOX(info_bar), lbl_speed_title);
    gtk_box_append(GTK_BOX(info_bar), scale);
    gtk_box_append(GTK_BOX(info_bar), lbl_speed_val);
    gtk_box_append(GTK_BOX(right_box), info_bar);

    gtk_box_append(GTK_BOX(main_hbox), right_box);

    sync_vertex_dropdowns();
    update_graph_info_bar("O(V + E)", TRUE, t(STR_GRAPH_STATUS_DRAG_HINT));
    return main_hbox;
}

/* ─── Internationalisation & Thème ─── */

void gui_graphes_actualiser_langue(void) {
    suppress_ui_signals = TRUE;

    if (lbl_sec_config)   gui_util_update_section_header(lbl_sec_config, 1, t(STR_GRAPH_SEC_CONFIG));
    if (lbl_vtype)        gtk_label_set_text(GTK_LABEL(lbl_vtype), t(STR_GRAPH_LBL_VTYPE));
    if (btn_add_vertex)   gtk_button_set_label(GTK_BUTTON(btn_add_vertex), t(STR_GRAPH_BTN_ADD_VERTEX));
    if (btn_del_vertex)   gtk_button_set_label(GTK_BUTTON(btn_del_vertex), t(STR_GRAPH_BTN_DEL_VERTEX));
    if (lbl_edge_src)     gtk_label_set_text(GTK_LABEL(lbl_edge_src), t(STR_GRAPH_LBL_SRC));
    if (lbl_edge_dst)     gtk_label_set_text(GTK_LABEL(lbl_edge_dst), t(STR_GRAPH_LBL_DST));
    if (lbl_edge_weight)  gtk_label_set_text(GTK_LABEL(lbl_edge_weight), t(STR_GRAPH_LBL_WEIGHT));
    if (btn_add_edge)     gtk_button_set_label(GTK_BUTTON(btn_add_edge), t(STR_GRAPH_BTN_ADD_EDGE));
    if (btn_del_edge)     gtk_button_set_label(GTK_BUTTON(btn_del_edge), t(STR_GRAPH_BTN_DEL_EDGE));
    if (btn_random_graph) gtk_button_set_label(GTK_BUTTON(btn_random_graph), t(STR_GRAPH_BTN_RANDOM));
    if (btn_clear_graph)  gtk_button_set_label(GTK_BUTTON(btn_clear_graph), t(STR_GRAPH_BTN_CLEAR));
    if (btn_demo_neg)     gtk_button_set_label(GTK_BUTTON(btn_demo_neg), t(STR_GRAPH_BTN_DEMO_NEG));

    if (lbl_sec_shortest) gui_util_update_section_header(lbl_sec_shortest, 2, t(STR_GRAPH_SEC_SHORTEST));
    if (lbl_sp_start)     gtk_label_set_text(GTK_LABEL(lbl_sp_start), t(STR_GRAPH_LBL_START));
    if (lbl_sp_end)       gtk_label_set_text(GTK_LABEL(lbl_sp_end), t(STR_GRAPH_LBL_END));
    if (btn_compute_sp)   gtk_button_set_label(GTK_BUTTON(btn_compute_sp), t(STR_GRAPH_BTN_COMPUTE));
    if (btn_details_popover) gtk_menu_button_set_label(GTK_MENU_BUTTON(btn_details_popover), t(STR_GRAPH_BTN_DETAILS));
    if (lbl_speed_title)  gtk_label_set_text(GTK_LABEL(lbl_speed_title), t(STR_LIST_SPEED_LBL));
    if (graphe_actif)     update_vertex_entry_config(graphe_actif->dtype);

    if (dd_vtype) {
        guint sel = gtk_drop_down_get_selected(dd_vtype);
        const char *vt_opts[] = { t(STR_TREE_TYPE_INT), t(STR_TREE_TYPE_FLOAT), t(STR_TREE_TYPE_CHAR), t(STR_TREE_TYPE_STRING), NULL };
        gtk_drop_down_set_model(dd_vtype, G_LIST_MODEL(gtk_string_list_new(vt_opts)));
        gtk_drop_down_set_selected(dd_vtype, sel);
    }
    if (dd_orient) {
        guint sel = gtk_drop_down_get_selected(dd_orient);
        const char *o_opts[] = { t(STR_GRAPH_TYPE_UNDIRECTED), t(STR_GRAPH_TYPE_DIRECTED), NULL };
        gtk_drop_down_set_model(dd_orient, G_LIST_MODEL(gtk_string_list_new(o_opts)));
        gtk_drop_down_set_selected(dd_orient, sel);
    }
    if (dd_sp_algo) {
        guint sel = gtk_drop_down_get_selected(dd_sp_algo);
        const char *a_opts[] = { t(STR_GRAPH_ALGO_DIJKSTRA), t(STR_GRAPH_ALGO_BELLMAN), NULL };
        gtk_drop_down_set_model(dd_sp_algo, G_LIST_MODEL(gtk_string_list_new(a_opts)));
        gtk_drop_down_set_selected(dd_sp_algo, sel);
    }

    suppress_ui_signals = FALSE;

    sync_vertex_dropdowns();
    if (sp_anim_finished && sp_result) {
        format_final_sp_message();
    } else {
        update_graph_info_bar(NULL, TRUE, NULL);
    }
    if (da_graphes) gtk_widget_queue_draw(da_graphes);
}

void gui_graphes_actualiser_theme(void) {
    if (da_graphes) gtk_widget_queue_draw(da_graphes);
}

void gui_graphes_cleanup(void) {
    clear_sp_state();
    if (graphe_actif) {
        graphe_liberer(graphe_actif);
        graphe_actif = NULL;
    }
}
