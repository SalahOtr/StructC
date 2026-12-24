#ifndef GUI_ARBRES_H
#define GUI_ARBRES_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

GtkWidget* gui_arbres_creer_vue(void);
void gui_arbres_actualiser_langue(void);
void gui_arbres_actualiser_theme(void);
void gui_arbres_cleanup(void);

#ifdef __cplusplus
}
#endif

#endif /* GUI_ARBRES_H */
