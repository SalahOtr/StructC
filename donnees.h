#ifndef DONNEES_H
#define DONNEES_H

#include <stddef.h>
#include <stdint.h>
#include "tris.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Types de données supportés */
typedef enum {
    TYPE_INT = 0,
    TYPE_FLOAT = 1,
    TYPE_CHAR = 2,
    TYPE_DOUBLE = 3,
    NB_TYPES
} DataType;

/* Configurations de l'état initial du tableau */
typedef enum {
    ORDRE_ALEATOIRE = 0,
    ORDRE_TRIE = 1,
    ORDRE_DECROISSANT = 2,
    NB_ORDRES
} OrdreType;

/* Identifiants des 6 algorithmes de tri */
typedef enum {
    ALGO_SELECTION = 0,
    ALGO_INSERTION,
    ALGO_BULLES,
    ALGO_FUSION,
    ALGO_SHELL,
    ALGO_RAPIDE,
    NB_ALGOS
} AlgoType;

/* Structure représentant le tableau maître en mémoire */
typedef struct {
    void *data;
    size_t n;
    DataType type;
    OrdreType ordre;
    size_t elem_size;
} TableauMaitre;

/* Structure pour enregistrer le résultat d'un benchmark */
typedef struct {
    AlgoType algo;
    char algo_nom[32];
    DataType type;
    size_t n;
    OrdreType ordre;
    double temps_sec;
    int est_trie;
    int repetitions;
    uint64_t comparisons;
    uint64_t assignments;
    int has_stats;
    double ratio_t2n_tn; /* > 0 si T(2n)/T(n) disponible, <= 0 sinon */
} ResultatMesure;

typedef enum {
    MANUAL_ERR_NONE = 0,
    MANUAL_ERR_EMPTY,
    MANUAL_ERR_TOO_MANY,
    MANUAL_ERR_TOO_FEW,
    MANUAL_ERR_INVALID_TOKEN,
    MANUAL_ERR_MEM
} ManualInputErr;

/* Fonctions utilitaires d'introspection */
const char* type_to_string(DataType type);
const char* ordre_to_string(OrdreType ordre);
const char* algo_to_string(AlgoType algo);
size_t elem_size_for_type(DataType type);
CompareFunc cmp_func_for_type(DataType type);

/* Initialisation et libération du gestionnaire de données */
void donnees_init(void);
void donnees_cleanup(void);

/* Accès au tableau maître actuel */
const TableauMaitre* donnees_get_tableau_maitre(void);

/*
 * Génération automatique du tableau maître
 * Retourne 1 en cas de succès, 0 en cas d'erreur mémoire
 */
int donnees_generer(DataType type, size_t n, OrdreType ordre);

/*
 * Saisie manuelle d'un petit tableau (10 à 30 éléments)
 * Parse une chaîne de caractères (nombres ou caractères séparés par virgules ou espaces)
 * Retourne 1 en cas de succès, 0 en cas d'erreur de saisie (avec message explicite dans err_msg)
 */
int donnees_saisie_manuelle(DataType type, const char *input_text, char *err_msg, size_t err_size);
int donnees_saisie_manuelle_ex(DataType type, const char *input_text, char *err_msg, size_t err_size, ManualInputErr *out_code);

/*
 * Réinitialisation du tableau maître
 */
void donnees_reinitialiser(void);

/*
 * Duplication du tableau maître (pour que chaque algo travaille sur une copie fraîche)
 * Retourne un pointeur alloué par malloc, à libérer avec free()
 */
void* donnees_copier_tableau(const TableauMaitre *src);

/*
 * Génération d'une chaîne d'aperçu textuel des premiers éléments
 * max_elems : nombre maximal d'éléments affichés (ex: 15)
 */
void donnees_obtenir_apercu(const TableauMaitre *tab, size_t max_elems, char *buffer, size_t buf_size);

/*
 * Gestion des résultats de benchmark
 */
void donnees_ajouter_resultat(ResultatMesure res);
void donnees_effacer_resultats(void);
const ResultatMesure* donnees_get_resultats(size_t *nb_resultats);

/*
 * Sauvegarde des résultats en format CSV
 * Retourne 1 si succès, 0 si échec d'écriture
 */
int sauvegarder_resultats_csv(const char *filename);

#ifdef __cplusplus
}
#endif

#endif /* DONNEES_H */
