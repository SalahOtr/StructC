#ifndef LISTES_H
#define LISTES_H

#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LISTE_SIMPLEMENT_CHAINEE = 0,
    LISTE_DOUBLEMENT_CHAINEE = 1,
    LISTE_CIRCULAIRE         = 2
} TypeListe;

typedef struct Noeud {
    int val;
    struct Noeud *next;
    struct Noeud *prev; /* Utilisé pour la liste doublement chaînée, NULL sinon */
} Noeud;

typedef struct {
    Noeud *head;
    Noeud *tail;
    size_t n;
    TypeListe type;
} Liste;

/* Création et destruction */
Liste* liste_creer(TypeListe type);
void   liste_detruire(Liste *l);
void   liste_vider(Liste *l);
int    liste_changer_type(Liste *l, TypeListe new_type);

/* Insertions */
int    liste_inserer_debut(Liste *l, int val);
int    liste_inserer_fin(Liste *l, int val);
int    liste_inserer_index(Liste *l, int val, size_t index);

/* Suppressions */
int    liste_supprimer_debut(Liste *l, int *val_supprimee);
int    liste_supprimer_fin(Liste *l, int *val_supprimee);
int    liste_supprimer_index(Liste *l, size_t index, int *val_supprimee);
int    liste_supprimer_valeur(Liste *l, int val, size_t *index_trouve);

/* Recherche et accès */
int    liste_rechercher(const Liste *l, int val, size_t *index_trouve);
Noeud* liste_get_noeud(const Liste *l, size_t index);

/* Initialisations rapides */
int    liste_initialiser_chaine(Liste *l, const char *str_valeurs);
int    liste_initialiser_aleatoire(Liste *l, size_t count);

/* Export des valeurs dans un tableau dynamique (à libérer avec free) */
int*   liste_exporter_tableau(const Liste *l, size_t *out_n);

#ifdef __cplusplus
}
#endif

#endif /* LISTES_H */

