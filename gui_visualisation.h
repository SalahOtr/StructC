#ifndef GUI_VISUALISATION_H
#define GUI_VISUALISATION_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Crée la vue de la Fenêtre 5 (Visualisation graphique Cairo) */
GtkWidget* gui_visualisation_creer_vue(void);

/* Rafraîchit et redessine la zone graphique */
void gui_visualisation_rafraichir(void);

#ifdef __cplusplus
}
#endif

#endif /* GUI_VISUALISATION_H */
