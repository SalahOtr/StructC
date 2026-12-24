#ifndef GUI_LISTES_H
#define GUI_LISTES_H

#include <gtk/gtk.h>
#include "listes.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Crée et retourne la vue complète et interactive du module « Listes Chaînées » */
GtkWidget* gui_listes_creer_vue(void);

/* Actualise tous les textes et menus lors du changement de langue (FR, EN, AR) */
void gui_listes_actualiser_langue(void);

/* Actualise les couleurs du canvas lors du basculement Clair / Sombre */
void gui_listes_actualiser_theme(void);

/* Libère les ressources du module Listes à la fermeture */
void gui_listes_cleanup(void);

#ifdef __cplusplus
}
#endif

#endif /* GUI_LISTES_H */

