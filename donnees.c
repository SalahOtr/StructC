#include "donnees.h"
#include "validation.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <stdint.h>
#include <pthread.h>

/* Tableau maître unique partagé */
static TableauMaitre master_tab = {
    .data = NULL,
    .n = 0,
    .type = TYPE_INT,
    .ordre = ORDRE_ALEATOIRE,
    .elem_size = sizeof(int)
};

/* Liste dynamique des résultats de benchmarks (protégée par mutex) */
static ResultatMesure *liste_resultats = NULL;
static size_t nb_resultats = 0;
static size_t capacite_resultats = 0;
static pthread_mutex_t resultats_mutex = PTHREAD_MUTEX_INITIALIZER;

/* Fonctions utilitaires d'introspection */
const char* type_to_string(DataType type) {
    switch (type) {
        case TYPE_INT:    return "int";
        case TYPE_FLOAT:  return "float";
        case TYPE_CHAR:   return "char";
        case TYPE_DOUBLE: return "double";
        default:          return "inconnu";
    }
}

const char* ordre_to_string(OrdreType ordre) {
    switch (ordre) {
        case ORDRE_ALEATOIRE:   return "Aléatoire";
        case ORDRE_TRIE:        return "Déjà trié";
        case ORDRE_DECROISSANT: return "Décroissant";
        default:                return "Inconnu";
    }
}

const char* algo_to_string(AlgoType algo) {
    switch (algo) {
        case ALGO_SELECTION: return "Tri par Sélection";
        case ALGO_INSERTION: return "Tri par Insertion";
        case ALGO_BULLES:    return "Tri à Bulles";
        case ALGO_FUSION:    return "Tri Fusion";
        case ALGO_SHELL:     return "Tri Shell";
        case ALGO_RAPIDE:    return "Tri Rapide";
        default:             return "Inconnu";
    }
}

size_t elem_size_for_type(DataType type) {
    switch (type) {
        case TYPE_INT:    return sizeof(int);
        case TYPE_FLOAT:  return sizeof(float);
        case TYPE_CHAR:   return sizeof(char);
        case TYPE_DOUBLE: return sizeof(double);
        default:          return sizeof(int);
    }
}

CompareFunc cmp_func_for_type(DataType type) {
    switch (type) {
        case TYPE_INT:    return cmp_int;
        case TYPE_FLOAT:  return cmp_float;
        case TYPE_CHAR:   return cmp_char;
        case TYPE_DOUBLE: return cmp_double;
        default:          return cmp_int;
    }
}

/* Initialisation et libération */
void donnees_init(void) {
    srand((unsigned int)time(NULL));
    master_tab.data = NULL;
    master_tab.n = 0;
    master_tab.type = TYPE_INT;
    master_tab.ordre = ORDRE_ALEATOIRE;
    master_tab.elem_size = sizeof(int);

    pthread_mutex_lock(&resultats_mutex);
    liste_resultats = NULL;
    nb_resultats = 0;
    capacite_resultats = 0;
    pthread_mutex_unlock(&resultats_mutex);
}

void donnees_cleanup(void) {
    donnees_reinitialiser();
    donnees_effacer_resultats();
}

const TableauMaitre* donnees_get_tableau_maitre(void) {
    return &master_tab;
}

void donnees_reinitialiser(void) {
    if (master_tab.data != NULL) {
        free(master_tab.data);
        master_tab.data = NULL;
    }
    master_tab.n = 0;
}

static inline uint32_t fast_rand32(uint32_t *state) {
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

/* Génération automatique */
int donnees_generer(DataType type, size_t n, OrdreType ordre) {
    if (n == 0 || type >= NB_TYPES || ordre >= NB_ORDRES) return 0;

    donnees_reinitialiser();

    size_t elem_size = elem_size_for_type(type);
    if (elem_size == 0 || n > SIZE_MAX / elem_size) {
        return 0;
    }
    void *arr = malloc(n * elem_size);
    if (!arr) {
        return 0; /* Échec mémoire si RAM insuffisante */
    }

    uint32_t rng_state = (uint32_t)(time(NULL) ^ (uintptr_t)arr ^ 0x9E3779B9);
    if (rng_state == 0) rng_state = 123456789;

    /* Remplissage ultra-rapide selon type et ordre */
    switch (type) {
        case TYPE_INT: {
            int *p = (int *)arr;
            if (ordre == ORDRE_ALEATOIRE) {
                for (size_t i = 0; i < n; ++i) {
                    p[i] = (int)(fast_rand32(&rng_state) % 200001) - 100000;
                }
            } else if (ordre == ORDRE_TRIE) {
                for (size_t i = 0; i < n; ++i) {
                    p[i] = (int)i;
                }
            } else { /* ORDRE_DECROISSANT */
                for (size_t i = 0; i < n; ++i) {
                    p[i] = (int)(n - i);
                }
            }
            break;
        }

        case TYPE_FLOAT: {
            float *p = (float *)arr;
            if (ordre == ORDRE_ALEATOIRE) {
                for (size_t i = 0; i < n; ++i) {
                    p[i] = ((float)(fast_rand32(&rng_state) & 0xFFFF) / 65535.0f) * 20000.0f - 10000.0f;
                }
            } else if (ordre == ORDRE_TRIE) {
                for (size_t i = 0; i < n; ++i) {
                    p[i] = (float)i * 0.5f;
                }
            } else {
                for (size_t i = 0; i < n; ++i) {
                    p[i] = (float)(n - i) * 0.5f;
                }
            }
            break;
        }

        case TYPE_CHAR: {
            char *p = (char *)arr;
            const char charset[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
            size_t c_len = sizeof(charset) - 1;
            if (ordre == ORDRE_ALEATOIRE) {
                for (size_t i = 0; i < n; ++i) {
                    p[i] = charset[fast_rand32(&rng_state) % c_len];
                }
            } else if (ordre == ORDRE_TRIE) {
                for (size_t i = 0; i < n; ++i) {
                    p[i] = (char)(' ' + (i % 95));
                }
            } else {
                for (size_t i = 0; i < n; ++i) {
                    p[i] = (char)('~' - (i % 95));
                }
            }
            break;
        }

        case TYPE_DOUBLE: {
            double *p = (double *)arr;
            if (ordre == ORDRE_ALEATOIRE) {
                for (size_t i = 0; i < n; ++i) {
                    p[i] = ((double)(fast_rand32(&rng_state) & 0xFFFFFF) / 16777215.0) * 50000.0 - 25000.0;
                }
            } else if (ordre == ORDRE_TRIE) {
                for (size_t i = 0; i < n; ++i) {
                    p[i] = (double)i * 0.25;
                }
            } else {
                for (size_t i = 0; i < n; ++i) {
                    p[i] = (double)(n - i) * 0.25;
                }
            }
            break;
        }

        default:
            free(arr);
            return 0;
    }

    master_tab.data = arr;
    master_tab.n = n;
    master_tab.type = type;
    master_tab.ordre = ordre;
    master_tab.elem_size = elem_size;

    return 1;
}

/* Saisie manuelle (10 à 30 éléments) */
int donnees_saisie_manuelle_ex(DataType type, const char *input_text, char *err_msg, size_t err_size, ManualInputErr *out_code) {
    if (out_code) *out_code = MANUAL_ERR_NONE;
    if (!input_text || strlen(input_text) == 0) {
        if (err_msg && err_size) snprintf(err_msg, err_size, "Erreur : Le champ de saisie est vide.");
        if (out_code) *out_code = MANUAL_ERR_EMPTY;
        return 0;
    }

    /* Copie de travail pour tokenisation */
    char *copy = strdup(input_text);
    if (!copy) {
        if (err_msg && err_size) snprintf(err_msg, err_size, "Erreur interne : échec d'allocation mémoire.");
        if (out_code) *out_code = MANUAL_ERR_MEM;
        return 0;
    }

    /* Tableau temporaire d'éléments (capacité max 32) */
    void *temp_buffer = malloc(32 * elem_size_for_type(type));
    if (!temp_buffer) {
        free(copy);
        if (err_msg && err_size) snprintf(err_msg, err_size, "Erreur mémoire.");
        if (out_code) *out_code = MANUAL_ERR_MEM;
        return 0;
    }

    size_t count = 0;
    const char *delimiters = ",; \t\r\n";
    char *token = strtok(copy, delimiters);

    while (token != NULL) {
        if (count >= 30) {
            if (err_msg && err_size) snprintf(err_msg, err_size, "Erreur : La saisie manuelle est limitée à 30 éléments maximum.");
            if (out_code) *out_code = MANUAL_ERR_TOO_MANY;
            free(copy);
            free(temp_buffer);
            return 0;
        }

        /* Validation et conversion selon le type */
        if (type == TYPE_INT) {
            int val = 0;
            if (!val_parse_int(token, &val)) {
                if (err_msg && err_size) snprintf(err_msg, err_size, "Erreur : '%s' n'est pas un entier valide.", token);
                if (out_code) *out_code = MANUAL_ERR_INVALID_TOKEN;
                free(copy);
                free(temp_buffer);
                return 0;
            }
            ((int *)temp_buffer)[count] = val;
        } else if (type == TYPE_FLOAT) {
            float val = 0.0f;
            if (!val_parse_float(token, &val)) {
                if (err_msg && err_size) snprintf(err_msg, err_size, "Erreur : '%s' n'est pas un nombre flottant valide.", token);
                if (out_code) *out_code = MANUAL_ERR_INVALID_TOKEN;
                free(copy);
                free(temp_buffer);
                return 0;
            }
            ((float *)temp_buffer)[count] = val;
        } else if (type == TYPE_DOUBLE) {
            double val = 0.0;
            if (!val_parse_double(token, &val)) {
                if (err_msg && err_size) snprintf(err_msg, err_size, "Erreur : '%s' n'est pas un double valide.", token);
                if (out_code) *out_code = MANUAL_ERR_INVALID_TOKEN;
                free(copy);
                free(temp_buffer);
                return 0;
            }
            ((double *)temp_buffer)[count] = val;
        } else if (type == TYPE_CHAR) {
            char ch = '\0';
            if (!val_parse_char(token, &ch)) {
                if (err_msg && err_size) snprintf(err_msg, err_size, "Erreur : '%s' n'est pas un caractère unique.", token);
                if (out_code) *out_code = MANUAL_ERR_INVALID_TOKEN;
                free(copy);
                free(temp_buffer);
                return 0;
            }
            ((char *)temp_buffer)[count] = ch;
        } else {
            if (err_msg && err_size) snprintf(err_msg, err_size, "Erreur : type inconnu.");
            if (out_code) *out_code = MANUAL_ERR_INVALID_TOKEN;
            free(copy);
            free(temp_buffer);
            return 0;
        }

        count++;
        token = strtok(NULL, delimiters);
    }

    free(copy);

    if (count < 10) {
        if (err_msg && err_size) snprintf(err_msg, err_size, "Erreur : Veuillez saisir au moins 10 éléments (actuellement : %zu).", count);
        if (out_code) *out_code = (count == 0) ? MANUAL_ERR_EMPTY : MANUAL_ERR_TOO_FEW;
        free(temp_buffer);
        return 0;
    }

    /* Affectation au tableau maître */
    donnees_reinitialiser();
    size_t elem_size = elem_size_for_type(type);
    master_tab.data = malloc(count * elem_size);
    if (!master_tab.data) {
        if (err_msg && err_size) snprintf(err_msg, err_size, "Erreur d'allocation finale.");
        if (out_code) *out_code = MANUAL_ERR_MEM;
        free(temp_buffer);
        return 0;
    }
    memcpy(master_tab.data, temp_buffer, count * elem_size);
    free(temp_buffer);

    master_tab.n = count;
    master_tab.type = type;
    master_tab.ordre = ORDRE_ALEATOIRE;
    master_tab.elem_size = elem_size;

    return 1;
}

int donnees_saisie_manuelle(DataType type, const char *input_text, char *err_msg, size_t err_size) {
    return donnees_saisie_manuelle_ex(type, input_text, err_msg, err_size, NULL);
}

/* Copie du tableau pour chaque algorithme */
void* donnees_copier_tableau(const TableauMaitre *src) {
    if (!src || !src->data || src->n == 0 || src->elem_size == 0) return NULL;
    if (src->n > SIZE_MAX / src->elem_size) return NULL;
    size_t total_bytes = src->n * src->elem_size;
    void *copy = malloc(total_bytes);
    if (copy) {
        memcpy(copy, src->data, total_bytes);
    }
    return copy;
}

/* Aperçu fluide des éléments */
void donnees_obtenir_apercu(const TableauMaitre *tab, size_t max_elems, char *buffer, size_t buf_size) {
    if (!tab || !tab->data || tab->n == 0 || !buffer || buf_size == 0) {
        snprintf(buffer, buf_size, "[ Aucun tableau généré pour le moment ]");
        return;
    }

    size_t limit = (tab->n < max_elems) ? tab->n : max_elems;
    int offset = snprintf(buffer, buf_size, "[ ");

    for (size_t i = 0; i < limit && (size_t)offset < buf_size - 64; ++i) {
        int written = 0;
        switch (tab->type) {
            case TYPE_INT:
                written = snprintf(buffer + offset, buf_size - offset, "%d", ((int *)tab->data)[i]);
                break;
            case TYPE_FLOAT:
                written = snprintf(buffer + offset, buf_size - offset, "%.2f", ((float *)tab->data)[i]);
                break;
            case TYPE_CHAR:
                written = snprintf(buffer + offset, buf_size - offset, "'%c'", ((char *)tab->data)[i]);
                break;
            case TYPE_DOUBLE:
                written = snprintf(buffer + offset, buf_size - offset, "%.3lf", ((double *)tab->data)[i]);
                break;
            default:
                break;
        }
        if (written > 0) offset += written;
        if (i < limit - 1) {
            offset += snprintf(buffer + offset, buf_size - offset, ", ");
        }
    }

    if (tab->n > max_elems) {
        snprintf(buffer + offset, buf_size - offset, " ... et %zu autres éléments ]\n(Total : %zu éléments | Type : %s | Mémoire : %.2f Mo)",
                 tab->n - max_elems, tab->n, type_to_string(tab->type),
                 (double)(tab->n * tab->elem_size) / (1024.0 * 1024.0));
    } else {
        snprintf(buffer + offset, buf_size - offset, " ]\n(Total : %zu éléments | Type : %s)",
                 tab->n, type_to_string(tab->type));
    }
}

/* Gestion des résultats */
void donnees_ajouter_resultat(ResultatMesure res) {
    pthread_mutex_lock(&resultats_mutex);
    if (nb_resultats >= capacite_resultats) {
        size_t nouvelle_cap = (capacite_resultats == 0) ? 16 : capacite_resultats * 2;
        ResultatMesure *nouveau = realloc(liste_resultats, nouvelle_cap * sizeof(ResultatMesure));
        if (!nouveau) {
            pthread_mutex_unlock(&resultats_mutex);
            return;
        }
        liste_resultats = nouveau;
        capacite_resultats = nouvelle_cap;
    }
    liste_resultats[nb_resultats++] = res;
    pthread_mutex_unlock(&resultats_mutex);
}

void donnees_effacer_resultats(void) {
    pthread_mutex_lock(&resultats_mutex);
    if (liste_resultats) {
        free(liste_resultats);
        liste_resultats = NULL;
    }
    nb_resultats = 0;
    capacite_resultats = 0;
    pthread_mutex_unlock(&resultats_mutex);
}

const ResultatMesure* donnees_get_resultats(size_t *nb_res) {
    pthread_mutex_lock(&resultats_mutex);
    if (nb_res) *nb_res = nb_resultats;
    const ResultatMesure *ptr = liste_resultats;
    pthread_mutex_unlock(&resultats_mutex);
    return ptr;
}

/* Sauvegarde en CSV */
int sauvegarder_resultats_csv(const char *filename) {
    if (!filename) return 0;

    pthread_mutex_lock(&resultats_mutex);
    if (nb_resultats == 0 || !liste_resultats) {
        pthread_mutex_unlock(&resultats_mutex);
        return 0;
    }

    FILE *f = fopen(filename, "w");
    if (!f) {
        pthread_mutex_unlock(&resultats_mutex);
        return 0;
    }

    /* En-tête du CSV compatible Excel (séparateur point-virgule) */
    fprintf(f, "Algorithme;Type_Donnees;Taille_n;Configuration;Temps_Moyen_s;Ratio_T2n_Tn;Comparaisons;Affectations;Tri_Correct;Repetitions\n");

    for (size_t i = 0; i < nb_resultats; ++i) {
        const ResultatMesure *r = &liste_resultats[i];
        if (r->ratio_t2n_tn > 0.0) {
            fprintf(f, "%s;%s;%zu;%s;%.6f;%.2f;",
                    r->algo_nom, type_to_string(r->type), r->n,
                    ordre_to_string(r->ordre), r->temps_sec, r->ratio_t2n_tn);
        } else {
            fprintf(f, "%s;%s;%zu;%s;%.6f;-;",
                    r->algo_nom, type_to_string(r->type), r->n,
                    ordre_to_string(r->ordre), r->temps_sec);
        }
        if (r->has_stats) {
            fprintf(f, "%llu;%llu;",
                    (unsigned long long)r->comparisons,
                    (unsigned long long)r->assignments);
        } else {
            fprintf(f, "-;-;");
        }
        fprintf(f, "%s;%d\n", r->est_trie ? "OUI" : "NON", r->repetitions);
    }

    fclose(f);
    pthread_mutex_unlock(&resultats_mutex);
    return 1;
}
