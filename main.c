/*
 * main.c — StructC : point d'entrée de l'application (macOS / Modern Native UI)
 *
 * Spécifications de la barre de titre :
 * - Top-Gauche : Options (Mode Sombre/Clair, Langue FR|EN|AR, Bouton Aide ⓘ)
 * - Centre : Logo StructC officiel + Nom « StructC » + Sous-titre « ALGORITHMS & DATA STRUCTURES »
 * - Top-Droite : Contrôles de fenêtre (Réduire —, Agrandir ⤢, Fermer ✕)
 * - Zéro Fil d'Ariane pour un espace épuré
 */

#include <gtk/gtk.h>
#include "donnees.h"
#include "gui_trilab.h"
#include "gui_accueil.h"
#include "gui_listes.h"
#include "gui_arbres.h"
#include "gui_graphes.h"
#include "i18n.h"

static GtkWidget *btn_theme = NULL;
static GtkWidget *btn_aide = NULL;
static GtkWidget *btn_quitter = NULL;
static GtkWidget *lbl_quitter = NULL;
static GtkWidget *btn_retour_accueil = NULL;
static GtkWidget *window_main = NULL;
static GtkWidget *header_bar = NULL;
static GtkStack *main_stack = NULL;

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

static void update_header_texts(void) {
    if (btn_theme) {
        if (gui_trilab_get_theme()) {
            set_btn_symbolic_icon_text(btn_theme, "weather-clear-symbolic", "[*]", t(STR_THEME_LIGHT));
        } else {
            set_btn_symbolic_icon_text(btn_theme, "weather-clear-night-symbolic", "[D]", t(STR_THEME_DARK));
        }
    }
    if (btn_aide) {
        set_btn_symbolic_icon_text(btn_aide, "help-about-symbolic", "(i)", t(STR_HELP_BTN));
    }
    if (lbl_quitter) {
        gtk_label_set_text(GTK_LABEL(lbl_quitter), t(STR_BTN_QUIT));
    }
    if (btn_retour_accueil) {
        gtk_button_set_label(GTK_BUTTON(btn_retour_accueil), t(STR_NAV_HOME));
    }
    gui_accueil_actualiser_langue();
    gui_listes_actualiser_langue();
    gui_arbres_actualiser_langue();
    gui_graphes_actualiser_langue();
}

/* ─── Navigation : Détection de changement de vue ─── */
static void on_stack_child_changed(GObject *gobject, GParamSpec *pspec, gpointer user_data) {
    (void)pspec; (void)user_data;
    const char *name = gtk_stack_get_visible_child_name(GTK_STACK(gobject));
    if (btn_retour_accueil && name) {
        gtk_widget_set_visible(btn_retour_accueil, strcmp(name, "accueil") != 0);
    }
}

static void on_back_to_home_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    if (main_stack) {
        gtk_stack_set_visible_child_name(main_stack, "accueil");
    }
}

/* ─── Chargement du CSS ─── */
static void charger_css(void) {
    GtkCssProvider *prov = gtk_css_provider_new();
    GFile *f = g_file_new_for_path("style.css");
    gtk_css_provider_load_from_file(prov, f);
    g_object_unref(f);

    GdkDisplay *disp = gdk_display_get_default();
    if (disp) {
        gtk_style_context_add_provider_for_display(
            disp,
            GTK_STYLE_PROVIDER(prov),
            GTK_STYLE_PROVIDER_PRIORITY_USER);
    }
    g_object_unref(prov);
}

static void apply_theme_settings(gboolean is_dark) {
    GtkSettings *settings = gtk_settings_get_default();
    if (settings) {
        g_object_set(settings, "gtk-application-prefer-dark-theme", is_dark, NULL);
    }
    if (window_main) {
        if (is_dark) gtk_widget_add_css_class(window_main, "theme-dark");
        else gtk_widget_remove_css_class(window_main, "theme-dark");
    }
    if (header_bar) {
        if (is_dark) gtk_widget_add_css_class(header_bar, "theme-dark");
        else gtk_widget_remove_css_class(header_bar, "theme-dark");
    }
}

/* ─── Bascule Mode Clair / Sombre ─── */
static void on_theme_toggle_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    gui_trilab_toggle_theme();

    apply_theme_settings(gui_trilab_get_theme() ? TRUE : FALSE);
    gui_listes_actualiser_theme();
    gui_arbres_actualiser_theme();
    gui_graphes_actualiser_theme();
    update_header_texts();
}

/* ─── Changement de langue ─── */
static void on_lang_changed(GObject *o, GParamSpec *p, gpointer d) {
    (void)p; (void)d;
    GtkDropDown *dd = GTK_DROP_DOWN(o);
    guint sel = gtk_drop_down_get_selected(dd);
    if (sel < NB_LANGS) {
        LangId lang = (LangId)sel;
        GtkTextDirection dir = (lang == LANG_AR) ? GTK_TEXT_DIR_RTL : GTK_TEXT_DIR_LTR;
        gtk_widget_set_default_direction(dir);
        if (window_main) {
            gtk_widget_set_direction(window_main, dir);
            gtk_widget_queue_resize(window_main);
        }
        gui_trilab_changer_langue(lang);
        update_header_texts();
    }
}

/* ─── Clic sur le bouton d'aide ─── */
static void on_help_clicked(GtkButton *b, gpointer d) {
    (void)b; (void)d;
    gui_trilab_afficher_aide(GTK_WINDOW(window_main));
}

/* ─── Contrôles de fenêtre (Top-Droite) ─── */
static gboolean on_win_close_request(GtkWindow *win, gpointer d) {
    (void)win; (void)d;
    gui_trilab_stop_for_close();
    return FALSE; /* Laisser GTK fermer la fenêtre */
}

static void on_win_close(GtkButton *b, gpointer d) {
    (void)b;
    gui_trilab_stop_for_close();
    GtkWindow *win = GTK_WINDOW(d);
    if (win) gtk_window_close(win);
    GApplication *app = g_application_get_default();
    if (app) g_application_quit(app);
}

static void on_win_minimize(GtkButton *b, gpointer d) {
    (void)b;
    GtkWindow *win = GTK_WINDOW(d);
    gtk_window_minimize(win);
}

static void on_win_maximize(GtkButton *b, gpointer d) {
    (void)b;
    GtkWindow *win = GTK_WINDOW(d);
    if (gtk_window_is_maximized(win)) {
        gtk_window_unmaximize(win);
    } else {
        gtk_window_maximize(win);
    }
}

/* ─── Activation de l'application ─── */
static void app_activate(GtkApplication *app, gpointer user_data) {
    (void)user_data;

    charger_css();
    gtk_widget_set_default_direction((i18n_get_lang() == LANG_AR) ? GTK_TEXT_DIR_RTL : GTK_TEXT_DIR_LTR);

    window_main = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(window_main), "StructC");
    gtk_window_set_default_size(GTK_WINDOW(window_main), 1360, 780);
    g_signal_connect(window_main, "close-request", G_CALLBACK(on_win_close_request), NULL);

    /* ── HeaderBar personnalisée ── */
    GtkWidget *header = gtk_header_bar_new();
    header_bar = header;
    gtk_header_bar_set_show_title_buttons(GTK_HEADER_BAR(header), FALSE);
    apply_theme_settings(gui_trilab_get_theme() ? TRUE : FALSE);

    /* 1. TOP-GAUCHE : Options (Retour Accueil, Thème, Langue, Aide, Quitter) */
    GtkWidget *left_options_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_add_css_class(left_options_box, "options-box");

    btn_retour_accueil = gtk_button_new_with_label(t(STR_NAV_HOME));
    gtk_widget_add_css_class(btn_retour_accueil, "btn-nav-home");
    gtk_widget_set_visible(btn_retour_accueil, FALSE);
    gtk_widget_set_valign(btn_retour_accueil, GTK_ALIGN_CENTER);
    g_signal_connect(btn_retour_accueil, "clicked", G_CALLBACK(on_back_to_home_clicked), NULL);

    btn_theme = gtk_button_new();
    gtk_widget_add_css_class(btn_theme, "btn-option");
    gtk_widget_set_valign(btn_theme, GTK_ALIGN_CENTER);
    g_signal_connect(btn_theme, "clicked", G_CALLBACK(on_theme_toggle_clicked), NULL);

    const char *lang_items[] = { "FR", "EN", "AR", NULL };
    GtkDropDown *dd_lang = GTK_DROP_DOWN(gtk_drop_down_new(G_LIST_MODEL(gtk_string_list_new(lang_items)), NULL));
    gtk_widget_add_css_class(GTK_WIDGET(dd_lang), "lang-dropdown");
    gtk_widget_set_valign(GTK_WIDGET(dd_lang), GTK_ALIGN_CENTER);
    gtk_drop_down_set_selected(dd_lang, (guint)i18n_get_lang());
    g_signal_connect(dd_lang, "notify::selected", G_CALLBACK(on_lang_changed), NULL);

    btn_aide = gtk_button_new();
    gtk_widget_add_css_class(btn_aide, "btn-option");
    gtk_widget_set_valign(btn_aide, GTK_ALIGN_CENTER);
    g_signal_connect(btn_aide, "clicked", G_CALLBACK(on_help_clicked), NULL);

    btn_quitter = gtk_button_new();
    gtk_widget_add_css_class(btn_quitter, "btn-option");
    gtk_widget_add_css_class(btn_quitter, "btn-quitter-hdr");
    gtk_widget_set_valign(btn_quitter, GTK_ALIGN_CENTER);

    GtkWidget *q_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_valign(q_box, GTK_ALIGN_CENTER);
    GtkWidget *q_icon = gtk_picture_new_for_filename("assets/icon_quit.svg");
    gtk_widget_set_size_request(q_icon, 13, 13);
    gtk_picture_set_can_shrink(GTK_PICTURE(q_icon), TRUE);
    gtk_widget_set_valign(q_icon, GTK_ALIGN_CENTER);
    lbl_quitter = gtk_label_new(t(STR_BTN_QUIT));
    gtk_widget_set_valign(lbl_quitter, GTK_ALIGN_CENTER);
    gtk_box_append(GTK_BOX(q_box), q_icon);
    gtk_box_append(GTK_BOX(q_box), lbl_quitter);
    gtk_button_set_child(GTK_BUTTON(btn_quitter), q_box);
    g_signal_connect_swapped(btn_quitter, "clicked", G_CALLBACK(on_win_close), window_main);

    gtk_box_append(GTK_BOX(left_options_box), btn_retour_accueil);
    gtk_box_append(GTK_BOX(left_options_box), btn_theme);
    gtk_box_append(GTK_BOX(left_options_box), GTK_WIDGET(dd_lang));
    gtk_box_append(GTK_BOX(left_options_box), btn_aide);
    gtk_box_append(GTK_BOX(left_options_box), btn_quitter);
    gtk_header_bar_pack_start(GTK_HEADER_BAR(header), left_options_box);

    /* 2. CENTRE : Logo StructC rigoureusement contraint (GtkImage 22x22 px) + Nom "StructC" (espacement 6px) */
    GtkWidget *center_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_widget_set_halign(center_box, GTK_ALIGN_CENTER);
    gtk_widget_set_valign(center_box, GTK_ALIGN_CENTER);

    GtkWidget *logo_pic = gtk_image_new_from_file("assets/logo_sc.svg");
    gtk_image_set_pixel_size(GTK_IMAGE(logo_pic), 22);
    gtk_widget_set_size_request(logo_pic, 22, 22);
    gtk_widget_set_valign(logo_pic, GTK_ALIGN_CENTER);
    gtk_widget_set_halign(logo_pic, GTK_ALIGN_CENTER);
    gtk_widget_add_css_class(logo_pic, "app-logo-pic");

    GtkWidget *lbl_name = gtk_label_new("StructC");
    gtk_widget_add_css_class(lbl_name, "app-name");
    gtk_widget_set_valign(lbl_name, GTK_ALIGN_CENTER);

    gtk_box_append(GTK_BOX(center_box), logo_pic);
    gtk_box_append(GTK_BOX(center_box), lbl_name);

    gtk_header_bar_set_title_widget(GTK_HEADER_BAR(header), center_box);

    /* 3. TOP-DROITE : Boutons de gestion de fenêtre (Réduire, Agrandir, Fermer) */
    GtkWidget *right_win_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 3);
    gtk_widget_add_css_class(right_win_box, "win-ctrl-box");

    GtkWidget *btn_min = gtk_button_new_with_label("—");
    gtk_widget_add_css_class(btn_min, "win-btn");
    gtk_widget_set_valign(btn_min, GTK_ALIGN_CENTER);
    g_signal_connect(btn_min, "clicked", G_CALLBACK(on_win_minimize), window_main);

    GtkWidget *btn_max = gtk_button_new_with_label("⤢");
    gtk_widget_add_css_class(btn_max, "win-btn");
    gtk_widget_set_valign(btn_max, GTK_ALIGN_CENTER);
    g_signal_connect(btn_max, "clicked", G_CALLBACK(on_win_maximize), window_main);

    GtkWidget *btn_close = gtk_button_new_with_label("✕");
    gtk_widget_add_css_class(btn_close, "win-btn");
    gtk_widget_add_css_class(btn_close, "win-btn-close");
    gtk_widget_set_valign(btn_close, GTK_ALIGN_CENTER);
    g_signal_connect(btn_close, "clicked", G_CALLBACK(on_win_close), window_main);

    gtk_box_append(GTK_BOX(right_win_box), btn_min);
    gtk_box_append(GTK_BOX(right_win_box), btn_max);
    gtk_box_append(GTK_BOX(right_win_box), btn_close);
    gtk_header_bar_pack_end(GTK_HEADER_BAR(header), right_win_box);

    gtk_window_set_titlebar(GTK_WINDOW(window_main), header);

    /* ── GtkStack de Navigation Centrale (Fenêtre Unique Apple macOS) ── */
    main_stack = GTK_STACK(gtk_stack_new());
    gtk_stack_set_transition_type(main_stack, GTK_STACK_TRANSITION_TYPE_SLIDE_LEFT_RIGHT);
    gtk_stack_set_transition_duration(main_stack, 250);

    /* 1. Page d'Accueil Moderne */
    GtkWidget *vue_accueil = gui_accueil_creer_vue(main_stack);
    gtk_stack_add_named(main_stack, vue_accueil, "accueil");

    /* 2. Module Tableaux (Arrays & Algorithmes de Tri TP1) */
    GtkWidget *vue_tableaux = gui_trilab_creer_contenu();
    gtk_stack_add_named(main_stack, vue_tableaux, "tableaux");

    /* 3. Module Listes Chaînées (Module Graphique & Animé TP2) */
    GtkWidget *vue_listes = gui_listes_creer_vue();
    gtk_stack_add_named(main_stack, vue_listes, "listes");

    /* 4. Module Arbres Binaires (ABR interactif) */
    GtkWidget *vue_arbres = gui_arbres_creer_vue();
    gtk_stack_add_named(main_stack, vue_arbres, "arbres");

    /* 5. Module Graphes (Interactif) */
    GtkWidget *vue_graphes = gui_graphes_creer_vue();
    gtk_stack_add_named(main_stack, vue_graphes, "graphes");

    g_signal_connect(main_stack, "notify::visible-child-name", G_CALLBACK(on_stack_child_changed), NULL);

    /* Démarrage sur la Page d'Accueil par défaut */
    gtk_stack_set_visible_child_name(main_stack, "accueil");

    gtk_window_set_child(GTK_WINDOW(window_main), GTK_WIDGET(main_stack));
    update_header_texts();
    gtk_window_present(GTK_WINDOW(window_main));
}

/* ─── Point d'entrée C ─── */
int main(int argc, char **argv) {
    donnees_init();

    GtkApplication *app = gtk_application_new(
        "ma.ac.uh2c.fst.structc", G_APPLICATION_NON_UNIQUE);
    g_signal_connect(app, "activate", G_CALLBACK(app_activate), NULL);

    int status = g_application_run(G_APPLICATION(app), argc, argv);

    gui_trilab_cleanup();
    gui_listes_cleanup();
    gui_arbres_cleanup();
    gui_graphes_cleanup();
    g_object_unref(app);
    donnees_cleanup();

    return status;
}
