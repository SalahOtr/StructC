#ifndef GUI_COMPARAISON_H
#define GUI_COMPARAISON_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Crée la vue de la Fenêtre 4 (Comparaison des performances) */
GtkWidget* gui_comparaison_creer_vue(void);

/* Rafraîchit le tableau des résultats comparatifs */
void gui_comparaison_rafraichir(void);

#ifdef __cplusplus
}
#endif

#endif /* GUI_COMPARAISON_H */
