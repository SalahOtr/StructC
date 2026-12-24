#ifndef GUI_TRILAB_H
#define GUI_TRILAB_H

#include <gtk/gtk.h>
#include "i18n.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Crée l'ensemble du contenu unifié (3 volets coordonnés dans une seule fenêtre) */
GtkWidget* gui_trilab_creer_contenu(void);

/* Changement dynamique complet de la langue active (Français, English, العربية) */
void gui_trilab_changer_langue(LangId lang);

/* Bascule Mode Sombre / Mode Clair */
void gui_trilab_toggle_theme(void);
int  gui_trilab_get_theme(void);

/* Affichage du dialogue / manuel d'aide */
void gui_trilab_afficher_aide(GtkWindow *parent);

/* Rafraîchissements programmatiques */
void gui_trilab_rafraichir_graphique(void);
void gui_trilab_rafraichir_explorateur(void);

/* Arrêt propre des threads et libération des buffers */
void gui_trilab_stop_for_close(void);
void gui_trilab_cleanup(void);

#ifdef __cplusplus
}
#endif

#endif /* GUI_TRILAB_H */
