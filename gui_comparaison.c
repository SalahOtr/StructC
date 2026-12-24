#include "gui_comparaison.h"
#include "donnees.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static GtkWidget *grid_table = NULL;
static GtkWidget *lbl_kpi_total = NULL;
static GtkWidget *lbl_kpi_fastest = NULL;
static GtkWidget *lbl_kpi_speedup = NULL;
static GtkWidget *lbl_export_status = NULL;

static void reconstruire_tableau(void) {
    if (!grid_table) return;

    /* Nettoyer le contenu existant */
    GtkWidget *child = gtk_widget_get_first_child(grid_table);
    while (child != NULL) {
        GtkWidget *next = gtk_widget_get_next_sibling(child);
        gtk_grid_remove(GTK_GRID(grid_table), child);
        child = next;
    }

    /* En-têtes de colonnes */
    const char *headers[] = {
        "Algorithme", "Type", "Taille (n)", "Configuration", "Répétitions", "Temps moyen (s)", "Statut"
    };
    for (int col = 0; col < 7; ++col) {
        GtkWidget *h = gtk_label_new(headers[col]);
        gtk_widget_add_css_class(h, "table-header-cell");
        gtk_widget_set_halign(h, (col == 0 || col == 3) ? GTK_ALIGN_START : GTK_ALIGN_CENTER);
        gtk_grid_attach(GTK_GRID(grid_table), h, col, 0, 1, 1);
    }

    size_t nb_res = 0;
    const ResultatMesure *res = donnees_get_resultats(&nb_res);

    if (nb_res == 0) {
        GtkWidget *empty_lbl = gtk_label_new("Aucune mesure enregistrée. Allez dans 'Exécution des Tris' pour lancer des benchmarks.");
        gtk_widget_add_css_class(empty_lbl, "empty-table-msg");
        gtk_grid_attach(GTK_GRID(grid_table), empty_lbl, 0, 1, 7, 1);

        if (lbl_kpi_total) gtk_label_set_text(GTK_LABEL(lbl_kpi_total), "0 tests");
        if (lbl_kpi_fastest) gtk_label_set_text(GTK_LABEL(lbl_kpi_fastest), "-");
        if (lbl_kpi_speedup) gtk_label_set_text(GTK_LABEL(lbl_kpi_speedup), "-");
        return;
    }

    double min_temps = 1e9;
    double max_temps = 0.0;
    char fastest_algo[64] = "-";

    for (size_t i = 0; i < nb_res; ++i) {
        int row = (int)i + 1;
        const ResultatMesure *r = &res[i];

        if (r->temps_sec < min_temps) {
            min_temps = r->temps_sec;
            snprintf(fastest_algo, sizeof(fastest_algo), "%s (n=%zu)", r->algo_nom, r->n);
        }
        if (r->temps_sec > max_temps) {
            max_temps = r->temps_sec;
        }

        /* 0: Algo */
        GtkWidget *c0 = gtk_label_new(r->algo_nom);
        gtk_widget_set_halign(c0, GTK_ALIGN_START);
        gtk_widget_add_css_class(c0, "table-cell-bold");

        /* 1: Type */
        GtkWidget *c1 = gtk_label_new(type_to_string(r->type));
        gtk_widget_add_css_class(c1, "table-cell");

        /* 2: Taille n */
        char buf_n[32];
        snprintf(buf_n, sizeof(buf_n), "%zu", r->n);
        GtkWidget *c2 = gtk_label_new(buf_n);
        gtk_widget_add_css_class(c2, "table-cell");

        /* 3: Ordre */
        GtkWidget *c3 = gtk_label_new(ordre_to_string(r->ordre));
        gtk_widget_set_halign(c3, GTK_ALIGN_START);
        gtk_widget_add_css_class(c3, "table-cell");

        /* 4: Répétitions */
        char buf_rep[16];
        snprintf(buf_rep, sizeof(buf_rep), "%d", r->repetitions);
        GtkWidget *c4 = gtk_label_new(buf_rep);
        gtk_widget_add_css_class(c4, "table-cell");

        /* 5: Temps en secondes */
        char buf_t[64];
        if (r->temps_sec < 0.001) {
            snprintf(buf_t, sizeof(buf_t), "%.6f s (%.3f ms)", r->temps_sec, r->temps_sec * 1000.0);
        } else {
            snprintf(buf_t, sizeof(buf_t), "%.6f s", r->temps_sec);
        }
        GtkWidget *c5 = gtk_label_new(buf_t);
        gtk_widget_add_css_class(c5, "table-cell-time");

        /* 6: Statut */
        GtkWidget *c6 = gtk_label_new(r->est_trie ? "✓ Trié" : "✗ Erreur");
        gtk_widget_add_css_class(c6, r->est_trie ? "badge-success-sm" : "badge-error-sm");

        gtk_grid_attach(GTK_GRID(grid_table), c0, 0, row, 1, 1);
        gtk_grid_attach(GTK_GRID(grid_table), c1, 1, row, 1, 1);
        gtk_grid_attach(GTK_GRID(grid_table), c2, 2, row, 1, 1);
        gtk_grid_attach(GTK_GRID(grid_table), c3, 3, row, 1, 1);
        gtk_grid_attach(GTK_GRID(grid_table), c4, 4, row, 1, 1);
        gtk_grid_attach(GTK_GRID(grid_table), c5, 5, row, 1, 1);
        gtk_grid_attach(GTK_GRID(grid_table), c6, 6, row, 1, 1);
    }

    /* Mise à jour KPI */
    char buf_kpi[64];
    snprintf(buf_kpi, sizeof(buf_kpi), "%zu exécutions", nb_res);
    gtk_label_set_text(GTK_LABEL(lbl_kpi_total), buf_kpi);

    gtk_label_set_text(GTK_LABEL(lbl_kpi_fastest), fastest_algo);

    if (min_temps > 0.0) {
        double ratio = max_temps / min_temps;
        snprintf(buf_kpi, sizeof(buf_kpi), "x %.1f plus rapide", ratio);
        gtk_label_set_text(GTK_LABEL(lbl_kpi_speedup), buf_kpi);
    } else {
        gtk_label_set_text(GTK_LABEL(lbl_kpi_speedup), "-");
    }
}

void gui_comparaison_rafraichir(void) {
    reconstruire_tableau();
}

static void on_btn_export_csv_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn; (void)user_data;
    const char *csv_file = "resultats_tri_benchmarks.csv";
    int ok = sauvegarder_resultats_csv(csv_file);

    if (ok) {
        char msg[256];
        snprintf(msg, sizeof(msg), "✓ Fichier exporté avec succès dans '%s' !", csv_file);
        gtk_widget_remove_css_class(lbl_export_status, "msg-error");
        gtk_widget_add_css_class(lbl_export_status, "msg-success");
        gtk_label_set_text(GTK_LABEL(lbl_export_status), msg);
    } else {
        gtk_widget_remove_css_class(lbl_export_status, "msg-success");
        gtk_widget_add_css_class(lbl_export_status, "msg-error");
        gtk_label_set_text(GTK_LABEL(lbl_export_status), "❌ Aucun résultat à exporter ou erreur d'écriture.");
    }
}

static void on_btn_effacer_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn; (void)user_data;
    donnees_effacer_resultats();
    gtk_widget_remove_css_class(lbl_export_status, "msg-error");
    gtk_widget_add_css_class(lbl_export_status, "msg-success");
    gtk_label_set_text(GTK_LABEL(lbl_export_status), "Historique des résultats réinitialisé.");
    reconstruire_tableau();
}

GtkWidget* gui_comparaison_creer_vue(void) {
    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 20);
    gtk_widget_set_margin_start(vbox, 32);
    gtk_widget_set_margin_end(vbox, 32);
    gtk_widget_set_margin_top(vbox, 24);
    gtk_widget_set_margin_bottom(vbox, 32);

    /* En-tête */
    GtkWidget *lbl_sec = gtk_label_new("Tableau Comparatif des Performances");
    gtk_widget_add_css_class(lbl_sec, "section-title");
    gtk_widget_set_halign(lbl_sec, GTK_ALIGN_START);

    GtkWidget *lbl_desc = gtk_label_new("Ce tableau synthétise les temps réels mesurés pour chaque algorithme selon la taille n et le type.");
    gtk_widget_add_css_class(lbl_desc, "section-desc");
    gtk_widget_set_halign(lbl_desc, GTK_ALIGN_START);

    gtk_box_append(GTK_BOX(vbox), lbl_sec);
    gtk_box_append(GTK_BOX(vbox), lbl_desc);

    /* Cartes KPI */
    GtkWidget *box_kpis = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 16);
    gtk_widget_set_hexpand(box_kpis, TRUE);

    /* KPI 1 : Total */
    GtkWidget *kpi1 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_add_css_class(kpi1, "kpi-card");
    gtk_widget_set_hexpand(kpi1, TRUE);
    GtkWidget *k1_titre = gtk_label_new("Mesures Totales");
    gtk_widget_add_css_class(k1_titre, "kpi-title");
    lbl_kpi_total = gtk_label_new("0 tests");
    gtk_widget_add_css_class(lbl_kpi_total, "kpi-value");
    gtk_box_append(GTK_BOX(kpi1), k1_titre);
    gtk_box_append(GTK_BOX(kpi1), lbl_kpi_total);

    /* KPI 2 : Le plus rapide */
    GtkWidget *kpi2 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_add_css_class(kpi2, "kpi-card");
    gtk_widget_set_hexpand(kpi2, TRUE);
    GtkWidget *k2_titre = gtk_label_new("Algorithme le Plus Rapide");
    gtk_widget_add_css_class(k2_titre, "kpi-title");
    lbl_kpi_fastest = gtk_label_new("-");
    gtk_widget_add_css_class(lbl_kpi_fastest, "kpi-value-accent");
    gtk_box_append(GTK_BOX(kpi2), k2_titre);
    gtk_box_append(GTK_BOX(kpi2), lbl_kpi_fastest);

    /* KPI 3 : Speedup */
    GtkWidget *kpi3 = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    gtk_widget_add_css_class(kpi3, "kpi-card");
    gtk_widget_set_hexpand(kpi3, TRUE);
    GtkWidget *k3_titre = gtk_label_new("Écart Min / Max");
    gtk_widget_add_css_class(k3_titre, "kpi-title");
    lbl_kpi_speedup = gtk_label_new("-");
    gtk_widget_add_css_class(lbl_kpi_speedup, "kpi-value");
    gtk_box_append(GTK_BOX(kpi3), k3_titre);
    gtk_box_append(GTK_BOX(kpi3), lbl_kpi_speedup);

    gtk_box_append(GTK_BOX(box_kpis), kpi1);
    gtk_box_append(GTK_BOX(box_kpis), kpi2);
    gtk_box_append(GTK_BOX(box_kpis), kpi3);
    gtk_box_append(GTK_BOX(vbox), box_kpis);

    /* Barre d'actions : Exporter CSV & Effacer */
    GtkWidget *box_actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *btn_csv = gtk_button_new_with_label("💾 Exporter les résultats en CSV");
    gtk_widget_add_css_class(btn_csv, "btn-primary");
    g_signal_connect(btn_csv, "clicked", G_CALLBACK(on_btn_export_csv_clicked), NULL);

    GtkWidget *btn_clear = gtk_button_new_with_label("🗑️ Effacer l'historique");
    gtk_widget_add_css_class(btn_clear, "btn-secondary");
    g_signal_connect(btn_clear, "clicked", G_CALLBACK(on_btn_effacer_clicked), NULL);

    gtk_box_append(GTK_BOX(box_actions), btn_csv);
    gtk_box_append(GTK_BOX(box_actions), btn_clear);
    gtk_box_append(GTK_BOX(vbox), box_actions);

    /* Bannière de notification d'export */
    lbl_export_status = gtk_label_new("");
    gtk_widget_add_css_class(lbl_export_status, "msg-banner");
    gtk_widget_set_halign(lbl_export_status, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(vbox), lbl_export_status);

    /* Carte contenant la table */
    GtkWidget *card_table = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_add_css_class(card_table, "content-card");

    grid_table = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid_table), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid_table), 18);
    gtk_box_append(GTK_BOX(card_table), grid_table);

    gtk_box_append(GTK_BOX(vbox), card_table);

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), vbox);

    reconstruire_tableau();

    return scrolled;
}
