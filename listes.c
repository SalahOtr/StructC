/*
 * listes.c — Logique algorithmique pure des listes chaînées (StructC)
 *
 * Types supportés :
 * - Simplement chaînée (Singly Linked List)
 * - Doublement chaînée (Doubly Linked List)
 * - Circulaire (Circular Linked List)
 */

#include "listes.h"
#include "validation.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* Crée une nouvelle liste vide */
Liste* liste_creer(TypeListe type) {
    Liste *l = (Liste *)malloc(sizeof(Liste));
    if (!l) return NULL;
    l->head = NULL;
    l->tail = NULL;
    l->n = 0;
    l->type = type;
    return l;
}

/* Vide complètement la liste et libère chaque nœud */
void liste_vider(Liste *l) {
    if (!l || l->n == 0 || !l->head) {
        if (l) {
            l->head = NULL;
            l->tail = NULL;
            l->n = 0;
        }
        return;
    }

    Noeud *curr = l->head;
    size_t count = l->n;
    for (size_t i = 0; i < count && curr != NULL; ++i) {
        Noeud *next = curr->next;
        free(curr);
        curr = next;
    }

    l->head = NULL;
    l->tail = NULL;
    l->n = 0;
}

/* Détruit et libère la liste */
void liste_detruire(Liste *l) {
    if (!l) return;
    liste_vider(l);
    free(l);
}

/* Convertit la liste existante vers un nouveau type de structure */
int liste_changer_type(Liste *l, TypeListe new_type) {
    if (!l) return 0;
    if (l->type == new_type) return 1;

    l->type = new_type;
    if (l->n == 0 || !l->head) return 1;

    /* Réinitialisation propre des pointeurs selon le nouveau type */
    if (new_type == LISTE_SIMPLEMENT_CHAINEE) {
        Noeud *curr = l->head;
        for (size_t i = 0; i < l->n; ++i) {
            curr->prev = NULL;
            if (i == l->n - 1) {
                curr->next = NULL;
                l->tail = curr;
            }
            curr = curr->next;
        }
    } else if (new_type == LISTE_DOUBLEMENT_CHAINEE) {
        Noeud *prev = NULL;
        Noeud *curr = l->head;
        for (size_t i = 0; i < l->n; ++i) {
            curr->prev = prev;
            if (i == l->n - 1) {
                curr->next = NULL;
                l->tail = curr;
            }
            prev = curr;
            curr = curr->next;
        }
    } else if (new_type == LISTE_CIRCULAIRE) {
        Noeud *curr = l->head;
        for (size_t i = 0; i < l->n; ++i) {
            curr->prev = NULL;
            if (i == l->n - 1) {
                curr->next = l->head; /* Boucle circulaire vers la tête */
                l->tail = curr;
            }
            curr = curr->next;
        }
    }
    return 1;
}

/* Crée un nouveau nœud isolé */
static Noeud* creer_noeud(int val) {
    Noeud *noeud = (Noeud *)malloc(sizeof(Noeud));
    if (!noeud) return NULL;
    noeud->val = val;
    noeud->next = NULL;
    noeud->prev = NULL;
    return noeud;
}

/* Insertion en tête (O(1)) */
int liste_inserer_debut(Liste *l, int val) {
    if (!l) return 0;

    Noeud *nouveau = creer_noeud(val);
    if (!nouveau) return 0;

    if (l->n == 0) {
        l->head = nouveau;
        l->tail = nouveau;
        if (l->type == LISTE_CIRCULAIRE) {
            nouveau->next = nouveau;
        }
    } else {
        nouveau->next = l->head;
        if (l->type == LISTE_DOUBLEMENT_CHAINEE) {
            l->head->prev = nouveau;
        } else if (l->type == LISTE_CIRCULAIRE) {
            l->tail->next = nouveau;
        }
        l->head = nouveau;
    }
    l->n++;
    return 1;
}

/* Insertion en fin (O(1)) */
int liste_inserer_fin(Liste *l, int val) {
    if (!l) return 0;
    if (l->n == 0) return liste_inserer_debut(l, val);

    Noeud *nouveau = creer_noeud(val);
    if (!nouveau) return 0;

    if (l->type == LISTE_DOUBLEMENT_CHAINEE) {
        nouveau->prev = l->tail;
        l->tail->next = nouveau;
        l->tail = nouveau;
    } else if (l->type == LISTE_CIRCULAIRE) {
        l->tail->next = nouveau;
        nouveau->next = l->head;
        l->tail = nouveau;
    } else {
        l->tail->next = nouveau;
        l->tail = nouveau;
    }
    l->n++;
    return 1;
}

/* Insertion à un index k donné (0 <= index <= n) */
int liste_inserer_index(Liste *l, int val, size_t index) {
    if (!l || index > l->n) return 0;
    if (index == 0) return liste_inserer_debut(l, val);
    if (index == l->n) return liste_inserer_fin(l, val);

    Noeud *nouveau = creer_noeud(val);
    if (!nouveau) return 0;

    Noeud *prev = l->head;
    for (size_t i = 0; i < index - 1; ++i) {
        prev = prev->next;
    }

    nouveau->next = prev->next;
    if (l->type == LISTE_DOUBLEMENT_CHAINEE) {
        nouveau->prev = prev;
        if (prev->next) {
            prev->next->prev = nouveau;
        }
    }
    prev->next = nouveau;
    l->n++;
    return 1;
}

/* Suppression en tête (O(1)) */
int liste_supprimer_debut(Liste *l, int *val_supprimee) {
    if (!l || l->n == 0 || !l->head) return 0;

    Noeud *a_supprimer = l->head;
    if (val_supprimee) *val_supprimee = a_supprimer->val;

    if (l->n == 1) {
        l->head = NULL;
        l->tail = NULL;
    } else {
        l->head = a_supprimer->next;
        if (l->type == LISTE_DOUBLEMENT_CHAINEE) {
            l->head->prev = NULL;
        } else if (l->type == LISTE_CIRCULAIRE) {
            l->tail->next = l->head;
        }
    }

    free(a_supprimer);
    l->n--;
    return 1;
}

/* Suppression en fin */
int liste_supprimer_fin(Liste *l, int *val_supprimee) {
    if (!l || l->n == 0 || !l->head) return 0;
    if (l->n == 1) return liste_supprimer_debut(l, val_supprimee);

    Noeud *a_supprimer = l->tail;
    if (val_supprimee) *val_supprimee = a_supprimer->val;

    if (l->type == LISTE_DOUBLEMENT_CHAINEE) {
        l->tail = a_supprimer->prev;
        l->tail->next = NULL;
    } else {
        /* Liste simplement chaînée ou circulaire : trouver le nœud avant tail */
        Noeud *curr = l->head;
        for (size_t i = 0; i < l->n - 2; ++i) {
            curr = curr->next;
        }
        l->tail = curr;
        if (l->type == LISTE_CIRCULAIRE) {
            l->tail->next = l->head;
        } else {
            l->tail->next = NULL;
        }
    }

    free(a_supprimer);
    l->n--;
    return 1;
}

/* Suppression à un index donné k (0 <= index < n) */
int liste_supprimer_index(Liste *l, size_t index, int *val_supprimee) {
    if (!l || l->n == 0 || index >= l->n) return 0;
    if (index == 0) return liste_supprimer_debut(l, val_supprimee);
    if (index == l->n - 1) return liste_supprimer_fin(l, val_supprimee);

    Noeud *prev = l->head;
    for (size_t i = 0; i < index - 1; ++i) {
        prev = prev->next;
    }

    Noeud *a_supprimer = prev->next;
    if (val_supprimee) *val_supprimee = a_supprimer->val;

    prev->next = a_supprimer->next;
    if (l->type == LISTE_DOUBLEMENT_CHAINEE && a_supprimer->next) {
        a_supprimer->next->prev = prev;
    }

    free(a_supprimer);
    l->n--;
    return 1;
}

/* Suppression par valeur (première occurrence trouvée) */
int liste_supprimer_valeur(Liste *l, int val, size_t *index_trouve) {
    if (!l || l->n == 0 || !l->head) return 0;

    size_t idx = 0;
    Noeud *curr = l->head;
    while (idx < l->n && curr) {
        if (curr->val == val) {
            if (index_trouve) *index_trouve = idx;
            return liste_supprimer_index(l, idx, NULL);
        }
        curr = curr->next;
        idx++;
    }
    return 0;
}

/* Recherche d'une valeur dans la liste */
int liste_rechercher(const Liste *l, int val, size_t *index_trouve) {
    if (!l || l->n == 0 || !l->head) return 0;

    size_t idx = 0;
    Noeud *curr = l->head;
    while (idx < l->n && curr) {
        if (curr->val == val) {
            if (index_trouve) *index_trouve = idx;
            return 1;
        }
        curr = curr->next;
        idx++;
    }
    return 0;
}

/* Accès au nœud à l'index index */
Noeud* liste_get_noeud(const Liste *l, size_t index) {
    if (!l || index >= l->n) return NULL;

    Noeud *curr = l->head;
    for (size_t i = 0; i < index && curr != NULL; ++i) {
        curr = curr->next;
    }
    return curr;
}

/* Initialise la liste à partir d'une chaîne de valeurs séparées par des virgules ou espaces */
int liste_initialiser_chaine(Liste *l, const char *str_valeurs) {
    if (!l || !str_valeurs) return 0;

    char *copie = strdup(str_valeurs);
    if (!copie) return 0;

    size_t cap = 16;
    size_t count = 0;
    int *vals = (int *)malloc(cap * sizeof(int));
    if (!vals) {
        free(copie);
        return 0;
    }

    char *token = strtok(copie, ",; \t\r\n");
    while (token != NULL) {
        int val = 0;
        if (!val_parse_int(token, &val)) {
            free(vals);
            free(copie);
            return 0;
        }
        if (count >= cap) {
            size_t new_cap = cap * 2;
            int *tmp = (int *)realloc(vals, new_cap * sizeof(int));
            if (!tmp) {
                free(vals);
                free(copie);
                return 0;
            }
            vals = tmp;
            cap = new_cap;
        }
        vals[count++] = val;
        token = strtok(NULL, ",; \t\r\n");
    }

    free(copie);
    if (count == 0) {
        free(vals);
        return 0;
    }

    liste_vider(l);
    for (size_t i = 0; i < count; ++i) {
        if (!liste_inserer_fin(l, vals[i])) {
            liste_vider(l);
            free(vals);
            return 0;
        }
    }
    free(vals);
    return 1;
}

/* Initialise la liste avec un nombre de valeurs aléatoires (ex: 5 à 10 nœuds) */
int liste_initialiser_aleatoire(Liste *l, size_t count) {
    if (!l) return 0;
    liste_vider(l);

    static int seed_init = 0;
    if (!seed_init) {
        srand((unsigned int)time(NULL));
        seed_init = 1;
    }

    if (count == 0) {
        count = 5 + (rand() % 6); /* entre 5 et 10 */
    }

    for (size_t i = 0; i < count; ++i) {
        int v = 1 + (rand() % 99);
        if (!liste_inserer_fin(l, v)) {
            return 0;
        }
    }
    return 1;
}

/* Exporte les valeurs dans un tableau d'entiers alloué dynamiquement */
int* liste_exporter_tableau(const Liste *l, size_t *out_n) {
    if (!l || l->n == 0 || !l->head) {
        if (out_n) *out_n = 0;
        return NULL;
    }

    int *arr = (int *)malloc(l->n * sizeof(int));
    if (!arr) {
        if (out_n) *out_n = 0;
        return NULL;
    }

    Noeud *curr = l->head;
    for (size_t i = 0; i < l->n && curr != NULL; ++i) {
        arr[i] = curr->val;
        curr = curr->next;
    }

    if (out_n) *out_n = l->n;
    return arr;
}

