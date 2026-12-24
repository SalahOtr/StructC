#ifndef EXPORT_H
#define EXPORT_H

#include <cairo.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Sauvegarde des résultats au format CSV
 * Retourne 1 en cas de succès, 0 en cas d'erreur
 */
int export_resultats_csv(const char *filepath);

/*
 * Sauvegarde d'une surface Cairo au format image PNG
 * Retourne 1 en cas de succès, 0 en cas d'erreur
 */
int export_cairo_png(cairo_surface_t *surface, const char *filepath);

#ifdef __cplusplus
}
#endif

#endif /* EXPORT_H */
