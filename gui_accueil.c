/*
 * gui_accueil.c — Page d'Accueil moderne & Navigation centrale StructC (GTK4)
 *
 * Spécifications Apple macOS :
 * - Identité visuelle épurée et centrée (Logo StructC + Titre + Sous-titre)
 * - Grille moderne 2x2 de cartes interactives (Tableaux, Listes, Arbres, Graphes)
 * - Actions globales : Informations & Architecture (Dialogue modal) + Quitter
 * - Transitions animées via GtkStack
 * - Prise en charge intégrale multilingue (FR, EN, AR)
 */

#include "gui_accueil.h"
#include "gui_trilab.h"
#include "i18n.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Références vers les widgets dynamiques pour l'i18n */
static GtkWidget *lbl_home_subtitle = NULL;
static GtkWidget *lbl_card_badges[4] = { NULL };
static GtkWidget *lbl_card_titles[4] = { NULL };
static GtkWidget *lbl_card_descs[4] = { NULL };
static GtkWidget *lbl_card_actions[4] = { NULL };
static GtkWidget *btn_home_infos = NULL;
static GtkWidget *btn_home_quit = NULL;
static GtkWidget *lbl_home_quit = NULL;

/* Données de navigation pour les boutons */
typedef struct {
    GtkStack *stack;
    const char *target;
} NavTarget;

static void free_nav_target(gpointer data, GClosure *closure) {
    (void)closure;
    g_free(data);
}

static void on_nav_card_clicked(GtkButton *b, gpointer user_data) {
    (void)b;
    NavTarget *nt = (NavTarget *)user_data;
    if (nt && nt->stack && nt->target) {
        gtk_stack_set_visible_child_name(nt->stack, nt->target);
    }
}

static void on_app_quit_action(GtkButton *b, gpointer user_data) {
    (void)b; (void)user_data;
    GApplication *app = g_application_get_default();
    if (app) g_application_quit(app);
    else exit(0);
}

/* Dialogue modal d'informations et crédits du projet */
static void on_infos_clicked(GtkButton *b, gpointer user_data) {
    (void)user_data;
    GtkRoot *root = gtk_widget_get_root(GTK_WIDGET(b));
    GtkWindow *parent = (root && GTK_IS_WINDOW(root)) ? GTK_WINDOW(root) : NULL;
    int dark = gui_trilab_get_theme();
    GtkTextDirection dir = (i18n_get_lang() == LANG_AR) ? GTK_TEXT_DIR_RTL : GTK_TEXT_DIR_LTR;

    GtkWidget *dialog = gtk_window_new();
    gtk_window_set_title(GTK_WINDOW(dialog), t(STR_INFOS_TITLE));
    if (parent) gtk_window_set_transient_for(GTK_WINDOW(dialog), parent);
    gtk_window_set_modal(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_destroy_with_parent(GTK_WINDOW(dialog), TRUE);
    gtk_window_set_default_size(GTK_WINDOW(dialog), 720, 520);
    gtk_widget_add_css_class(dialog, "modal-window");
    if (dark) gtk_widget_add_css_class(dialog, "theme-dark");
    gtk_widget_set_direction(dialog, dir);

    GtkWidget *hdr_bar = gtk_header_bar_new();
    gtk_header_bar_set_show_title_buttons(GTK_HEADER_BAR(hdr_bar), FALSE);
    GtkWidget *hdr_title = gtk_label_new(t(STR_INFOS_TITLE));
    gtk_widget_add_css_class(hdr_title, "app-name");
    gtk_header_bar_set_title_widget(GTK_HEADER_BAR(hdr_bar), hdr_title);
    GtkWidget *hdr_close = gtk_button_new_with_label("✕");
    gtk_widget_add_css_class(hdr_close, "win-btn");
    gtk_widget_add_css_class(hdr_close, "win-btn-close");
    g_signal_connect_swapped(hdr_close, "clicked", G_CALLBACK(gtk_window_destroy), dialog);
    gtk_header_bar_pack_end(GTK_HEADER_BAR(hdr_bar), hdr_close);
    gtk_window_set_titlebar(GTK_WINDOW(dialog), hdr_bar);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_add_css_class(box, "help-dialog");
    if (dark) gtk_widget_add_css_class(box, "theme-dark");
    gtk_widget_set_margin_start(box, 20);
    gtk_widget_set_margin_end(box, 20);
    gtk_widget_set_margin_top(box, 18);
    gtk_widget_set_margin_bottom(box, 18);

    /* En-tête du dialogue */
    GtkWidget *hdr = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 12);
    GtkWidget *logo_mini = gtk_picture_new_for_filename("assets/logo_sc.svg");
    gtk_widget_set_size_request(logo_mini, 32, 32);
    gtk_picture_set_can_shrink(GTK_PICTURE(logo_mini), TRUE);
    gtk_widget_add_css_class(logo_mini, "app-logo-pic");

    GtkWidget *title_lbl = gtk_label_new(NULL);
    char t_buf[256];
    snprintf(t_buf, sizeof(t_buf), "<span size='larger' weight='bold' color='%s'>%s</span>",
             dark ? "#4DA3FF" : "#007AFF", t(STR_INFOS_TITLE));
    gtk_label_set_markup(GTK_LABEL(title_lbl), t_buf);
    gtk_widget_set_halign(title_lbl, GTK_ALIGN_START);

    gtk_box_append(GTK_BOX(hdr), logo_mini);
    gtk_box_append(GTK_BOX(hdr), title_lbl);
    gtk_box_append(GTK_BOX(box), hdr);

    /* Corps défilable */
    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_set_vexpand(scrolled, TRUE);

    GtkWidget *body_lbl = gtk_label_new(NULL);
    GError *err = NULL;
    char *parsed = NULL;
    if (pango_parse_markup(t(STR_INFOS_BODY), -1, 0, NULL, &parsed, NULL, &err)) {
        gtk_label_set_markup(GTK_LABEL(body_lbl), t(STR_INFOS_BODY));
        g_free(parsed);
    } else {
        gtk_label_set_text(GTK_LABEL(body_lbl), t(STR_INFOS_BODY));
        if (err) g_error_free(err);
    }
    gtk_label_set_wrap(GTK_LABEL(body_lbl), TRUE);
    gtk_widget_add_css_class(body_lbl, "help-text");
    gtk_widget_set_halign(body_lbl, GTK_ALIGN_START);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), body_lbl);
    gtk_box_append(GTK_BOX(box), scrolled);

    /* Bouton Fermer */
    GtkWidget *btn_close = gtk_button_new_with_label(t(STR_BTN_CLOSE));
    gtk_widget_add_css_class(btn_close, "btn-action");
    gtk_widget_set_halign(btn_close, GTK_ALIGN_END);
    g_signal_connect_swapped(btn_close, "clicked", G_CALLBACK(gtk_window_destroy), dialog);
    gtk_box_append(GTK_BOX(box), btn_close);

    gtk_window_set_child(GTK_WINDOW(dialog), box);
    gtk_window_present(GTK_WINDOW(dialog));
}

/* Construction d'une carte de module dans la grille */
static GtkWidget* creer_carte_module(GtkStack *stack,
                                     int index,
                                     const char *icon_path,
                                     const char *color_class,
                                     StringId title_id,
                                     StringId desc_id,
                                     StringId badge_id,
                                     const char *badge_class,
                                     const char *target_name) {
    GtkWidget *btn = gtk_button_new();
    gtk_widget_add_css_class(btn, "home-card");
    gtk_widget_set_cursor_from_name(btn, "pointer");
    gtk_widget_set_hexpand(btn, TRUE);

    GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);

    /* Ligne supérieure de la carte : Icône & Badge */
    GtkWidget *top_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);

    GtkWidget *icon_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
    gtk_widget_add_css_class(icon_box, "home-card-icon-box");
    if (color_class) gtk_widget_add_css_class(icon_box, color_class);

    GtkWidget *icon_pic = gtk_picture_new_for_filename(icon_path);
    gtk_widget_set_size_request(icon_pic, 32, 32);
    gtk_picture_set_can_shrink(GTK_PICTURE(icon_pic), TRUE);
    gtk_box_append(GTK_BOX(icon_box), icon_pic);

    GtkWidget *lbl_badge = gtk_label_new(t(badge_id));
    gtk_widget_add_css_class(lbl_badge, "home-card-badge");
    if (badge_class) gtk_widget_add_css_class(lbl_badge, badge_class);
    gtk_widget_set_halign(lbl_badge, GTK_ALIGN_END);
    gtk_widget_set_hexpand(lbl_badge, TRUE);
    if (index >= 0 && index < 4) lbl_card_badges[index] = lbl_badge;

    gtk_box_append(GTK_BOX(top_row), icon_box);
    gtk_box_append(GTK_BOX(top_row), lbl_badge);
    gtk_box_append(GTK_BOX(box), top_row);

    /* Titre du module */
    GtkWidget *lbl_title = gtk_label_new(t(title_id));
    gtk_widget_add_css_class(lbl_title, "home-card-title");
    gtk_widget_set_halign(lbl_title, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(box), lbl_title);
    if (index >= 0 && index < 4) lbl_card_titles[index] = lbl_title;

    /* Description détaillée */
    GtkWidget *lbl_desc = gtk_label_new(t(desc_id));
    gtk_widget_add_css_class(lbl_desc, "home-card-desc");
    gtk_widget_set_halign(lbl_desc, GTK_ALIGN_START);
    gtk_label_set_wrap(GTK_LABEL(lbl_desc), TRUE);
    gtk_box_append(GTK_BOX(box), lbl_desc);
    if (index >= 0 && index < 4) lbl_card_descs[index] = lbl_desc;

    /* Action d'accès en bas */
    GtkWidget *lbl_action = gtk_label_new(t(STR_HOME_CARD_OPEN));
    gtk_widget_add_css_class(lbl_action, "home-card-action");
    gtk_widget_set_halign(lbl_action, GTK_ALIGN_START);
    gtk_widget_set_margin_top(lbl_action, 6);
    gtk_box_append(GTK_BOX(box), lbl_action);
    if (index >= 0 && index < 4) lbl_card_actions[index] = lbl_action;

    gtk_button_set_child(GTK_BUTTON(btn), box);

    NavTarget *nt = g_new0(NavTarget, 1);
    nt->stack = stack;
    nt->target = target_name;
    g_signal_connect_data(btn, "clicked", G_CALLBACK(on_nav_card_clicked), nt, free_nav_target, 0);

    return btn;
}

/* Page d'Accueil Complète */
GtkWidget* gui_accueil_creer_vue(GtkStack *stack) {
    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
    gtk_widget_add_css_class(scrolled, "home-scrolled");

    GtkWidget *center_wrap = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_widget_set_halign(center_wrap, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(center_wrap, GTK_ALIGN_START);
    gtk_widget_set_size_request(center_wrap, 960, -1);
    gtk_widget_set_margin_start(center_wrap, 24);
    gtk_widget_set_margin_end(center_wrap, 24);
    gtk_widget_set_margin_top(center_wrap, 36);
    gtk_widget_set_margin_bottom(center_wrap, 48);

    /* ─── 1. IDENTITÉ VISUELLE CENTRALE ─── */
    GtkWidget *brand_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 20);
    gtk_widget_set_halign(brand_box, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(brand_box, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_bottom(brand_box, 34);

    GtkWidget *logo = gtk_picture_new_for_filename("assets/logo_sc.svg");
    gtk_widget_set_size_request(logo, 68, 68);
    gtk_picture_set_can_shrink(GTK_PICTURE(logo), TRUE);
    gtk_widget_add_css_class(logo, "home-logo-img");
    gtk_box_append(GTK_BOX(brand_box), logo);

    GtkWidget *title_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
    gtk_widget_set_valign(title_box, GTK_ALIGN_CENTER);

    GtkWidget *lbl_name = gtk_label_new("StructC");
    gtk_widget_add_css_class(lbl_name, "home-title");
    gtk_widget_set_halign(lbl_name, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(title_box), lbl_name);

    lbl_home_subtitle = gtk_label_new(t(STR_HOME_SUBTITLE));
    gtk_widget_add_css_class(lbl_home_subtitle, "home-subtitle");
    gtk_widget_set_halign(lbl_home_subtitle, GTK_ALIGN_START);
    gtk_box_append(GTK_BOX(title_box), lbl_home_subtitle);

    gtk_box_append(GTK_BOX(brand_box), title_box);
    gtk_box_append(GTK_BOX(center_wrap), brand_box);

    /* ─── 2. GRILLE MODERNE DES 4 MODULES (2x2) ─── */
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 16);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 16);
    gtk_grid_set_row_homogeneous(GTK_GRID(grid), TRUE);
    gtk_grid_set_column_homogeneous(GTK_GRID(grid), TRUE);

    /* Module 1 : Tableaux (Arrays) */
    GtkWidget *c_arrays = creer_carte_module(
        stack, 0, "assets/icon_tableaux.svg", "icon-blue",
        STR_HOME_MOD_ARRAY_TITLE, STR_HOME_MOD_ARRAY_DESC,
        STR_HOME_BADGE_TP1, "badge-green",
        "tableaux"
    );
    gtk_grid_attach(GTK_GRID(grid), c_arrays, 0, 0, 1, 1);

    /* Module 2 : Listes Chaînées (Linked Lists) */
    GtkWidget *c_lists = creer_carte_module(
        stack, 1, "assets/icon_listes.svg", "icon-purple",
        STR_HOME_MOD_LIST_TITLE, STR_HOME_MOD_LIST_DESC,
        STR_HOME_BADGE_TP2, "badge-green",
        "listes"
    );
    gtk_grid_attach(GTK_GRID(grid), c_lists, 1, 0, 1, 1);

    /* Module 3 : Arbres (Trees) */
    GtkWidget *c_trees = creer_carte_module(
        stack, 2, "assets/icon_arbres.svg", "icon-green",
        STR_HOME_MOD_TREE_TITLE, STR_HOME_MOD_TREE_DESC,
        STR_HOME_BADGE_TP3, "badge-green",
        "arbres"
    );
    gtk_grid_attach(GTK_GRID(grid), c_trees, 0, 1, 1, 1);

    /* Module 4 : Graphes (Graphs) */
    GtkWidget *c_graphs = creer_carte_module(
        stack, 3, "assets/icon_graphes.svg", "icon-cyan",
        STR_HOME_MOD_GRAPH_TITLE, STR_HOME_MOD_GRAPH_DESC,
        STR_HOME_BADGE_TP4, "badge-green",
        "graphes"
    );
    gtk_grid_attach(GTK_GRID(grid), c_graphs, 1, 1, 1, 1);

    gtk_box_append(GTK_BOX(center_wrap), grid);

    /* ─── 3. ACTIONS GLOBALES EN BAS (INFOS & QUITTER) ─── */
    GtkWidget *bottom_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 14);
    gtk_widget_set_halign(bottom_box, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_top(bottom_box, 32);

    btn_home_infos = gtk_button_new_with_label(t(STR_HOME_BTN_INFOS));
    gtk_widget_add_css_class(btn_home_infos, "home-btn-secondary");
    gtk_widget_add_css_class(btn_home_infos, "home-btn-infos");
    g_signal_connect(btn_home_infos, "clicked", G_CALLBACK(on_infos_clicked), NULL);

    btn_home_quit = gtk_button_new();
    gtk_widget_add_css_class(btn_home_quit, "home-btn-secondary");
    gtk_widget_add_css_class(btn_home_quit, "home-btn-quit");
    GtkWidget *hq_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_valign(hq_box, GTK_ALIGN_CENTER);
    GtkWidget *hq_icon = gtk_picture_new_for_filename("assets/icon_quit.svg");
    gtk_widget_set_size_request(hq_icon, 16, 16);
    gtk_picture_set_can_shrink(GTK_PICTURE(hq_icon), TRUE);
    gtk_widget_set_valign(hq_icon, GTK_ALIGN_CENTER);
    lbl_home_quit = gtk_label_new(t(STR_BTN_QUIT));
    gtk_widget_set_valign(lbl_home_quit, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(hq_box), hq_icon);
    gtk_box_append(GTK_BOX(hq_box), lbl_home_quit);
    gtk_button_set_child(GTK_BUTTON(btn_home_quit), hq_box);
    g_signal_connect(btn_home_quit, "clicked", G_CALLBACK(on_app_quit_action), NULL);

    gtk_box_append(GTK_BOX(bottom_box), btn_home_infos);
    gtk_box_append(GTK_BOX(bottom_box), btn_home_quit);
    gtk_box_append(GTK_BOX(center_wrap), bottom_box);

    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), center_wrap);
    return scrolled;
}

/* Écran d'attente / aperçu propre pour les modules TP2 & TP3 */
GtkWidget* gui_accueil_creer_vue_attente(GtkStack *stack, const char *module_id) {
    GtkWidget *scrolled = gtk_scrolled_window_new();
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);

    GtkWidget *box_center = gtk_box_new(GTK_ORIENTATION_VERTICAL, 16);
    gtk_widget_set_halign(box_center, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(box_center, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_top(box_center, 60);
    gtk_widget_set_margin_bottom(box_center, 60);
    gtk_widget_set_size_request(box_center, 620, -1);

    GtkWidget *card = gtk_box_new(GTK_ORIENTATION_VERTICAL, 14);
    gtk_widget_add_css_class(card, "wip-module-card");

    /* Icône & Titre */
    const char *icon = "🚀";
    const char *title = t(STR_MODULE_WIP_TITLE);
    if (strcmp(module_id, "listes") == 0) {
        icon = "🔗";
        title = t(STR_HOME_MOD_LIST_TITLE);
    } else if (strcmp(module_id, "arbres") == 0) {
        icon = "🌳";
        title = t(STR_HOME_MOD_TREE_TITLE);
    } else if (strcmp(module_id, "graphes") == 0) {
        icon = "🕸️";
        title = t(STR_HOME_MOD_GRAPH_TITLE);
    }

    GtkWidget *lbl_icon = gtk_label_new(icon);
    gtk_widget_add_css_class(lbl_icon, "wip-icon");
    gtk_widget_set_halign(lbl_icon, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(card), lbl_icon);

    GtkWidget *lbl_title = gtk_label_new(title);
    gtk_widget_add_css_class(lbl_title, "wip-title");
    gtk_widget_set_halign(lbl_title, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(card), lbl_title);

    GtkWidget *lbl_badge = gtk_label_new(t(STR_MODULE_WIP_BADGE));
    gtk_widget_add_css_class(lbl_badge, "wip-badge");
    gtk_widget_set_halign(lbl_badge, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(card), lbl_badge);

    GtkWidget *lbl_desc = gtk_label_new(t(STR_MODULE_WIP_DESC));
    gtk_widget_add_css_class(lbl_desc, "wip-desc");
    gtk_widget_set_halign(lbl_desc, GTK_ALIGN_CENTER);
    gtk_label_set_wrap(GTK_LABEL(lbl_desc), TRUE);
    gtk_box_append(GTK_BOX(card), lbl_desc);

    /* Bouton retour */
    GtkWidget *btn_back = gtk_button_new_with_label(t(STR_MODULE_BACK));
    gtk_widget_add_css_class(btn_back, "btn-action");
    gtk_widget_add_css_class(btn_back, "btn-wip-back");
    gtk_widget_set_halign(btn_back, GTK_ALIGN_CENTER);
    gtk_widget_set_margin_top(btn_back, 10);

    NavTarget *nt = g_new0(NavTarget, 1);
    nt->stack = stack;
    nt->target = "accueil";
    g_signal_connect_data(btn_back, "clicked", G_CALLBACK(on_nav_card_clicked), nt, free_nav_target, 0);

    gtk_box_append(GTK_BOX(card), btn_back);
    gtk_box_append(GTK_BOX(box_center), card);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), box_center);

    return scrolled;
}

/* Mise à jour dynamique de tous les textes de l'accueil */
void gui_accueil_actualiser_langue(void) {
    if (lbl_home_subtitle) {
        gtk_label_set_text(GTK_LABEL(lbl_home_subtitle), t(STR_HOME_SUBTITLE));
    }
    StringId titles[4] = {
        STR_HOME_MOD_ARRAY_TITLE, STR_HOME_MOD_LIST_TITLE,
        STR_HOME_MOD_TREE_TITLE, STR_HOME_MOD_GRAPH_TITLE
    };
    StringId descs[4] = {
        STR_HOME_MOD_ARRAY_DESC, STR_HOME_MOD_LIST_DESC,
        STR_HOME_MOD_TREE_DESC, STR_HOME_MOD_GRAPH_DESC
    };
    StringId badges[4] = {
        STR_HOME_BADGE_TP1, STR_HOME_BADGE_TP2,
        STR_HOME_BADGE_TP3, STR_HOME_BADGE_TP4
    };
    for (int i = 0; i < 4; ++i) {
        if (lbl_card_titles[i]) gtk_label_set_text(GTK_LABEL(lbl_card_titles[i]), t(titles[i]));
        if (lbl_card_descs[i])  gtk_label_set_text(GTK_LABEL(lbl_card_descs[i]),  t(descs[i]));
        if (lbl_card_actions[i])gtk_label_set_text(GTK_LABEL(lbl_card_actions[i]), t(STR_HOME_CARD_OPEN));
        if (lbl_card_badges[i]) gtk_label_set_text(GTK_LABEL(lbl_card_badges[i]), t(badges[i]));
    }
    if (btn_home_infos) {
        gtk_button_set_label(GTK_BUTTON(btn_home_infos), t(STR_HOME_BTN_INFOS));
    }
    if (lbl_home_quit) {
        gtk_label_set_text(GTK_LABEL(lbl_home_quit), t(STR_BTN_QUIT));
    }
}
