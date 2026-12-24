#include "graphes.h"
#include "validation.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define GRAPH_INF 1e18

/* ─── Création, configuration et libération ─── */

Graphe* graphe_creer(bool est_oriente, GraphDataType dtype) {
    Graphe *g = (Graphe *)calloc(1, sizeof(Graphe));
    if (!g) return NULL;
    g->est_oriente = est_oriente;
    g->dtype = dtype;
    return g;
}

void graphe_vider(Graphe *g) {
    if (!g) return;
    g->nb_sommets = 0;
    memset(g->sommets, 0, sizeof(g->sommets));
    memset(g->adj, 0, sizeof(g->adj));
    memset(g->poids, 0, sizeof(g->poids));
}

void graphe_liberer(Graphe *g) {
    if (g) free(g);
}

void graphe_set_orientation(Graphe *g, bool est_oriente) {
    if (!g || g->est_oriente == est_oriente) return;
    g->est_oriente = est_oriente;
    if (!est_oriente) {
        /* Symétriser les arêtes existantes lors du passage en Non orienté */
        for (size_t i = 0; i < g->nb_sommets; ++i) {
            for (size_t j = 0; j < g->nb_sommets; ++j) {
                if (g->adj[i][j] && !g->adj[j][i]) {
                    g->adj[j][i] = 1;
                    g->poids[j][i] = g->poids[i][j];
                }
            }
        }
    }
}

void graphe_changer_type(Graphe *g, GraphDataType new_dtype) {
    if (!g) return;
    graphe_vider(g);
    g->dtype = new_dtype;
}

/* ─── Validation & Formatage ─── */

bool graphe_valider_label(GraphDataType dtype, const char *raw_input, char *formatted_out, size_t out_sz) {
    if (!raw_input || !formatted_out || out_sz == 0) return false;

    switch (dtype) {
        case GRAPH_TYPE_INT: {
            int v = 0;
            if (!val_parse_int(raw_input, &v)) return false;
            snprintf(formatted_out, out_sz, "%d", v);
            return true;
        }
        case GRAPH_TYPE_FLOAT: {
            double v = 0.0;
            if (!val_parse_double(raw_input, &v)) return false;
            snprintf(formatted_out, out_sz, "%.2f", v);
            char *dot = strchr(formatted_out, '.');
            if (dot) {
                size_t len = strlen(formatted_out);
                while (len > 0 && formatted_out[len - 1] == '0') formatted_out[--len] = '\0';
                if (len > 0 && formatted_out[len - 1] == '.') formatted_out[--len] = '\0';
            }
            if (strcmp(formatted_out, "-0") == 0) {
                snprintf(formatted_out, out_sz, "0");
            }
            return true;
        }
        case GRAPH_TYPE_CHAR: {
            char c = '\0';
            if (!val_parse_char(raw_input, &c)) return false;
            snprintf(formatted_out, out_sz, "%c", c);
            return true;
        }
        case GRAPH_TYPE_STRING: {
            return val_parse_string(raw_input, formatted_out, out_sz);
        }
        default:
            return false;
    }
}

bool graphe_parser_poids(const char *raw_input, double *out_weight) {
    return val_parse_double(raw_input, out_weight);
}

static void generer_label_auto(const Graphe *g, int idx, char *out, size_t out_sz) {
    switch (g->dtype) {
        case GRAPH_TYPE_INT:
            snprintf(out, out_sz, "%d", idx + 1);
            break;
        case GRAPH_TYPE_FLOAT:
            snprintf(out, out_sz, "%.1f", (double)(idx + 1) * 1.5);
            break;
        case GRAPH_TYPE_CHAR:
            snprintf(out, out_sz, "%c", 'A' + (idx % 26));
            break;
        case GRAPH_TYPE_STRING:
        default:
            snprintf(out, out_sz, "S%d", idx + 1);
            break;
    }
}

/* ─── Manipulation Sommets & Arêtes ─── */

int graphe_trouver_sommet(const Graphe *g, const char *label) {
    if (!g || !label) return -1;
    for (size_t i = 0; i < g->nb_sommets; ++i) {
        if (strcmp(g->sommets[i].label, label) == 0) {
            return (int)i;
        }
    }
    return -1;
}

int graphe_ajouter_sommet(Graphe *g, const char *raw_label, double x, double y) {
    if (!g || g->nb_sommets >= MAX_GRAPH_VERTICES) return -1;

    char formatted[32] = {0};
    if (raw_label && raw_label[0] != '\0') {
        if (!graphe_valider_label(g->dtype, raw_label, formatted, sizeof(formatted))) {
            return -2; /* Valeur invalide pour ce type */
        }
    } else {
        int probe = (int)g->nb_sommets;
        do {
            generer_label_auto(g, probe++, formatted, sizeof(formatted));
        } while (graphe_trouver_sommet(g, formatted) >= 0 && probe < 100);
    }

    if (graphe_trouver_sommet(g, formatted) >= 0) {
        return -3; /* Doublon */
    }

    int id = (int)g->nb_sommets;
    g->sommets[id].id = id;
    snprintf(g->sommets[id].label, sizeof(g->sommets[id].label), "%s", formatted);
    if (x < 0.06) x = 0.06;
    if (x > 0.94) x = 0.94;
    if (y < 0.08) y = 0.08;
    if (y > 0.92) y = 0.92;
    g->sommets[id].x = x;
    g->sommets[id].y = y;
    g->nb_sommets++;
    return id;
}

bool graphe_supprimer_sommet(Graphe *g, int idx) {
    if (!g || idx < 0 || (size_t)idx >= g->nb_sommets) return false;

    for (size_t i = (size_t)idx; i + 1 < g->nb_sommets; ++i) {
        g->sommets[i] = g->sommets[i + 1];
        g->sommets[i].id = (int)i;
    }

    for (size_t i = (size_t)idx; i + 1 < g->nb_sommets; ++i) {
        for (size_t j = 0; j < g->nb_sommets; ++j) {
            g->adj[i][j] = g->adj[i + 1][j];
            g->poids[i][j] = g->poids[i + 1][j];
        }
    }
    for (size_t j = (size_t)idx; j + 1 < g->nb_sommets; ++j) {
        for (size_t i = 0; i < g->nb_sommets; ++i) {
            g->adj[i][j] = g->adj[i][j + 1];
            g->poids[i][j] = g->poids[i][j + 1];
        }
    }

    size_t last = g->nb_sommets - 1;
    for (size_t i = 0; i < g->nb_sommets; ++i) {
        g->adj[i][last] = 0;
        g->adj[last][i] = 0;
        g->poids[i][last] = 0.0;
        g->poids[last][i] = 0.0;
    }

    g->nb_sommets--;
    return true;
}

bool graphe_ajouter_arete(Graphe *g, int u, int v, double poids) {
    if (!g || u < 0 || (size_t)u >= g->nb_sommets || v < 0 || (size_t)v >= g->nb_sommets) return false;
    if (u == v || !isfinite(poids)) return false; /* Pas de boucle sur soi-même ni poids non fini */
    if (g->adj[u][v] || (!g->est_oriente && g->adj[v][u])) return false; /* Pas d'arête doublon */
    g->adj[u][v] = 1;
    g->poids[u][v] = poids;
    if (!g->est_oriente) {
        g->adj[v][u] = 1;
        g->poids[v][u] = poids;
    }
    return true;
}

bool graphe_supprimer_arete(Graphe *g, int u, int v) {
    if (!g || u < 0 || (size_t)u >= g->nb_sommets || v < 0 || (size_t)v >= g->nb_sommets) return false;
    if (!g->adj[u][v] && (g->est_oriente || !g->adj[v][u])) return false;
    g->adj[u][v] = 0;
    g->poids[u][v] = 0.0;
    if (!g->est_oriente) {
        g->adj[v][u] = 0;
        g->poids[v][u] = 0.0;
    }
    return true;
}

size_t graphe_nb_aretes(const Graphe *g) {
    if (!g) return 0;
    size_t count = 0;
    for (size_t i = 0; i < g->nb_sommets; ++i) {
        size_t start = g->est_oriente ? 0 : i + 1;
        for (size_t j = start; j < g->nb_sommets; ++j) {
            if (g->adj[i][j]) count++;
        }
    }
    return count;
}

/* ─── Génération & Préréglages ─── */

void graphe_preset_reseau(Graphe *g) {
    if (!g) return;
    graphe_vider(g);

    static const double xs[6] = { 0.20, 0.50, 0.80, 0.20, 0.50, 0.80 };
    static const double ys[6] = { 0.28, 0.17, 0.28, 0.72, 0.83, 0.72 };
    static const char *str_lbls[6] = { "NodeA", "NodeB", "NodeC", "NodeD", "NodeE", "NodeF" };

    for (int i = 0; i < 6; ++i) {
        char lbl[32];
        if (g->dtype == GRAPH_TYPE_STRING) {
            snprintf(lbl, sizeof(lbl), "%s", str_lbls[i]);
        } else {
            generer_label_auto(g, i, lbl, sizeof(lbl));
        }
        graphe_ajouter_sommet(g, lbl, xs[i], ys[i]);
    }

    graphe_ajouter_arete(g, 0, 1, 4.0);
    graphe_ajouter_arete(g, 1, 2, 3.0);
    graphe_ajouter_arete(g, 0, 3, 2.0);
    graphe_ajouter_arete(g, 1, 4, 6.0);
    graphe_ajouter_arete(g, 2, 5, 5.0);
    graphe_ajouter_arete(g, 3, 4, 1.0);
    graphe_ajouter_arete(g, 4, 5, 2.0);
    graphe_ajouter_arete(g, 3, 1, 5.0);
}

void graphe_preset_demo_negatif(Graphe *g) {
    if (!g) return;
    graphe_vider(g);
    g->est_oriente = true;

    static const double xs[5] = { 0.14, 0.44, 0.44, 0.80, 0.80 };
    static const double ys[5] = { 0.50, 0.20, 0.80, 0.80, 0.20 };
    static const char *str_lbls[5] = { "Rabat", "Casa", "Fes", "Tanger", "Agadir" };

    for (int i = 0; i < 5; ++i) {
        char lbl[32];
        if (g->dtype == GRAPH_TYPE_STRING) {
            snprintf(lbl, sizeof(lbl), "%s", str_lbls[i]);
        } else {
            generer_label_auto(g, i, lbl, sizeof(lbl));
        }
        graphe_ajouter_sommet(g, lbl, xs[i], ys[i]);
    }

    /* Graphe orienté avec poids négatifs et cycle absorbant C -> D -> E -> C (-4 + 2 - 1 = -3) */
    graphe_ajouter_arete(g, 0, 1, 4.0);
    graphe_ajouter_arete(g, 0, 2, 2.0);
    graphe_ajouter_arete(g, 1, 4, 3.0);
    graphe_ajouter_arete(g, 2, 3, -4.0);
    graphe_ajouter_arete(g, 3, 4, 2.0);
    graphe_ajouter_arete(g, 4, 2, -1.0);
}

void graphe_generer_aleatoire(Graphe *g, size_t nb_sommets, bool include_negative) {
    if (!g) return;
    graphe_vider(g);

    if (nb_sommets < 3) nb_sommets = 6;
    if (nb_sommets > 12) nb_sommets = 12;

    double cx = 0.50, cy = 0.50, rx = 0.36, ry = 0.35;
    for (size_t i = 0; i < nb_sommets; ++i) {
        double angle = 2.0 * M_PI * (double)i / (double)nb_sommets - M_PI / 2.0;
        double jitter_x = ((double)(rand() % 11) - 5.0) * 0.008;
        double jitter_y = ((double)(rand() % 11) - 5.0) * 0.008;

        char lbl[32];
        if (g->dtype == GRAPH_TYPE_INT) {
            snprintf(lbl, sizeof(lbl), "%zu", i + 1);
        } else if (g->dtype == GRAPH_TYPE_FLOAT) {
            snprintf(lbl, sizeof(lbl), "%.1f", (double)(i + 1) * 1.5);
        } else if (g->dtype == GRAPH_TYPE_CHAR) {
            snprintf(lbl, sizeof(lbl), "%c", (char)('A' + (int)i));
        } else {
            static const char *names[12] = {
                "Alpha", "Beta", "Gamma", "Delta", "Eps", "Zeta",
                "Eta", "Theta", "Iota", "Kappa", "Lambda", "Sigma"
            };
            snprintf(lbl, sizeof(lbl), "%s", names[i]);
        }

        graphe_ajouter_sommet(g, lbl, cx + rx * cos(angle) + jitter_x, cy + ry * sin(angle) + jitter_y);
    }

    /* Arbre couvrant aléatoire pour assurer la connexité */
    for (size_t i = 1; i < nb_sommets; ++i) {
        int parent = rand() % (int)i;
        double w = (double)(1 + (rand() % 12));
        graphe_ajouter_arete(g, parent, (int)i, w);
    }

    /* Quelques arêtes supplémentaires */
    size_t extra = nb_sommets + 1;
    for (size_t e = 0; e < extra; ++e) {
        int u = rand() % (int)nb_sommets;
        int v = rand() % (int)nb_sommets;
        if (u != v && !g->adj[u][v]) {
            double w = (double)(1 + (rand() % 15));
            if (include_negative && e == 0 && g->est_oriente) {
                w = -(double)(1 + (rand() % 4));
            }
            graphe_ajouter_arete(g, u, v, w);
        }
    }
}

/* ─── Plus Courts Chemins : Dijkstra & Bellman-Ford ─── */

bool graphe_a_poids_negatif(const Graphe *g) {
    if (!g) return false;
    for (size_t i = 0; i < g->nb_sommets; ++i) {
        for (size_t j = 0; j < g->nb_sommets; ++j) {
            if (g->adj[i][j] && g->poids[i][j] < 0.0) {
                return true;
            }
        }
    }
    return false;
}

static bool ajouter_step(ShortestPathResult *res, size_t *cap,
                         int current_node, int edge_u, int edge_v, bool relaxed, double dist_v) {
    if (res->nb_steps >= *cap) {
        size_t new_cap = (*cap == 0) ? 64 : (*cap * 2);
        PathAnimStep *tmp = (PathAnimStep *)realloc(res->steps, new_cap * sizeof(PathAnimStep));
        if (!tmp) return false;
        res->steps = tmp;
        *cap = new_cap;
    }
    PathAnimStep *st = &res->steps[res->nb_steps++];
    st->current_node = current_node;
    st->edge_u = edge_u;
    st->edge_v = edge_v;
    st->relaxed = relaxed;
    st->dist_v = dist_v;
    return true;
}

static void reconstruire_chemin(ShortestPathResult *res, int start_idx, int end_idx) {
    res->path_len = 0;
    res->total_cost = 0.0;

    if (end_idx < 0 || end_idx >= MAX_GRAPH_VERTICES) {
        return; /* Mode "Tous les sommets" */
    }
    if (!res->reachable[end_idx]) {
        res->status = SP_STATUS_ERR_UNREACHABLE;
        return;
    }

    int rev[MAX_GRAPH_VERTICES];
    size_t len = 0;
    int cur = end_idx;
    while (cur != -1 && len < MAX_GRAPH_VERTICES) {
        rev[len++] = cur;
        if (cur == start_idx) break;
        cur = res->parent[cur];
    }

    for (size_t i = 0; i < len; ++i) {
        res->path[i] = rev[len - 1 - i];
    }
    res->path_len = len;
    res->total_cost = res->distances[end_idx];
}

static ShortestPathResult* init_resultat(const Graphe *g, ShortestPathAlgo algo, int start_idx, int end_idx) {
    ShortestPathResult *res = (ShortestPathResult *)calloc(1, sizeof(ShortestPathResult));
    if (!res) return NULL;
    res->algo = algo;
    res->start_idx = start_idx;
    res->end_idx = end_idx;

    for (int i = 0; i < MAX_GRAPH_VERTICES; ++i) {
        res->distances[i] = GRAPH_INF;
        res->reachable[i] = false;
        res->parent[i] = -1;
    }

    if (!g || g->nb_sommets == 0) {
        res->status = SP_STATUS_ERR_EMPTY;
        return res;
    }
    if (start_idx < 0 || (size_t)start_idx >= g->nb_sommets ||
        (end_idx >= 0 && (size_t)end_idx >= g->nb_sommets)) {
        res->status = SP_STATUS_ERR_INVALID_NODE;
        return res;
    }

    res->distances[start_idx] = 0.0;
    res->reachable[start_idx] = true;
    res->status = SP_STATUS_OK;
    return res;
}

typedef struct {
    double dist;
    int node;
} DijkstraHeapItem;

typedef struct {
    DijkstraHeapItem items[MAX_GRAPH_VERTICES * MAX_GRAPH_VERTICES + MAX_GRAPH_VERTICES];
    size_t size;
} DijkstraMinHeap;

static void dijkstra_heap_push(DijkstraMinHeap *h, double dist, int node) {
    size_t cap = sizeof(h->items) / sizeof(h->items[0]);
    if (h->size >= cap) return;
    size_t i = h->size++;
    while (i > 0) {
        size_t p = (i - 1) / 2;
        if (h->items[p].dist <= dist) break;
        h->items[i] = h->items[p];
        i = p;
    }
    h->items[i].dist = dist;
    h->items[i].node = node;
}

static DijkstraHeapItem dijkstra_heap_pop(DijkstraMinHeap *h) {
    DijkstraHeapItem top = h->items[0];
    DijkstraHeapItem last = h->items[--h->size];
    size_t i = 0;
    while (2 * i + 1 < h->size) {
        size_t left = 2 * i + 1;
        size_t right = left + 1;
        size_t smallest = (right < h->size && h->items[right].dist < h->items[left].dist) ? right : left;
        if (last.dist <= h->items[smallest].dist) break;
        h->items[i] = h->items[smallest];
        i = smallest;
    }
    if (h->size > 0) h->items[i] = last;
    return top;
}

ShortestPathResult* graphe_calculer_dijkstra(const Graphe *g, int start_idx, int end_idx) {
    ShortestPathResult *res = init_resultat(g, SP_ALGO_DIJKSTRA, start_idx, end_idx);
    if (!res || res->status != SP_STATUS_OK) return res;

    if (graphe_a_poids_negatif(g)) {
        res->status = SP_STATUS_ERR_NEGATIVE_WEIGHT_DIJKSTRA;
        return res;
    }

    bool visited[MAX_GRAPH_VERTICES] = { false };
    DijkstraMinHeap heap;
    heap.size = 0;
    size_t step_cap = 0;
    size_t n = g->nb_sommets;

    dijkstra_heap_push(&heap, 0.0, start_idx);

    while (heap.size > 0) {
        DijkstraHeapItem top = dijkstra_heap_pop(&heap);
        int u = top.node;
        if (visited[u]) continue;

        visited[u] = true;
        ajouter_step(res, &step_cap, u, -1, -1, false, res->distances[u]);

        if (end_idx >= 0 && u == end_idx) {
            break; /* Destination atteinte avec optimalité */
        }

        for (size_t v = 0; v < n; ++v) {
            if (g->adj[u][v] && !visited[v]) {
                double cand = res->distances[u] + g->poids[u][v];
                if (!isfinite(cand)) continue;
                bool relaxed = false;
                if (!res->reachable[v] || cand < res->distances[v] - 1e-9) {
                    res->distances[v] = cand;
                    res->reachable[v] = true;
                    res->parent[v] = u;
                    relaxed = true;
                    dijkstra_heap_push(&heap, cand, (int)v);
                }
                ajouter_step(res, &step_cap, u, u, (int)v, relaxed,
                             res->reachable[v] ? res->distances[v] : GRAPH_INF);
            }
        }
    }

    reconstruire_chemin(res, start_idx, end_idx);
    return res;
}

ShortestPathResult* graphe_calculer_bellman_ford(const Graphe *g, int start_idx, int end_idx) {
    ShortestPathResult *res = init_resultat(g, SP_ALGO_BELLMAN_FORD, start_idx, end_idx);
    if (!res || res->status != SP_STATUS_OK) return res;

    size_t step_cap = 0;
    size_t n = g->nb_sommets;

    ajouter_step(res, &step_cap, start_idx, -1, -1, false, 0.0);

    for (size_t pass = 0; pass + 1 < n; ++pass) {
        bool any_relaxed = false;
        for (size_t u = 0; u < n; ++u) {
            if (!res->reachable[u]) continue;
            for (size_t v = 0; v < n; ++v) {
                if (!g->adj[u][v]) continue;
                double cand = res->distances[u] + g->poids[u][v];
                if (!isfinite(cand)) continue;
                bool relaxed = false;
                if (!res->reachable[v] || cand < res->distances[v] - 1e-9) {
                    res->distances[v] = cand;
                    res->reachable[v] = true;
                    res->parent[v] = (int)u;
                    relaxed = true;
                    any_relaxed = true;
                }
                ajouter_step(res, &step_cap, (int)u, (int)u, (int)v, relaxed,
                             res->reachable[v] ? res->distances[v] : GRAPH_INF);
            }
        }
        if (!any_relaxed) break;
    }

    /* V-ième passe : détection d'un cycle absorbant négatif atteignable */
    int cycle_seed = -1;
    for (size_t u = 0; u < n; ++u) {
        if (!res->reachable[u]) continue;
        for (size_t v = 0; v < n; ++v) {
            if (!g->adj[u][v]) continue;
            double cand = res->distances[u] + g->poids[u][v];
            if (!isfinite(cand)) continue;
            if (!res->reachable[v] || cand < res->distances[v] - 1e-9) {
                res->parent[v] = (int)u;
                cycle_seed = (int)v;
                ajouter_step(res, &step_cap, (int)u, (int)u, (int)v, true, cand);
                break;
            }
        }
        if (cycle_seed != -1) break;
    }

    if (cycle_seed != -1) {
        res->status = SP_STATUS_ERR_NEGATIVE_CYCLE;
        /* Remonter V fois les parents pour entrer avec certitude dans le cycle */
        int x = cycle_seed;
        for (size_t k = 0; k < n; ++k) {
            if (res->parent[x] != -1) x = res->parent[x];
        }
        /* Collecter les sommets du cycle */
        bool seen[MAX_GRAPH_VERTICES] = { false };
        int cur = x;
        while (cur != -1 && !seen[cur] && res->neg_cycle_len < MAX_GRAPH_VERTICES) {
            seen[cur] = true;
            res->neg_cycle_nodes[res->neg_cycle_len++] = cur;
            cur = res->parent[cur];
        }
        return res;
    }

    reconstruire_chemin(res, start_idx, end_idx);
    return res;
}

void graphe_liberer_resultat(ShortestPathResult *res) {
    if (!res) return;
    if (res->steps) free(res->steps);
    free(res);
}

/* ─── Parcours & Statistiques ─── */

int* graphe_parcours_bfs(const Graphe *g, int depart_id, size_t *nb_visites) {
    if (!g || g->nb_sommets == 0 || depart_id < 0 || (size_t)depart_id >= g->nb_sommets) {
        if (nb_visites) *nb_visites = 0;
        return NULL;
    }

    int *ordre = (int *)malloc(g->nb_sommets * sizeof(int));
    if (!ordre) return NULL;

    bool visite[MAX_GRAPH_VERTICES] = { false };
    int file[MAX_GRAPH_VERTICES];
    int head = 0, tail = 0;

    file[tail++] = depart_id;
    visite[depart_id] = true;
    size_t count = 0;

    while (head < tail) {
        int u = file[head++];
        ordre[count++] = u;

        for (size_t v = 0; v < g->nb_sommets; ++v) {
            if (g->adj[u][v] && !visite[v]) {
                visite[v] = true;
                file[tail++] = (int)v;
            }
        }
    }

    if (nb_visites) *nb_visites = count;
    return ordre;
}

static void dfs_rec(const Graphe *g, int u, bool *visite, int *ordre, size_t *count) {
    visite[u] = true;
    ordre[(*count)++] = u;

    for (size_t v = 0; v < g->nb_sommets; ++v) {
        if (g->adj[u][v] && !visite[v]) {
            dfs_rec(g, (int)v, visite, ordre, count);
        }
    }
}

int* graphe_parcours_dfs(const Graphe *g, int depart_id, size_t *nb_visites) {
    if (!g || g->nb_sommets == 0 || depart_id < 0 || (size_t)depart_id >= g->nb_sommets) {
        if (nb_visites) *nb_visites = 0;
        return NULL;
    }

    int *ordre = (int *)malloc(g->nb_sommets * sizeof(int));
    if (!ordre) return NULL;

    bool visite[MAX_GRAPH_VERTICES] = { false };
    size_t count = 0;

    dfs_rec(g, depart_id, visite, ordre, &count);

    if (nb_visites) *nb_visites = count;
    return ordre;
}

bool graphe_est_connexe(const Graphe *g) {
    if (!g || g->nb_sommets == 0) return true;
    size_t nb_vis = 0;
    int *vis = graphe_parcours_bfs(g, 0, &nb_vis);
    bool connexe = (nb_vis == g->nb_sommets);
    if (vis) free(vis);
    return connexe;
}
