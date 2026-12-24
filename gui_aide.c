#include "gui_aide.h"
#include <stdio.h>

static GtkWidget* creer_carte_info(const char *titre_icone, const char *contenu_pango) {
    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_widget_add_css_class(card, "content-card");

    GtkWidget *lbl_t = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(lbl_t), titre_icone);
    gtk_widget_add_css_class(lbl_t, "card-header-title");
    gtk_widget_set_halign(lbl_t, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(card), lbl_t);

    GtkWidget *lbl_c = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(lbl_c), contenu_pango);
    gtk_label_set_wrap(GTK_LABEL(lbl_c), TRUE);
    gtk_widget_set_halign(lbl_c, GTK_ALIGN_START);
    gtk_widget_add_css_class(lbl_c, "aide-text");
    gtk_box_append(GTK_BOX(card), lbl_c);

    return card;
}

GtkWidget* gui_aide_creer_vue(void) {
    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

    GtkWidget *vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 20);
    gtk_widget_set_margin_start(vbox, 32);
    gtk_widget_set_margin_end(vbox, 32);
    gtk_widget_set_margin_top(vbox, 24);
    gtk_widget_set_margin_bottom(vbox, 32);

    /* En-tête */
    GtkWidget *lbl_sec = gtk_label_new("Aide, Complexités Théoriques & Méthodologie");
    gtk_widget_add_css_class(lbl_sec, "section-title");
    gtk_widget_set_halign(lbl_sec, GTK_ALIGN_START);

    GtkWidget *lbl_desc = gtk_label_new("Référence théorique complète des 6 algorithmes de tri, tableau comparatif des complexités, protocole de mesure et guide d'interprétation des courbes.");
    gtk_widget_add_css_class(lbl_desc, "section-desc");
    gtk_widget_set_halign(lbl_desc, GTK_ALIGN_START);

    gtk_box_append(GTK_BOX(vbox), lbl_sec);
    gtk_box_append(GTK_BOX(vbox), lbl_desc);

    /* Carte 1 : Tableau des complexités */
    GtkWidget *card_tab = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_add_css_class(card_tab, "content-card");

    GtkWidget *t_comp = gtk_label_new("📊 Tableau Comparatif des Complexités Théoriques");
    gtk_widget_add_css_class(t_comp, "card-header-title");
    gtk_widget_set_halign(t_comp, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(card_tab), t_comp);

    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 16);

    const char *headers[] = { "Algorithme", "Meilleur Cas", "Cas Moyen", "Pire Cas", "Mémoire Spatiale", "Stabilité" };
    for (int col = 0; col < 6; ++col) {
        GtkWidget *h = gtk_label_new(headers[col]);
        gtk_widget_add_css_class(h, "table-header-cell");
        gtk_grid_attach(GTK_GRID(grid), h, col, 0, 1, 1);
    }

    const char *data[6][6] = {
        { "Tri par Sélection", "O(n²)", "O(n²)", "O(n²)", "O(1) En place", "Non stable" },
        { "Tri par Insertion", "O(n)", "O(n²)", "O(n²)", "O(1) En place", "Stable" },
        { "Tri à Bulles",     "O(n)", "O(n²)", "O(n²)", "O(1) En place", "Stable" },
        { "Tri Fusion",        "O(n log n)", "O(n log n)", "O(n log n)", "O(n) Auxiliaire", "Stable" },
        { "Tri Shell",         "O(n log n)", "O(n^(3/2))", "O(n²)", "O(1) En place", "Non stable" },
        { "Tri Rapide",        "O(n log n)", "O(n log n)", "O(n²)*", "O(log n) Pile", "Non stable" }
    };

    for (int r = 0; r < 6; ++r) {
        for (int c = 0; c < 6; ++c) {
            GtkWidget *cell = gtk_label_new(data[r][c]);
            if (c == 0) {
                gtk_widget_add_css_class(cell, "table-cell-bold");
                gtk_widget_set_halign(cell, GTK_ALIGN_START);
            } else {
                gtk_widget_add_css_class(cell, "table-cell");
                gtk_widget_set_halign(cell, GTK_ALIGN_CENTER);
            }
            gtk_grid_attach(GTK_GRID(grid), cell, c, r + 1, 1, 1);
        }
    }

    gtk_box_append(GTK_BOX(card_tab), grid);

    GtkWidget *lbl_note = gtk_label_new("<i>*Note pour Tri Rapide : Notre implémentation utilise le pivot médian de 3 et l'élimination de récursion terminale, ce qui prévient la dégradation du pire cas sur tableaux déjà triés ou inversés.</i>");
    gtk_label_set_use_markup(GTK_LABEL(lbl_note), TRUE);
    gtk_widget_add_css_class(lbl_note, "info-subtext");
    gtk_widget_set_halign(lbl_note, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(card_tab), lbl_note);

    gtk_box_append(GTK_BOX(vbox), card_tab);

    /* Carte 2 : Description des Algorithmes */
    const char *desc_algos =
        "<b>1. Tri par Sélection (Selection Sort) :</b>\n"
        "Recherche le minimum dans la partie non triée et l'échange avec l'élément courant. Effectue exactement n(n-1)/2 comparaisons quelle que soit la configuration initiale. Très lent pour n &gt; 10 000.\n\n"
        "<b>2. Tri par Insertion (Insertion Sort) :</b>\n"
        "Insère chaque élément à sa place ordonnée dans la sous-liste déjà triée. Ultra-rapide sur des données déjà triées ou presque triées (O(n)), mais quadratique O(n²) sur des données aléatoires ou inversées.\n\n"
        "<b>3. Tri à Bulles Optimisé (Bubble Sort) :</b>\n"
        "Compare les éléments adjacents et les permute s'ils sont dans le mauvais ordre. L'optimisation avec indicateur d'échange permet de s'arrêter dès que le tableau est trié (O(n) au meilleur cas).\n\n"
        "<b>4. Tri Fusion (Merge Sort) :</b>\n"
        "Diviser pour régner. Divise récursivement le tableau en deux moitiés, les trie puis fusionne les sous-tableaux ordonnés. Complexité garantie en O(n log n) dans tous les cas, mais nécessite un tableau mémoire auxiliaire O(n).\n\n"
        "<b>5. Tri Shell (Shell Sort) :</b>\n"
        "Généralisation du tri par insertion avec comparaisons d'éléments distants d'un pas h. Réduit considérablement le nombre de décalages. Très efficace pour des tailles moyennes (jusqu'à 100 000 éléments) sans allocation mémoire supplémentaire.\n\n"
        "<b>6. Tri Rapide (QuickSort) :</b>\n"
        "Diviser pour régner. Choisit un pivot et partitionne le tableau en deux sous-ensembles (inférieurs et supérieurs au pivot). En pratique, le plus rapide des tris grâce à une excellente localité spatiale dans la mémoire cache du processeur.";

    gtk_box_append(GTK_BOX(vbox), creer_carte_info("🔍 Description Détaillée des 6 Algorithmes", desc_algos));

    /* Carte 3 : Méthodologie Expérimentale */
    const char *methode_info =
        "• <b>Horloge Haute Précision :</b> Utilisation de l'horloge monotone système (<i>g_get_monotonic_time</i>) offrant une résolution à la microseconde (10⁻⁶ s).\n"
        "• <b>Isolation Totale des Mesures :</b> Aucune fonction d'affichage ou mise à jour graphique n'est incluse dans la section chronométrée pour éviter tout biais expérimental.\n"
        "• <b>Travail sur Copies Indépendantes :</b> Chaque algorithme reçoit une copie fraîche allouée via <i>malloc</i> et dupliquée à partir du même tableau maître original.\n"
        "• <b>Répétition et Moyenne :</b> L'expérience est répétée K fois (configurable de 1 à 10) pour lisser les variations dues à l'ordonnanceur de l'OS.\n"
        "• <b>Vérification d'Ordonnancement :</b> Après chaque exécution, une fonction de contrôle vérifie formellement que tab[i] ≤ tab[i+1] pour tout i.";

    gtk_box_append(GTK_BOX(vbox), creer_carte_info("🔬 Protocole & Méthodologie Expérimentale", methode_info));

    /* Carte 4 : Interprétation des Courbes */
    const char *interp_info =
        "• <b>Famille O(n²) (Sélection, Bulles, Insertion) :</b> La courbe temporelle suit une parabole ascendante très raide. Lorsque la taille n double, le temps est multiplié par 4 (2²). Pour n = 100 000, le temps passe de quelques millisecondes à plus de 10 secondes !\n"
        "• <b>Famille O(n log n) (Rapide, Fusion, Shell) :</b> La courbe est quasi-linéaire (légère courbure imperceptible à l'œil). Lorsque la taille n double, le temps double quasiment (multiplié par ~2.1). Ces algorithmes restent extrêmement rapides même pour n = 1 000 000 éléments.\n"
        "• <b>Échelle Logarithmique (log10) :</b> Essentielle pour comparer les deux familles sur un même graphique. Sur une échelle log-log, une fonction O(n²) apparaît comme une droite de pente 2, tandis qu'une fonction O(n) ou O(n log n) a une pente proche de 1.";

    gtk_box_append(GTK_BOX(vbox), creer_carte_info("📈 Conseils d'Interprétation des Courbes Graphiques", interp_info));

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), vbox);
    return scrolled;
}
