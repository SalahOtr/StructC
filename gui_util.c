#include "gui_util.h"
#include <ctype.h>
#include <stdio.h>

const char* gui_util_strip_section_prefix(const char *title) {
    if (!title) return "";
    const unsigned char *p = (const unsigned char *)title;
    while (*p && isspace(*p)) p++;
    if (isdigit(*p)) {
        const unsigned char *q = p;
        while (*q && isdigit(*q)) q++;
        if (*q == '.' || *q == '-' || *q == ')' || isspace(*q)) {
            if (*q == '.' || *q == '-' || *q == ')') q++;
            while (*q && isspace(*q)) q++;
            return (const char *)q;
        }
    }
    return title;
}

void gui_util_format_section_title(char *buf, size_t sz, int number, const char *title) {
    if (!buf || sz == 0) return;
    const char *clean = gui_util_strip_section_prefix(title);
    if (number > 0) {
        snprintf(buf, sz, "%02d  %s", number, clean);
    } else {
        snprintf(buf, sz, "%s", clean);
    }
}

GtkWidget* gui_util_create_section_header(int number, const char *title) {
    char buf[256];
    gui_util_format_section_title(buf, sizeof(buf), number, title);
    GtkWidget *lbl = gtk_label_new(buf);
    gtk_widget_add_css_class(lbl, "section-header");
    gtk_widget_set_halign(lbl, GTK_ALIGN_START);
    return lbl;
}

void gui_util_update_section_header(GtkWidget *label, int number, const char *title) {
    if (!label) return;
    char buf[256];
    gui_util_format_section_title(buf, sizeof(buf), number, title);
    gtk_label_set_text(GTK_LABEL(label), buf);
}
