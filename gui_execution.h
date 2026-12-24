#ifndef GUI_EXECUTION_H
#define GUI_EXECUTION_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Crée la vue de la Fenêtre 3 (Exécution des tris) */
GtkWidget* gui_execution_creer_vue(void);

/* Rafraîchit l'état si le tableau maître a changé */
void gui_execution_rafraichir(void);

#ifdef __cplusplus
}
#endif

#endif /* GUI_EXECUTION_H */
