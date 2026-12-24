#include "gui_gestion.h"
#include "donnees.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Références locales pour la mise à jour dynamique */
static GtkWidget *dd_type = NULL;
static GtkWidget *dd_taille = NULL;
static GtkWidget *dd_ordre = NULL;
static GtkWidget *entry_saisie = NULL;
static GtkWidget *lbl_message = NULL;
static GtkTextBuffer *preview_buffer = NULL;
static GtkWidget *lbl_info_tableau = NULL;

static const size_t TAILLES_PRESETS[] = {
    100, 500, 1000, 5000, 10000, 50000, 100000, 1000000, 100000000
};

static void mettre_a_jour_apercu(void) {
    if (!preview_buffer || !lbl_info_tableau) return;

    const TableauMaitre *tab = donnees_get_tableau_maitre();
    if (!tab || tab->n == 0 || !tab->data) {
        gtk_text_buffer_set_text(preview_buffer, "[ Aucun tableau en mémoire. Veuillez générer ou saisir un tableau ci-dessus. ]", -1);
        gtk_label_set_text(GTK_LABEL(lbl_info_tableau), "État : Aucun tableau actif");
        return;
    }

    char apercu[1024];
    donnees_obtenir_apercu(tab, 20, apercu, sizeof(apercu));
    gtk_text_buffer_set_text(preview_buffer, apercu, -1);

    char info[256];
    double mo = (double)(tab->n * tab->elem_size) / (1024.0 * 1024.0);
    snprintf(info, sizeof(info), "Taille : %zu éléments  |  Type : %s  |  Configuration : %s  |  Empreinte RAM : %.2f Mo",
             tab->n, type_to_string(tab->type), ordre_to_string(tab->ordre), mo);
    gtk_label_set_text(GTK_LABEL(lbl_info_tableau), info);
}

void gui_gestion_rafraichir(void) {
    mettre_a_jour_apercu();
}

static void on_btn_generer_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn; (void)user_data;
    guint idx_type = gtk_drop_down_get_selected(GTK_DROP_DOWN(dd_type));
    guint idx_taille = gtk_drop_down_get_selected(GTK_DROP_DOWN(dd_taille));
    guint idx_ordre = gtk_drop_down_get_selected(GTK_DROP_DOWN(dd_ordre));

    DataType type = (DataType)idx_type;
    size_t n = TAILLES_PRESETS[idx_taille];
    OrdreType ordre = (OrdreType)idx_ordre;

    if (n >= 100000000) {
        /* Information utilisateur pour très grand tableau */
        gtk_label_set_text(GTK_LABEL(lbl_message), "Génération de 100 000 000 d'éléments en cours (peut prendre quelques secondes)...");
    }

    int ok = donnees_generer(type, n, ordre);
    if (!ok) {
        gtk_widget_remove_css_class(lbl_message, "msg-success");
        gtk_widget_add_css_class(lbl_message, "msg-error");
        gtk_label_set_text(GTK_LABEL(lbl_message), "❌ Erreur : Impossible d'allouer la mémoire pour cette taille !");
        return;
    }

    gtk_widget_remove_css_class(lbl_message, "msg-error");
    gtk_widget_add_css_class(lbl_message, "msg-success");

    char msg[256];
    snprintf(msg, sizeof(msg), "✓ Tableau de %zu éléments (%s, %s) généré avec succès !",
             n, type_to_string(type), ordre_to_string(ordre));
    gtk_label_set_text(GTK_LABEL(lbl_message), msg);

    mettre_a_jour_apercu();
}

static void on_btn_valider_saisie_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn; (void)user_data;
    const char *text = gtk_editable_get_text(GTK_EDITABLE(entry_saisie));
    guint idx_type = gtk_drop_down_get_selected(GTK_DROP_DOWN(dd_type));
    DataType type = (DataType)idx_type;

    char err_msg[256] = {0};
    int ok = donnees_saisie_manuelle(type, text, err_msg, sizeof(err_msg));

    if (!ok) {
        gtk_widget_remove_css_class(lbl_message, "msg-success");
        gtk_widget_add_css_class(lbl_message, "msg-error");
        gtk_label_set_text(GTK_LABEL(lbl_message), err_msg);
    } else {
        gtk_widget_remove_css_class(lbl_message, "msg-error");
        gtk_widget_add_css_class(lbl_message, "msg-success");
        const TableauMaitre *tab = donnees_get_tableau_maitre();
        char msg[256];
        snprintf(msg, sizeof(msg), "✓ Saisie manuelle validée : %zu éléments enregistrés avec succès !", tab->n);
        gtk_label_set_text(GTK_LABEL(lbl_message), msg);
        mettre_a_jour_apercu();
    }
}

static void on_btn_reinit_clicked(GtkButton *btn, gpointer user_data) {
    (void)btn; (void)user_data;
    donnees_reinitialiser();
    gtk_editable_set_text(GTK_EDITABLE(entry_saisie), "");
    gtk_widget_remove_css_class(lbl_message, "msg-error");
    gtk_widget_add_css_class(lbl_message, "msg-success");
    gtk_label_set_text(GTK_LABEL(lbl_message), "Données réinitialisées avec succès.");
    mettre_a_jour_apercu();
}

GtkWidget* gui_gestion_creer_vue(void) {
    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 20);
    gtk_widget_set_margin_start(vbox, 32);
    gtk_widget_set_margin_end(vbox, 32);
    gtk_widget_set_margin_top(vbox, 24);
    gtk_widget_set_margin_bottom(vbox, 32);

    /* Titre de la section */
    GtkWidget *lbl_sec = gtk_label_new("Préparation & Gestion des Données Expérimentales");
    gtk_widget_add_css_class(lbl_sec, "section-title");
    gtk_widget_set_halign(lbl_sec, GTK_ALIGN_START);

    GtkWidget *lbl_desc = gtk_label_new("Configurez la taille et le type de données du tableau maître, ou saisissez manuellement un petit échantillon (10 à 30 valeurs).");
    gtk_widget_add_css_class(lbl_desc, "section-desc");
    gtk_widget_set_halign(lbl_desc, GTK_ALIGN_START);

    gtk_box_append(GTK_BOX(vbox), lbl_sec);
    gtk_box_append(GTK_BOX(vbox), lbl_desc);

    /* Carte 1 : Génération Automatique */
    GtkWidget *card_auto = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_add_css_class(card_auto, "content-card");

    GtkWidget *card1_title = gtk_label_new("⚙️ Génération Automatique de Tableaux");
    gtk_widget_add_css_class(card1_title, "card-header-title");
    gtk_widget_set_halign(card1_title, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(card_auto), card1_title);

    GtkWidget *grid_params = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid_params), 12);
    gtk_grid_set_column_spacing(GTK_GRID(grid_params), 16);

    /* 1. Type */
    GtkWidget *l_type = gtk_label_new("Type de données :");
    gtk_widget_set_halign(l_type, GTK_ALIGN_START);
    const char *types_str[] = { "int (entiers signés)", "float (réels simple précision)", "char (caractères ASCII)", "double (réels double précision)", NULL };
    GtkStringList *sl_type = gtk_string_list_new(types_str);
    dd_type = gtk_drop_down_new(G_LIST_MODEL(sl_type), NULL);
    gtk_widget_set_size_request(dd_type, 260, -1);
    gtk_grid_attach(GTK_GRID(grid_params), l_type, 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid_params), dd_type, 1, 0, 1, 1);

    /* 2. Taille */
    GtkWidget *l_taille = gtk_label_new("Taille du tableau (n) :");
    gtk_widget_set_halign(l_taille, GTK_ALIGN_START);
    const char *tailles_str[] = { "100", "500", "1 000", "5 000", "10 000", "50 000", "100 000", "1 000 000", "100 000 000", NULL };
    GtkStringList *sl_taille = gtk_string_list_new(tailles_str);
    dd_taille = gtk_drop_down_new(G_LIST_MODEL(sl_taille), NULL);
    gtk_drop_down_set_selected(GTK_DROP_DOWN(dd_taille), 2); /* Défaut : 1000 */
    gtk_widget_set_size_request(dd_taille, 260, -1);
    gtk_grid_attach(GTK_GRID(grid_params), l_taille, 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid_params), dd_taille, 1, 1, 1, 1);

    /* 3. Ordre initial */
    GtkWidget *l_ordre = gtk_label_new("Configuration initiale :");
    gtk_widget_set_halign(l_ordre, GTK_ALIGN_START);
    const char *ordres_str[] = { "Aléatoire (non trié)", "Déjà trié (ordre croissant)", "Trié en ordre décroissant (pire cas)", NULL };
    GtkStringList *sl_ordre = gtk_string_list_new(ordres_str);
    dd_ordre = gtk_drop_down_new(G_LIST_MODEL(sl_ordre), NULL);
    gtk_widget_set_size_request(dd_ordre, 260, -1);
    gtk_grid_attach(GTK_GRID(grid_params), l_ordre, 0, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(grid_params), dd_ordre, 1, 2, 1, 1);

    gtk_box_append(GTK_BOX(card_auto), grid_params);

    /* Boutons de génération */
    GtkWidget *box_gen_btn = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *btn_gen = gtk_button_new_with_label("🎲 Générer le tableau");
    gtk_widget_add_css_class(btn_gen, "btn-primary");
    g_signal_connect(btn_gen, "clicked", G_CALLBACK(on_btn_generer_clicked), NULL);

    GtkWidget *btn_reinit = gtk_button_new_with_label("🔄 Réinitialiser");
    gtk_widget_add_css_class(btn_reinit, "btn-secondary");
    g_signal_connect(btn_reinit, "clicked", G_CALLBACK(on_btn_reinit_clicked), NULL);

    gtk_box_append(GTK_BOX(box_gen_btn), btn_gen);
    gtk_box_append(GTK_BOX(box_gen_btn), btn_reinit);
    gtk_box_append(GTK_BOX(card_auto), box_gen_btn);

    gtk_box_append(GTK_BOX(vbox), card_auto);

    /* Carte 2 : Saisie Manuelle (10 à 30 éléments) */
    GtkWidget *card_manuelle = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_add_css_class(card_manuelle, "content-card");

    GtkWidget *card2_title = gtk_label_new("✍️ Saisie Manuelle de Petits Tableaux (10 à 30 éléments)");
    gtk_widget_add_css_class(card2_title, "card-header-title");
    gtk_widget_set_halign(card2_title, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(card_manuelle), card2_title);

    GtkWidget *l_aide_saisie = gtk_label_new("Saisissez entre 10 et 30 valeurs séparées par des virgules ou des espaces :");
    gtk_widget_set_halign(l_aide_saisie, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(card_manuelle), l_aide_saisie);

    GtkWidget *box_entry = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    entry_saisie = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(entry_saisie), "Exemple int : 45, 12, 89, 3, 77, 24, 61, 10, 95, 33, 18, 52");
    gtk_widget_set_hexpand(entry_saisie, TRUE);

    GtkWidget *btn_valider_saisie = gtk_button_new_with_label("Valider la saisie");
    gtk_widget_add_css_class(btn_valider_saisie, "btn-primary");
    g_signal_connect(btn_valider_saisie, "clicked", G_CALLBACK(on_btn_valider_saisie_clicked), NULL);

    gtk_box_append(GTK_BOX(box_entry), entry_saisie);
    gtk_box_append(GTK_BOX(box_entry), btn_valider_saisie);
    gtk_box_append(GTK_BOX(card_manuelle), box_entry);

    gtk_box_append(GTK_BOX(vbox), card_manuelle);

    /* Bannière de notification / message d'erreur ou succès */
    lbl_message = gtk_label_new("Sélectionnez vos paramètres et cliquez sur Générer.");
    gtk_widget_add_css_class(lbl_message, "msg-banner");
    gtk_widget_set_halign(lbl_message, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(vbox), lbl_message);

    /* Carte 3 : Aperçu des Données */
    GtkWidget *card_apercu = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_add_css_class(card_apercu, "content-card");

    GtkWidget *card3_title = gtk_label_new("👁️ Aperçu des Données en Mémoire");
    gtk_widget_add_css_class(card3_title, "card-header-title");
    gtk_widget_set_halign(card3_title, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(card_apercu), card3_title);

    lbl_info_tableau = gtk_label_new("État : Aucun tableau actif");
    gtk_widget_add_css_class(lbl_info_tableau, "info-subtext");
    gtk_widget_set_halign(lbl_info_tableau, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(card_apercu), lbl_info_tableau);

    GtkWidget *text_view = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(text_view), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(text_view), FALSE);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(text_view), GTK_WRAP_WORD_CHAR);
    gtk_widget_add_css_class(text_view, "preview-textbox");
    gtk_widget_set_size_request(text_view, -1, 100);

    preview_buffer = gtk_text_view_get_buffer(GTK_TEXT_VIEW(text_view));
    gtk_box_append(GTK_BOX(card_apercu), text_view);

    gtk_box_append(GTK_BOX(vbox), card_apercu);

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), vbox);

    /* Initialiser avec un tableau par défaut pour une prise en main immédiate */
    donnees_generer(TYPE_INT, 1000, ORDRE_ALEATOIRE);
    mettre_a_jour_apercu();

    return scrolled;
}
