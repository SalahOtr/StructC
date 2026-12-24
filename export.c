#include "export.h"
#include "donnees.h"
#include <stdio.h>

int export_resultats_csv(const char *filepath) {
    return sauvegarder_resultats_csv(filepath);
}

int export_cairo_png(cairo_surface_t *surface, const char *filepath) {
    if (!surface || !filepath) return 0;
    cairo_status_t status = cairo_surface_write_to_png(surface, filepath);
    return (status == CAIRO_STATUS_SUCCESS) ? 1 : 0;
}
