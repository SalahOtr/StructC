#ifndef GUI_UTIL_H
#define GUI_UTIL_H

#include <gtk/gtk.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Supprime un éventuel préfixe numérique existant ("01  ", "2. ", etc.) */
const char* gui_util_strip_section_prefix(const char *title);

/* Formate un titre de section numéroté automatiquement : "01  TITRE" */
void gui_util_format_section_title(char *buf, size_t sz, int number, const char *title);

/* Crée un GtkLabel de titre de section (.section-header) numéroté */
GtkWidget* gui_util_create_section_header(int number, const char *title);

/* Met à jour dynamiquement un titre de section (changement de langue) */
void gui_util_update_section_header(GtkWidget *label, int number, const char *title);

#ifdef __cplusplus
}
#endif

#endif /* GUI_UTIL_H */
