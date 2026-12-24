#include "gui_execution.h"
#include "donnees.h"
#include "tris.h"
#include "gui_comparaison.h"
#include "gui_visualisation.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Structure des pointeurs de tris */
typedef void (*SortRoutine)(void *base, size_t n, size_t elem_size, CompareFunc cmp);

static const struct {
    AlgoType type;
    const char *nom;
    SortRoutine routine;
} ALGO_INFOS[6] = {
    { ALGO_SELECTION, "Tri par Sélection", tri_selection },
    { ALGO_INSERTION, "Tri par Insertion", tri_insertion },
    { ALGO_BULLES,    "Tri à Bulles",     tri_bulles },
    { ALGO_FUSION,    "Tri Fusion",       tri_fusion },
    { ALGO_SHELL,     "Tri Shell",        tri_shell },
    { ALGO_RAPIDE,    "Tri Rapide",       tri_rapide }
};

/* Widgets d'interface */
static GtkWidget *chk_algos[6];
static GtkWidget *spin_rep = NULL;
static GtkWidget *btn_lancer = NULL;
static GtkWidget *progress_bar = NULL;
static GtkWidget *lbl_progress_status = NULL;
static GtkWidget *box_resultats_lignes = NULL;
static GtkWidget *lbl_tableau_info = NULL;

/* Données passées au thread ouvrier */
typedef struct {
    int selected_algos[6];
    int repetitions;
    TableauMaitre tab_info;
} WorkerData;

/* Données pour mise à jour UI via g_idle_add */
typedef struct {
    double progress;
    char text[128];
} ProgressUpdateData;

typedef struct {
    char algo_nom[32];
    double temps_sec;
    int est_trie;
} ResultUpdateData;

static gboolean idle_update_progress(gpointer user_data) {
    ProgressUpdateData *p = (ProgressUpdateData *)user_data;
    if (progress_bar && lbl_progress_status && p) {
        gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(progress_bar), p->progress);
        gtk_label_set_text(GTK_LABEL(lbl_progress_status), p->text);
    }
    g_free(p);
    return G_SOURCE_REMOVE;
}

static gboolean idle_add_result_row(gpointer user_data) {
    ResultUpdateData *r = (ResultUpdateData *)user_data;
    if (box_resultats_lignes && r) {
        GtkWidget *row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
        gtk_widget_add_css_class(row, "result-row");

        /* Nom de l'algo */
        GtkWidget *lbl_nom = gtk_label_new(r->algo_nom);
        gtk_widget_set_halign(lbl_nom, GTK_ALIGN_START);
        gtk_widget_set_hexpand(lbl_nom, TRUE);
        gtk_widget_add_css_class(lbl_nom, "result-algo-name");

        /* Temps mesuré */
        char temps_str[64];
        if (r->temps_sec < 0.001) {
            snprintf(temps_str, sizeof(temps_str), "%.4f ms (%.6f s)", r->temps_sec * 1000.0, r->temps_sec);
        } else {
            snprintf(temps_str, sizeof(temps_str), "%.6f s", r->temps_sec);
        }
        GtkWidget *lbl_temps = gtk_label_new(temps_str);
        gtk_widget_add_css_class(lbl_temps, "result-algo-time");

        /* Badge de validation du tri */
        GtkWidget *lbl_badge = gtk_label_new(r->est_trie ? "✓ Tri vérifié" : "✗ Non trié");
        gtk_widget_add_css_class(lbl_badge, r->est_trie ? "badge-success" : "badge-error");

        gtk_box_append(GTK_BOX(row), lbl_nom);
        gtk_box_append(GTK_BOX(row), lbl_temps);
        gtk_box_append(GTK_BOX(row), lbl_badge);

        gtk_box_append(GTK_BOX(box_resultats_lignes), row);
    }
    g_free(r);
    return G_SOURCE_REMOVE;
}

static gboolean idle_finish_sorting(gpointer user_data) {
    (void)user_data;
    if (btn_lancer) {
        gtk_widget_set_sensitive(btn_lancer, TRUE);
    }
    if (progress_bar) {
        gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(progress_bar), 1.0);
    }
    if (lbl_progress_status) {
        gtk_label_set_text(GTK_LABEL(lbl_progress_status), "✓ Tous les tris sélectionnés sont terminés avec succès !");
    }

    /* Rafraîchissement des vues de comparaison et de visualisation */
    gui_comparaison_rafraichir();
    gui_visualisation_rafraichir();

    return G_SOURCE_REMOVE;
}

/* Thread d'exécution en arrière-plan */
static gpointer thread_execution_tris(gpointer user_data) {
    WorkerData *wd = (WorkerData *)user_data;
    const TableauMaitre *tab = &wd->tab_info;
    CompareFunc cmp = cmp_func_for_type(tab->type);

    int total_runs = 0;
    for (int i = 0; i < 6; ++i) {
        if (wd->selected_algos[i]) total_runs++;
    }

    if (total_runs == 0) {
        g_idle_add(idle_finish_sorting, NULL);
        g_free(wd);
        return NULL;
    }

    int current_algo_idx = 0;

    for (int i = 0; i < 6; ++i) {
        if (!wd->selected_algos[i]) continue;

        /* Notification de début */
        ProgressUpdateData *p = g_new0(ProgressUpdateData, 1);
        p->progress = (double)current_algo_idx / (double)total_runs;
        snprintf(p->text, sizeof(p->text), "Exécution : %s (%d répétitions en cours)...",
                 ALGO_INFOS[i].nom, wd->repetitions);
        g_idle_add(idle_update_progress, p);

        double somme_temps = 0.0;
        int tri_valide = 1;

        for (int rep = 0; rep < wd->repetitions; ++rep) {
            void *copie = donnees_copier_tableau(tab);
            if (!copie) continue;

            /* Mesure chronométrée haute précision sans pollution d'affichage */
            gint64 t_debut = g_get_monotonic_time();
            ALGO_INFOS[i].routine(copie, tab->n, tab->elem_size, cmp);
            gint64 t_fin = g_get_monotonic_time();

            double duree = (double)(t_fin - t_debut) / 1000000.0;
            somme_temps += duree;

            /* Vérification de conformité sur le tableau trié */
            if (rep == 0) {
                tri_valide = is_sorted(copie, tab->n, tab->elem_size, cmp);
            }

            free(copie);
        }

        double temps_moyen = (wd->repetitions > 0) ? (somme_temps / wd->repetitions) : 0.0;

        /* Enregistrement dans les résultats globaux */
        ResultatMesure res;
        res.algo = ALGO_INFOS[i].type;
        strncpy(res.algo_nom, ALGO_INFOS[i].nom, sizeof(res.algo_nom) - 1);
        res.algo_nom[sizeof(res.algo_nom) - 1] = '\0';
        res.type = tab->type;
        res.n = tab->n;
        res.ordre = tab->ordre;
        res.temps_sec = temps_moyen;
        res.est_trie = tri_valide;
        res.repetitions = wd->repetitions;
        donnees_ajouter_resultat(res);

        /* Ajout visuel du résultat */
        ResultUpdateData *r = g_new0(ResultUpdateData, 1);
        strncpy(r->algo_nom, ALGO_INFOS[i].nom, sizeof(r->algo_nom) - 1);
        r->temps_sec = temps_moyen;
        r->est_trie = tri_valide;
        g_idle_add(idle_add_result_row, r);

        current_algo_idx++;
    }

    g_idle_add(idle_finish_sorting, NULL);
    g_free(wd);
    return NULL;
}

static void on_btn_lancer_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn; (void)user_data;
    const TableauMaitre *tab = donnees_get_tableau_maitre();
    if (!tab || tab->n == 0 || !tab->data) {
        gtk_label_set_text(GTK_LABEL(lbl_progress_status),
                           "❌ Veuillez d'abord générer un tableau dans la section 'Gestion des Tableaux' !");
        return;
    }

    WorkerData *wd = g_new0(WorkerData, 1);
    wd->tab_info = *tab;
    wd->repetitions = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(spin_rep));

    int au_moins_un = 0;
    for (int i = 0; i < 6; ++i) {
        wd->selected_algos[i] = gtk_check_button_get_active(GTK_CHECK_BUTTON(chk_algos[i]));
        if (wd->selected_algos[i]) au_moins_un = 1;
    }

    if (!au_moins_un) {
        gtk_label_set_text(GTK_LABEL(lbl_progress_status),
                           "⚠️ Veuillez cocher au moins un algorithme de tri à exécuter.");
        g_free(wd);
        return;
    }

    /* Nettoyer les lignes précédentes */
    GtkWidget *child = gtk_widget_get_first_child(box_resultats_lignes);
    while (child != NULL) {
        GtkWidget *next = gtk_widget_get_next_sibling(child);
        gtk_box_remove(GTK_BOX(box_resultats_lignes), child);
        child = next;
    }

    gtk_widget_set_sensitive(btn_lancer, FALSE);
    gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(progress_bar), 0.0);
    gtk_label_set_text(GTK_LABEL(lbl_progress_status), "Démarrage des calculs en arrière-plan...");

    /* Lancement du thread sans bloquer l'IHM */
    g_thread_new("tri-worker", thread_execution_tris, wd);
}

static void on_btn_tout_cocher_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    for (int i = 0; i < 6; ++i) {
        gtk_check_button_set_active(GTK_CHECK_BUTTON(chk_algos[i]), TRUE);
    }
}

static void on_btn_tout_decocher_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    for (int i = 0; i < 6; ++i) {
        gtk_check_button_set_active(GTK_CHECK_BUTTON(chk_algos[i]), FALSE);
    }
}

void gui_execution_rafraichir(void) {
    if (!lbl_tableau_info) return;
    const TableauMaitre *tab = donnees_get_tableau_maitre();
    if (tab && tab->n > 0 && tab->data) {
        char buf[256];
        snprintf(buf, sizeof(buf), "📊 Tableau actif : %zu éléments  |  Type : %s  |  Configuration : %s",
                 tab->n, type_to_string(tab->type), ordre_to_string(tab->ordre));
        gtk_label_set_text(GTK_LABEL(lbl_tableau_info), buf);
    } else {
        gtk_label_set_text(GTK_LABEL(lbl_tableau_info), "⚠️ Aucun tableau maître en mémoire. Allez dans 'Gestion' pour en créer un.");
    }
}

GtkWidget* gui_execution_creer_vue(void) {
    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 20);
    gtk_widget_set_margin_start(vbox, 32);
    gtk_widget_set_margin_end(vbox, 32);
    gtk_widget_set_margin_top(vbox, 24);
    gtk_widget_set_margin_bottom(vbox, 32);

    /* En-tête */
    GtkWidget *lbl_sec = gtk_label_new("Exécution Asynchrone des Tris & Mesures");
    gtk_widget_add_css_class(lbl_sec, "section-title");
    gtk_widget_set_halign(lbl_sec, GTK_ALIGN_START);

    lbl_tableau_info = gtk_label_new("");
    gtk_widget_add_css_class(lbl_tableau_info, "info-subtext");
    gtk_widget_set_halign(lbl_tableau_info, GTK_ALIGN_START);

    gtk_box_append(GTK_BOX(vbox), lbl_sec);
    gtk_box_append(GTK_BOX(vbox), lbl_tableau_info);

    /* Carte de sélection des algorithmes */
    GtkWidget *card_sel = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_add_css_class(card_sel, "content-card");

    GtkWidget *c_title = gtk_label_new("🎯 Sélection des Algorithmes à Comparer");
    gtk_widget_add_css_class(c_title, "card-header-title");
    gtk_widget_set_halign(c_title, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(card_sel), c_title);

    GtkWidget *grid_chk = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid_chk), 12);
    gtk_grid_set_column_spacing(GTK_GRID(grid_chk), 32);

    for (int i = 0; i < 6; ++i) {
        chk_algos[i] = gtk_check_button_new_with_label(ALGO_INFOS[i].nom);
        gtk_check_button_set_active(GTK_CHECK_BUTTON(chk_algos[i]), TRUE);
        gtk_grid_attach(GTK_GRID(grid_chk), chk_algos[i], i % 2, i / 2, 1, 1);
    }
    gtk_box_append(GTK_BOX(card_sel), grid_chk);

    /* Boutons Tout cocher / décocher */
    GtkWidget *box_chk_btns = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *btn_all = gtk_button_new_with_label("Tout cocher");
    gtk_widget_add_css_class(btn_all, "btn-secondary");
    g_signal_connect(btn_all, "clicked", G_CALLBACK(on_btn_tout_cocher_clicked), NULL);

    GtkWidget *btn_none = gtk_button_new_with_label("Tout décocher");
    gtk_widget_add_css_class(btn_none, "btn-secondary");
    g_signal_connect(btn_none, "clicked", G_CALLBACK(on_btn_tout_decocher_clicked), NULL);

    gtk_box_append(GTK_BOX(box_chk_btns), btn_all);
    gtk_box_append(GTK_BOX(box_chk_btns), btn_none);
    gtk_box_append(GTK_BOX(card_sel), box_chk_btns);

    /* Contrôles de répétition et bouton Lancer */
    GtkWidget *box_launch = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_widget_set_margin_top(box_launch, 8);

    GtkWidget *lbl_rep = gtk_label_new("Nombre de répétitions (moyenne) :");
    spin_rep = gtk_spin_button_new_with_range(1, 10, 1);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin_rep), 3);

    btn_lancer = gtk_button_new_with_label("🚀 Lancer l'exécution des tris");
    gtk_widget_add_css_class(btn_lancer, "btn-primary");
    gtk_widget_set_size_request(btn_lancer, 240, 42);
    g_signal_connect(btn_lancer, "clicked", G_CALLBACK(on_btn_lancer_clicked), NULL);

    gtk_box_append(GTK_BOX(box_launch), lbl_rep);
    gtk_box_append(GTK_BOX(box_launch), spin_rep);
    gtk_box_append(GTK_BOX(box_launch), btn_lancer);
    gtk_box_append(GTK_BOX(card_sel), box_launch);

    gtk_box_append(GTK_BOX(vbox), card_sel);

    /* Carte de Progression */
    GtkWidget *card_prog = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_add_css_class(card_prog, "content-card");

    GtkWidget *c_prog_title = gtk_label_new("⏳ Suivi de l'Exécution (Multi-Thread GThread)");
    gtk_widget_add_css_class(c_prog_title, "card-header-title");
    gtk_widget_set_halign(c_prog_title, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(card_prog), c_prog_title);

    progress_bar = gtk_progress_bar_new();
    gtk_progress_bar_set_show_text(GTK_PROGRESS_BAR(progress_bar), TRUE);
    gtk_box_append(GTK_BOX(card_prog), progress_bar);

    lbl_progress_status = gtk_label_new("En attente de lancement...");
    gtk_widget_add_css_class(lbl_progress_status, "status-label");
    gtk_widget_set_halign(lbl_progress_status, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(card_prog), lbl_progress_status);

    gtk_box_append(GTK_BOX(vbox), card_prog);

    /* Carte des Résultats de la session courante */
    GtkWidget *card_res = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_add_css_class(card_res, "content-card");

    GtkWidget *c_res_title = gtk_label_new("⏱️ Mesures Chronométrées & Vérification de Conformité");
    gtk_widget_add_css_class(c_res_title, "card-header-title");
    gtk_widget_set_halign(c_res_title, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(card_res), c_res_title);

    box_resultats_lignes = gtk_box_new(GTK_ORIENTATION_VERTICAL, 8);
    gtk_box_append(GTK_BOX(card_res), box_resultats_lignes);

    gtk_box_append(GTK_BOX(vbox), card_res);

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), vbox);

    gui_execution_rafraichir();

    return scrolled;
}
