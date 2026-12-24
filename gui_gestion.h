#ifndef GUI_GESTION_H
#define GUI_GESTION_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Crée la vue de la Fenêtre 2 (Gestion des tableaux) */
GtkWidget* gui_gestion_creer_vue(void);

/* Rafraîchit l'affichage de l'aperçu si les données changent de l'extérieur */
void gui_gestion_rafraichir(void);

#ifdef __cplusplus
}
#endif

#endif /* GUI_GESTION_H */
