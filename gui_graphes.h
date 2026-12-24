#ifndef GUI_GRAPHES_H
#define GUI_GRAPHES_H

#include <gtk/gtk.h>

#ifdef __cplusplus
extern "C" {
#endif

GtkWidget* gui_graphes_creer_vue(void);
void gui_graphes_actualiser_langue(void);
void gui_graphes_actualiser_theme(void);
void gui_graphes_cleanup(void);

#ifdef __cplusplus
}
#endif

#endif /* GUI_GRAPHES_H */
