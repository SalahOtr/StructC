#ifndef GRAPHES_H
#define GRAPHES_H

#include <stddef.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MAX_GRAPH_VERTICES 24

/* Types de données supportés pour les sommets */
typedef enum {
    GRAPH_TYPE_INT    = 0,
    GRAPH_TYPE_FLOAT  = 1,
    GRAPH_TYPE_CHAR   = 2,
    GRAPH_TYPE_STRING = 3
} GraphDataType;

/* Algorithmes de plus court chemin */
typedef enum {
    SP_ALGO_DIJKSTRA     = 0,
    SP_ALGO_BELLMAN_FORD = 1
} ShortestPathAlgo;

/* Statuts de calcul de chemin minimum */
typedef enum {
    SP_STATUS_OK = 0,
    SP_STATUS_ERR_EMPTY,
    SP_STATUS_ERR_INVALID_NODE,
    SP_STATUS_ERR_UNREACHABLE,
    SP_STATUS_ERR_NEGATIVE_WEIGHT_DIJKSTRA,
    SP_STATUS_ERR_NEGATIVE_CYCLE
} ShortestPathStatus;

typedef struct {
    int id;
    char label[32];
    double x; /* Coordonnée normalisée [0.05 .. 0.95] */
    double y; /* Coordonnée normalisée [0.05 .. 0.95] */
} SommetGraphe;

typedef struct {
    SommetGraphe sommets[MAX_GRAPH_VERTICES];
    size_t nb_sommets;
    int adj[MAX_GRAPH_VERTICES][MAX_GRAPH_VERTICES];    /* 1 si arête existe, 0 sinon */
    double poids[MAX_GRAPH_VERTICES][MAX_GRAPH_VERTICES]; /* Poids réel (+ ou -) */
    bool est_oriente;
    GraphDataType dtype;
} Graphe;

/* Étape d'animation pour visualisation 60 FPS du cheminement */
typedef struct {
    int current_node; /* Sommet en cours d'exploration */
    int edge_u;       /* Source de l'arête examinée (-1 si aucune) */
    int edge_v;       /* Destination de l'arête examinée (-1 si aucune) */
    bool relaxed;     /* true si la distance vers edge_v a été améliorée */
    double dist_v;    /* Distance mise à jour */
} PathAnimStep;

/* Résultat complet de Dijkstra ou Bellman-Ford */
typedef struct {
    ShortestPathStatus status;
    ShortestPathAlgo algo;
    int start_idx;
    int end_idx; /* -1 signifie "Tous les sommets" */
    double distances[MAX_GRAPH_VERTICES];
    bool reachable[MAX_GRAPH_VERTICES];
    int parent[MAX_GRAPH_VERTICES];
    int path[MAX_GRAPH_VERTICES];       /* Chemin reconstruit start -> end */
    size_t path_len;
    double total_cost;
    PathAnimStep *steps;                /* Étapes d'exploration (libérer via graphe_liberer_resultat) */
    size_t nb_steps;
    int neg_cycle_nodes[MAX_GRAPH_VERTICES]; /* Sommets du cycle négatif détecté */
    size_t neg_cycle_len;
} ShortestPathResult;

/* ─── Création, configuration et libération ─── */
Graphe* graphe_creer(bool est_oriente, GraphDataType dtype);
void    graphe_vider(Graphe *g);
void    graphe_liberer(Graphe *g);
void    graphe_set_orientation(Graphe *g, bool est_oriente);
void    graphe_changer_type(Graphe *g, GraphDataType new_dtype);

/* ─── Validation & Formatage des labels ─── */
bool graphe_valider_label(GraphDataType dtype, const char *raw_input, char *formatted_out, size_t out_sz);
bool graphe_parser_poids(const char *raw_input, double *out_weight);

/* ─── Manipulation Sommets & Arêtes ─── */
int  graphe_ajouter_sommet(Graphe *g, const char *raw_label, double x, double y);
bool graphe_supprimer_sommet(Graphe *g, int idx);
int  graphe_trouver_sommet(const Graphe *g, const char *label);
bool graphe_ajouter_arete(Graphe *g, int u, int v, double poids);
bool graphe_supprimer_arete(Graphe *g, int u, int v);

/* ─── Génération & Préréglage ─── */
void graphe_preset_reseau(Graphe *g);
void graphe_preset_demo_negatif(Graphe *g);
void graphe_generer_aleatoire(Graphe *g, size_t nb_sommets, bool include_negative);

/* ─── Plus Courts Chemins (Dijkstra & Bellman-Ford) ─── */
bool graphe_a_poids_negatif(const Graphe *g);
ShortestPathResult* graphe_calculer_dijkstra(const Graphe *g, int start_idx, int end_idx);
ShortestPathResult* graphe_calculer_bellman_ford(const Graphe *g, int start_idx, int end_idx);
void graphe_liberer_resultat(ShortestPathResult *res);

/* ─── Parcours & Statistiques ─── */
int*   graphe_parcours_bfs(const Graphe *g, int depart_id, size_t *nb_visites);
int*   graphe_parcours_dfs(const Graphe *g, int depart_id, size_t *nb_visites);
size_t graphe_nb_aretes(const Graphe *g);
bool   graphe_est_connexe(const Graphe *g);

#ifdef __cplusplus
}
#endif

#endif /* GRAPHES_H */
