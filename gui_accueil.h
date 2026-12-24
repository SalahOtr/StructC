#ifndef GUI_ACCUEIL_H
#define GUI_ACCUEIL_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Crée et retourne la vue moderne de la Page d'Accueil (Style Apple macOS)
 * stack : référence vers le GtkStack principal pour la navigation fluide
 */
GtkWidget* gui_accueil_creer_vue(GtkStack *stack);

/*
 * Crée un écran d'attente / aperçu propre et élégant pour les modules TP2 & TP3
 * (Listes chaînées, Arbres, Graphes)
 */
GtkWidget* gui_accueil_creer_vue_attente(GtkStack *stack, const char *module_id);

/*
 * Met à jour dynamiquement tous les textes et cartes de la Page d'Accueil
 * lors d'un changement de langue (FR, EN, AR)
 */
void gui_accueil_actualiser_langue(void);

#ifdef __cplusplus
}
#endif

#endif /* GUI_ACCUEIL_H */
