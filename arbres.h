#ifndef ARBRES_H
#define ARBRES_H

#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Type structurel de l'arbre */
typedef enum {
    TREE_BINARY = 0,
    TREE_NARY   = 1
} TreeKind;

/* Types de données supportés pour les éléments */
typedef enum {
    TREE_TYPE_INT    = 0,
    TREE_TYPE_FLOAT  = 1,
    TREE_TYPE_CHAR   = 2,
    TREE_TYPE_STRING = 3
} TreeDataType;

/* Algorithmes de parcours */
typedef enum {
    TREE_TRAV_PREORDER  = 0, /* Pré-ordre (Préfixe) */
    TREE_TRAV_INORDER   = 1, /* Ordre (Infixe) */
    TREE_TRAV_POSTORDER = 2, /* Post-ordre (Postfixe) */
    TREE_TRAV_BFS       = 3  /* Parcours en largeur */
} TreeTravType;

/* Codes retour pour insertion */
#define TREE_OP_ERR_EMPTY         -1
#define TREE_OP_ERR_PARENT        -2
#define TREE_OP_ERR_SLOT_OCCUPIED -3
#define TREE_OP_ERR_INVALID_VAL   -4
#define TREE_OP_ERR_DUPLICATE     -5
#define TREE_OP_ERR_MEM           -6

/* Valeur typée générique */
typedef struct {
    TreeDataType type;
    union {
        int i;
        double f;
        char c;
        char s[32];
    } v;
} TreeValue;

/* Nœud unifié Binaire / N-aire */
typedef struct NoeudArbre {
    int id;
    TreeValue val;
    /* Pointeurs binaires */
    struct NoeudArbre *gauche;
    struct NoeudArbre *droite;
    /* Pointeurs N-aires */
    struct NoeudArbre **enfants;
    size_t nb_enfants;
    size_t cap_enfants;
} NoeudArbre;

/* Structure principale de l'arbre */
typedef struct {
    NoeudArbre *racine;
    size_t n;
    TreeKind kind;
    TreeDataType dtype;
    int next_id;
} Arbre;

/* Informations succinctes sur un nœud pour les sélecteurs UI */
typedef struct {
    int id;
    char label[48];
} TreeNodeInfo;

/* Nœud positionné pour rendu Cairo */
typedef struct {
    int id;
    int parent_id;      /* -1 pour la racine */
    int depth;          /* 0 pour la racine */
    double x_unit;      /* Coordonnée logique horizontale sans chevauchement */
    double y_level;     /* Niveau hiérarchique */
    char label[32];     /* Valeur formatée */
} TreeLayoutNode;

/* ─── Utilitaires sur TreeValue ─── */
bool tree_value_parse(TreeDataType type, const char *str, TreeValue *out);
void tree_value_format(const TreeValue *val, char *buf, size_t buf_sz);
int  tree_value_compare(const TreeValue *a, const TreeValue *b);
TreeValue tree_value_random(TreeDataType type, int seed_hint);

/* ─── Création, configuration et libération mémoire ─── */
Arbre* arbre_creer(TreeKind kind, TreeDataType dtype);
void   arbre_vider(Arbre *a);
void   arbre_liberer(Arbre *a);
void   arbre_changer_config(Arbre *a, TreeKind new_kind, TreeDataType new_dtype);

/* ─── Génération aléatoire ─── */
void arbre_generer_aleatoire(Arbre *a, size_t taille);

/* ─── Opérations CRUD ─── */
/*
 * Insère un nœud.
 * Si l'arbre est vide, crée la racine.
 * Si parent_id < 0 :
 *   - En Binaire : insertion ABR (selon tree_value_compare).
 *   - En N-aire : ajout sous la racine.
 * Si parent_id >= 0 :
 *   - En Binaire : child_pos = 0 (gauche), 1 (droite), ou -1 (premier libre).
 *   - En N-aire : child_pos = index d'insertion (ou -1 à la fin).
 * Retourne l'id du nouveau nœud (> 0) en cas de succès, ou un code TREE_OP_ERR_* (< 0).
 */
int  arbre_inserer(Arbre *a, const TreeValue *val, int parent_id, int child_pos);
bool arbre_modifier(Arbre *a, int target_id, const TreeValue *new_val);
bool arbre_supprimer_id(Arbre *a, int target_id);
NoeudArbre* arbre_trouver_par_id(const Arbre *a, int id);
NoeudArbre* arbre_trouver_par_valeur(const Arbre *a, const TreeValue *val);
int*        arbre_chemin_vers_valeur(const Arbre *a, const TreeValue *val, size_t *out_len);

/* ─── Parcours & Transformations spéciales ─── */
/* Retourne un tableau d'IDs de nœuds (à libérer avec free()). */
int* arbre_parcourir(const Arbre *a, TreeTravType trav, size_t *out_count);

/* Réorganise les nœuds existants en ordre croissant (ABR équilibré si binaire, ordonné si N-aire) */
bool arbre_ordonner(Arbre *a);

/* Transformation canonique Premier-Fils / Frère-Suivant (Left-Child Right-Sibling) */
bool arbre_convertir_naire_vers_binaire(Arbre *a);

/* ─── Métriques & Disposition hiérarchique ─── */
int    arbre_hauteur(const Arbre *a);
size_t arbre_nb_feuilles(const Arbre *a);
size_t arbre_lister_noeuds(const Arbre *a, TreeNodeInfo *out_list, size_t max_items);

/* Calcule les positions hiérarchiques (tableau dynamique à libérer avec free()) */
TreeLayoutNode* arbre_calculer_disposition(const Arbre *a, size_t *out_count, double *out_max_x, int *out_max_depth);

#ifdef __cplusplus
}
#endif

#endif /* ARBRES_H */
