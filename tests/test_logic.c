#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "arbres.h"
#include "donnees.h"
#include "graphes.h"
#include "listes.h"
#include "tris.h"
#include "validation.h"

static int g_tests_run = 0;
static int g_tests_passed = 0;
static int g_tests_failed = 0;

#define RUN_TEST(fn) do { \
    g_tests_run++; \
    if ((fn)()) { \
        g_tests_passed++; \
        printf("[PASS] %s\n", #fn); \
    } else { \
        g_tests_failed++; \
        printf("[FAIL] %s\n", #fn); \
    } \
} while (0)

#define CHECK(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "  Assertion failed at %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        return 0; \
    } \
} while (0)

/* ─── 1. Validation commune ─── */
static int test_validation(void) {
    int iv = 0;
    CHECK(val_parse_int("42", &iv) && iv == 42);
    CHECK(val_parse_int("  -17  ", &iv) && iv == -17);
    CHECK(!val_parse_int("", &iv));
    CHECK(!val_parse_int("   ", &iv));
    CHECK(!val_parse_int("12abc", &iv));
    CHECK(!val_parse_int("999999999999999999", &iv));  /* ERANGE */
    CHECK(!val_parse_int("-999999999999999999", &iv)); /* ERANGE */

    float fv = 0.0f;
    CHECK(val_parse_float("3.14", &fv) && fabsf(fv - 3.14f) < 1e-4f);
    CHECK(val_parse_float("-2,5", &fv) && fabsf(fv + 2.5f) < 1e-4f);
    CHECK(!val_parse_float("nan", &fv));
    CHECK(!val_parse_float("NaN", &fv));
    CHECK(!val_parse_float("inf", &fv));
    CHECK(!val_parse_float("-inf", &fv));
    CHECK(!val_parse_float("1e50", &fv));  /* float ERANGE */
    CHECK(!val_parse_float("1e-50", &fv)); /* float ERANGE underflow */
    CHECK(!val_parse_float("1.5xyz", &fv));

    double dv = 0.0;
    CHECK(val_parse_double("  -0.125 ", &dv) && fabs(dv + 0.125) < 1e-9);
    CHECK(!val_parse_double("nan", &dv));
    CHECK(!val_parse_double("inf", &dv));
    CHECK(!val_parse_double("1e500", &dv));  /* double ERANGE */
    CHECK(!val_parse_double("1e-500", &dv)); /* double ERANGE */
    CHECK(!val_parse_double("4.2px", &dv));

    char cv = '\0';
    CHECK(val_parse_char("K", &cv) && cv == 'K');
    CHECK(val_parse_char("  Z  ", &cv) && cv == 'Z');
    CHECK(!val_parse_char("", &cv));
    CHECK(!val_parse_char("   ", &cv));
    CHECK(!val_parse_char("AB", &cv));
    CHECK(!val_parse_char("A B", &cv));

    char sbuf[32];
    CHECK(val_parse_string("  NodeA ", sbuf, sizeof(sbuf)) && strcmp(sbuf, "NodeA") == 0);
    CHECK(!val_parse_string("", sbuf, sizeof(sbuf)));
    CHECK(!val_parse_string("   ", sbuf, sizeof(sbuf)));
    CHECK(!val_parse_string("01234567890123456789012345678901", sbuf, sizeof(sbuf))); /* 32 chars >= 32 */

    size_t sz = 0;
    CHECK(val_parse_size_range("100000000", 1, 100000000ULL, &sz) && sz == 100000000ULL);
    CHECK(!val_parse_size_range("0", 1, 100000000ULL, &sz));
    CHECK(!val_parse_size_range("-5", 1, 100000000ULL, &sz));
    CHECK(!val_parse_size_range("100000001", 1, 100000000ULL, &sz));
    return 1;
}

/* ─── 2. Données & Mémoire ─── */
static int test_donnees_memory(void) {
    donnees_init();
    CHECK(donnees_generer(TYPE_INT, 0, ORDRE_ALEATOIRE) == 0);
    CHECK(donnees_generer(TYPE_INT, SIZE_MAX / 2, ORDRE_ALEATOIRE) == 0);

    CHECK(donnees_generer(TYPE_INT, 128, ORDRE_ALEATOIRE) == 1);
    const TableauMaitre *tm = donnees_get_tableau_maitre();
    CHECK(tm && tm->n == 128 && tm->data != NULL);

    /* Saisie manuelle invalide ne doit PAS altérer master_tab */
    char err[128] = {0};
    CHECK(donnees_saisie_manuelle(TYPE_INT, "1 2 3 4 5 6 7 8 9 nan", err, sizeof(err)) == 0);
    CHECK(donnees_get_tableau_maitre()->n == 128);
    CHECK(donnees_saisie_manuelle(TYPE_FLOAT, "1 2 3 4 5 6 7 8 9 inf", err, sizeof(err)) == 0);
    CHECK(donnees_get_tableau_maitre()->n == 128);
    CHECK(donnees_saisie_manuelle(TYPE_INT, "1 2 3 4 5 6 7 8 9 999999999999999", err, sizeof(err)) == 0);
    CHECK(donnees_get_tableau_maitre()->n == 128);

    /* Saisie manuelle valide */
    CHECK(donnees_saisie_manuelle(TYPE_INT, "10 9 8 7 6 5 4 3 2 1", err, sizeof(err)) == 1);
    CHECK(donnees_get_tableau_maitre()->n == 10);

    donnees_cleanup();
    CHECK(donnees_get_tableau_maitre()->data == NULL);
    CHECK(donnees_get_tableau_maitre()->n == 0);
    return 1;
}

/* ─── 3. Tris (vide, n=1, doublons, trié, inversé, 4 types) ─── */
typedef void (*SortFn)(void*, size_t, size_t, CompareFunc);

static int test_tris_all(void) {
    SortFn algos[6] = { tri_selection, tri_insertion, tri_bulles, tri_fusion, tri_shell, tri_rapide };

    for (int a = 0; a < 6; ++a) {
        /* Vide */
        algos[a](NULL, 0, sizeof(int), cmp_int);
        int dummy = 42;
        algos[a](&dummy, 0, sizeof(int), cmp_int);

        /* n = 1 */
        int one = 7;
        algos[a](&one, 1, sizeof(int), cmp_int);
        CHECK(one == 7 && is_sorted(&one, 1, sizeof(int), cmp_int));

        /* Doublons */
        int dups[] = { 5, 1, 5, 2, 1, 5, 0, 2, -3, -3 };
        size_t nd = sizeof(dups) / sizeof(dups[0]);
        algos[a](dups, nd, sizeof(int), cmp_int);
        CHECK(is_sorted(dups, nd, sizeof(int), cmp_int));

        /* Déjà trié */
        int sorted_arr[25];
        for (int i = 0; i < 25; ++i) sorted_arr[i] = i - 10;
        algos[a](sorted_arr, 25, sizeof(int), cmp_int);
        CHECK(is_sorted(sorted_arr, 25, sizeof(int), cmp_int));

        /* Inversé */
        int rev_arr[25];
        for (int i = 0; i < 25; ++i) rev_arr[i] = 25 - i;
        algos[a](rev_arr, 25, sizeof(int), cmp_int);
        CHECK(is_sorted(rev_arr, 25, sizeof(int), cmp_int));

        /* Float */
        float farr[] = { 3.5f, -1.2f, 0.0f, 3.5f, -9.8f, 2.1f };
        algos[a](farr, 6, sizeof(float), cmp_float);
        CHECK(is_sorted(farr, 6, sizeof(float), cmp_float));

        /* Char */
        char carr[] = { 'z', 'a', 'm', 'a', 'B', '0' };
        algos[a](carr, 6, sizeof(char), cmp_char);
        CHECK(is_sorted(carr, 6, sizeof(char), cmp_char));

        /* Double */
        double darr[] = { 100.25, -50.5, 0.001, 0.001, -100.75, 42.0 };
        algos[a](darr, 6, sizeof(double), cmp_double);
        CHECK(is_sorted(darr, 6, sizeof(double), cmp_double));
    }

    /* Vérification sur tableau généré de grande taille pour les 4 types (tris rapides) */
    donnees_init();
    DataType types[4] = { TYPE_INT, TYPE_FLOAT, TYPE_CHAR, TYPE_DOUBLE };
    for (int t = 0; t < 4; ++t) {
        CHECK(donnees_generer(types[t], 1500, ORDRE_ALEATOIRE) == 1);
        const TableauMaitre *tm = donnees_get_tableau_maitre();
        CompareFunc cmp = cmp_func_for_type(types[t]);
        for (int a = 3; a < 6; ++a) {
            void *cp = donnees_copier_tableau(tm);
            CHECK(cp != NULL);
            algos[a](cp, tm->n, tm->elem_size, cmp);
            CHECK(is_sorted(cp, tm->n, tm->elem_size, cmp) == 1);
            free(cp);
        }
    }
    donnees_cleanup();
    return 1;
}

/* ─── 4. Listes chaînées (simple, double, circulaire) ─── */
static int test_listes_edge_cases(void) {
    TypeListe types[3] = { LISTE_SIMPLEMENT_CHAINEE, LISTE_DOUBLEMENT_CHAINEE, LISTE_CIRCULAIRE };
    for (int ti = 0; ti < 3; ++ti) {
        Liste *l = liste_creer(types[ti]);
        CHECK(l != NULL);

        /* Vide */
        int val = 0;
        size_t idx = 0;
        CHECK(liste_supprimer_debut(l, &val) == 0);
        CHECK(liste_supprimer_fin(l, &val) == 0);
        CHECK(liste_supprimer_index(l, 0, &val) == 0);
        CHECK(liste_supprimer_valeur(l, 42, &idx) == 0);
        CHECK(liste_rechercher(l, 42, &idx) == 0);
        CHECK(liste_get_noeud(l, 0) == NULL);
        CHECK(liste_exporter_tableau(l, &idx) == NULL && idx == 0);

        /* 1 nœud : insertion + suppression unique (tête, queue, par valeur) */
        CHECK(liste_inserer_debut(l, 10) == 1 && l->n == 1);
        CHECK(liste_supprimer_debut(l, &val) == 1 && val == 10 && l->n == 0 && l->head == NULL && l->tail == NULL);

        CHECK(liste_inserer_fin(l, 20) == 1 && l->n == 1);
        CHECK(liste_supprimer_fin(l, &val) == 1 && val == 20 && l->n == 0 && l->head == NULL && l->tail == NULL);

        CHECK(liste_inserer_index(l, 30, 0) == 1 && l->n == 1);
        CHECK(liste_supprimer_valeur(l, 30, &idx) == 1 && idx == 0 && l->n == 0);

        /* Positions invalides */
        CHECK(liste_inserer_index(l, 99, 1) == 0);
        CHECK(liste_inserer_fin(l, 1) == 1);
        CHECK(liste_inserer_fin(l, 2) == 1);
        CHECK(liste_inserer_fin(l, 3) == 1);
        CHECK(liste_inserer_index(l, 99, 5) == 0);
        CHECK(liste_supprimer_index(l, 3, &val) == 0);
        CHECK(liste_get_noeud(l, 3) == NULL);

        /* Valeur absente (circulaire incluse : pas de boucle infinie) */
        CHECK(liste_rechercher(l, 999, &idx) == 0);
        CHECK(liste_supprimer_valeur(l, 999, &idx) == 0);

        /* Suppression tête, queue */
        CHECK(liste_supprimer_debut(l, &val) == 1 && val == 1 && l->n == 2);
        CHECK(liste_supprimer_fin(l, &val) == 1 && val == 3 && l->n == 1);
        if (types[ti] == LISTE_CIRCULAIRE) {
            CHECK(l->head != NULL && l->tail == l->head && l->tail->next == l->head);
        }

        /* Chaîne invalide ne modifie pas la liste existante */
        CHECK(liste_initialiser_chaine(l, "10, bad, 30") == 0);
        CHECK(l->n == 1 && l->head->val == 2);

        CHECK(liste_initialiser_chaine(l, "5, 10, 15") == 1 && l->n == 3);
        liste_changer_type(l, LISTE_DOUBLEMENT_CHAINEE);
        CHECK(l->tail && l->tail->prev && l->tail->prev->val == 10);
        liste_vider(l);
        CHECK(l->n == 0 && l->head == NULL && l->tail == NULL);
        liste_detruire(l);
    }
    return 1;
}

/* ─── 5. Arbres (cas limites + 100 000 nœuds dégénéré itératif) ─── */
static int test_arbres_edge_and_100k(void) {
    /* Vide */
    Arbre *a = arbre_creer(TREE_BINARY, TREE_TYPE_INT);
    CHECK(a != NULL);
    CHECK(arbre_hauteur(a) == 0);
    CHECK(arbre_nb_feuilles(a) == 0);
    size_t cnt = 0;
    CHECK(arbre_parcourir(a, TREE_TRAV_INORDER, &cnt) == NULL && cnt == 0);
    CHECK(arbre_supprimer_id(a, 1) == false);

    /* Doublon et suppression (feuille, 1 enfant, 2 enfants, racine, absent) */
    TreeValue tv;
    CHECK(tree_value_parse(TREE_TYPE_INT, "50", &tv));
    int id50 = arbre_inserer(a, &tv, -1, -1);
    CHECK(id50 > 0);
    CHECK(arbre_inserer(a, &tv, -1, -1) == TREE_OP_ERR_DUPLICATE);

    int vals[] = { 30, 70, 20, 40, 60, 80 };
    int ids[6];
    for (int i = 0; i < 6; ++i) {
        tv.v.i = vals[i];
        ids[i] = arbre_inserer(a, &tv, -1, -1);
        CHECK(ids[i] > 0);
    }
    CHECK(a->n == 7 && arbre_hauteur(a) == 3 && arbre_nb_feuilles(a) == 4);

    /* Suppression feuille (20) */
    CHECK(arbre_supprimer_id(a, ids[2]) == true && a->n == 6);
    /* Suppression nœud absent */
    CHECK(arbre_supprimer_id(a, 99999) == false);
    /* Suppression racine à 2 enfants (50) */
    CHECK(arbre_supprimer_id(a, id50) == true && a->n == 5);
    /* Ordonner puis vider */
    CHECK(arbre_ordonner(a) == true);
    arbre_vider(a);
    CHECK(a->n == 0 && a->racine == NULL);

    /* N-aire -> Binaire + type string */
    arbre_changer_config(a, TREE_NARY, TREE_TYPE_STRING);
    TreeValue sv;
    CHECK(tree_value_parse(TREE_TYPE_STRING, "Root", &sv));
    int r_id = arbre_inserer(a, &sv, -1, -1);
    CHECK(r_id > 0);
    CHECK(tree_value_parse(TREE_TYPE_STRING, "Child1", &sv));
    int c1_id = arbre_inserer(a, &sv, r_id, -1);
    CHECK(c1_id > 0);
    CHECK(tree_value_parse(TREE_TYPE_STRING, "Child2", &sv));
    int c2_id = arbre_inserer(a, &sv, r_id, -1);
    CHECK(c2_id > 0);
    CHECK(tree_value_parse(TREE_TYPE_STRING, "GrandChild", &sv));
    CHECK(arbre_inserer(a, &sv, c1_id, -1) > 0);
    CHECK(arbre_convertir_naire_vers_binaire(a) == true);
    CHECK(a->kind == TREE_BINARY);
    CHECK(a->racine->enfants == NULL);
    arbre_liberer(a);

    /* Chemin racine -> cible (binaire et N-aire, valeur absente) */
    Arbre *sp = arbre_creer(TREE_BINARY, TREE_TYPE_INT);
    CHECK(sp != NULL);
    int sp_vals[] = { 50, 30, 70, 20, 40, 60, 80 };
    for (int i = 0; i < 7; ++i) {
        tv.type = TREE_TYPE_INT; tv.v.i = sp_vals[i];
        CHECK(arbre_inserer(sp, &tv, -1, -1) > 0);
    }
    size_t plen = 0;
    tv.v.i = 40;
    int *path = arbre_chemin_vers_valeur(sp, &tv, &plen);
    CHECK(path != NULL && plen == 3);
    CHECK(arbre_trouver_par_id(sp, path[0])->val.v.i == 50);
    CHECK(arbre_trouver_par_id(sp, path[1])->val.v.i == 30);
    CHECK(arbre_trouver_par_id(sp, path[2])->val.v.i == 40);
    free(path);
    tv.v.i = 999;
    CHECK(arbre_chemin_vers_valeur(sp, &tv, &plen) == NULL && plen == 0);
    arbre_liberer(sp);

    /* Arbre dégénéré de 100 000 nœuds : insertion, hauteur, parcours DFS/BFS, free */
    Arbre *deg = arbre_creer(TREE_BINARY, TREE_TYPE_INT);
    CHECK(deg != NULL);
    tv.type = TREE_TYPE_INT;
    for (int i = 1; i <= 100000; ++i) {
        tv.v.i = i;
        int rid = arbre_inserer(deg, &tv, -1, -1);
        CHECK(rid > 0);
    }
    CHECK(deg->n == 100000);
    CHECK(arbre_hauteur(deg) == 100000);
    CHECK(arbre_nb_feuilles(deg) == 1);

    TreeTravType travs[4] = {
        TREE_TRAV_PREORDER, TREE_TRAV_INORDER, TREE_TRAV_POSTORDER, TREE_TRAV_BFS
    };
    for (int t = 0; t < 4; ++t) {
        size_t out_n = 0;
        int *seq = arbre_parcourir(deg, travs[t], &out_n);
        CHECK(seq != NULL && out_n == 100000);
        free(seq);
    }
    arbre_liberer(deg);
    return 1;
}

/* ─── 6. Graphes (cas limites, tas binaire Dijkstra, Bellman-Ford cycles) ─── */
static int test_graphes_and_shortest_paths(void) {
    Graphe *g = graphe_creer(true, GRAPH_TYPE_CHAR);
    CHECK(g != NULL);

    /* Ajout sommets + doublon + invalide */
    int a = graphe_ajouter_sommet(g, "A", 0.1, 0.1);
    int b = graphe_ajouter_sommet(g, "B", 0.5, 0.1);
    int c = graphe_ajouter_sommet(g, "C", 0.9, 0.5);
    int d = graphe_ajouter_sommet(g, "D", 0.5, 0.9);
    int iso = graphe_ajouter_sommet(g, "Z", 0.2, 0.8);
    CHECK(a == 0 && b == 1 && c == 2 && d == 3 && iso == 4);
    CHECK(graphe_ajouter_sommet(g, "A", 0.2, 0.2) == -3);  /* doublon */
    CHECK(graphe_ajouter_sommet(g, "AB", 0.2, 0.2) == -2); /* char > 1 */

    /* Boucle et arête doublon */
    CHECK(graphe_ajouter_arete(g, a, a, 5.0) == false);
    CHECK(graphe_ajouter_arete(g, a, b, 4.0) == true);
    CHECK(graphe_ajouter_arete(g, a, b, 2.0) == false); /* arête doublon */
    CHECK(graphe_ajouter_arete(g, a, c, 10.0) == true);
    CHECK(graphe_ajouter_arete(g, b, c, 1.0) == true);
    CHECK(graphe_ajouter_arete(g, c, d, 2.0) == true);

    /* Dijkstra tas binaire : A->B->C->D coût = 4 + 1 + 2 = 7 */
    ShortestPathResult *r1 = graphe_calculer_dijkstra(g, a, d);
    CHECK(r1 != NULL && r1->status == SP_STATUS_OK);
    CHECK(fabs(r1->total_cost - 7.0) < 1e-9);
    CHECK(r1->path_len == 4 && r1->path[0] == a && r1->path[3] == d);
    graphe_liberer_resultat(r1);

    /* Sommet inaccessible */
    ShortestPathResult *r_unreach = graphe_calculer_dijkstra(g, a, iso);
    CHECK(r_unreach != NULL && r_unreach->status == SP_STATUS_ERR_UNREACHABLE);
    CHECK(r_unreach->path_len == 0);
    graphe_liberer_resultat(r_unreach);

    /* Suppression sommet + arêtes incidentes */
    CHECK(graphe_supprimer_sommet(g, iso) == true && g->nb_sommets == 4);
    CHECK(graphe_nb_aretes(g) == 4);

    /* Arête négative : Dijkstra refuse, Bellman-Ford accepte (sans cycle négatif) */
    CHECK(graphe_ajouter_arete(g, b, d, -2.0) == true);
    ShortestPathResult *r_neg_d = graphe_calculer_dijkstra(g, a, d);
    CHECK(r_neg_d != NULL && r_neg_d->status == SP_STATUS_ERR_NEGATIVE_WEIGHT_DIJKSTRA);
    graphe_liberer_resultat(r_neg_d);

    ShortestPathResult *r_bf = graphe_calculer_bellman_ford(g, a, d);
    CHECK(r_bf != NULL && r_bf->status == SP_STATUS_OK);
    CHECK(fabs(r_bf->total_cost - 2.0) < 1e-9); /* 4 + (-2) = 2 */
    graphe_liberer_resultat(r_bf);

    /* Cycle absorbant INATTEIGNABLE depuis 'd' ne doit pas déclencher d'erreur */
    Graphe *gu_unreach = graphe_creer(true, GRAPH_TYPE_CHAR);
    int s0 = graphe_ajouter_sommet(gu_unreach, "S", 0.2, 0.2);
    int t0 = graphe_ajouter_sommet(gu_unreach, "T", 0.8, 0.2);
    int x0 = graphe_ajouter_sommet(gu_unreach, "X", 0.2, 0.8);
    int y0 = graphe_ajouter_sommet(gu_unreach, "Y", 0.8, 0.8);
    CHECK(graphe_ajouter_arete(gu_unreach, s0, t0, 3.0));
    CHECK(graphe_ajouter_arete(gu_unreach, x0, y0, -2.0));
    CHECK(graphe_ajouter_arete(gu_unreach, y0, x0, -2.0));
    ShortestPathResult *r_iso_cyc = graphe_calculer_bellman_ford(gu_unreach, s0, t0);
    CHECK(r_iso_cyc != NULL && r_iso_cyc->status == SP_STATUS_OK && fabs(r_iso_cyc->total_cost - 3.0) < 1e-9);
    graphe_liberer_resultat(r_iso_cyc);
    graphe_liberer(gu_unreach);

    /* Cycle absorbant atteignable (orienté) */
    CHECK(graphe_ajouter_arete(g, d, b, -1.0) == true); /* B -> D (-2), D -> B (-1) => -3 */
    ShortestPathResult *r_cyc = graphe_calculer_bellman_ford(g, a, d);
    CHECK(r_cyc != NULL && r_cyc->status == SP_STATUS_ERR_NEGATIVE_CYCLE);
    CHECK(r_cyc->neg_cycle_len >= 2);
    graphe_liberer_resultat(r_cyc);
    graphe_liberer(g);

    /* Non orienté + arête négative = cycle absorbant */
    Graphe *und = graphe_creer(false, GRAPH_TYPE_CHAR);
    int u0 = graphe_ajouter_sommet(und, "A", 0.2, 0.5);
    int u1 = graphe_ajouter_sommet(und, "B", 0.8, 0.5);
    CHECK(graphe_ajouter_arete(und, u0, u1, -3.0) == true);
    ShortestPathResult *r_und = graphe_calculer_bellman_ford(und, u0, u1);
    CHECK(r_und != NULL && r_und->status == SP_STATUS_ERR_NEGATIVE_CYCLE);
    CHECK(r_und->neg_cycle_len == 2);
    graphe_liberer_resultat(r_und);
    graphe_liberer(und);

    /* Préréglage Démo poids négatif / cycle négatif */
    Graphe *demo = graphe_creer(true, GRAPH_TYPE_CHAR);
    CHECK(demo != NULL);
    graphe_preset_demo_negatif(demo);
    CHECK(demo->nb_sommets == 5 && demo->est_oriente && graphe_a_poids_negatif(demo));
    ShortestPathResult *r_d_neg = graphe_calculer_dijkstra(demo, 0, 4);
    CHECK(r_d_neg != NULL && r_d_neg->status == SP_STATUS_ERR_NEGATIVE_WEIGHT_DIJKSTRA);
    graphe_liberer_resultat(r_d_neg);
    ShortestPathResult *r_bf_neg = graphe_calculer_bellman_ford(demo, 0, 4);
    CHECK(r_bf_neg != NULL && r_bf_neg->status == SP_STATUS_ERR_NEGATIVE_CYCLE && r_bf_neg->neg_cycle_len >= 2);
    graphe_liberer_resultat(r_bf_neg);
    graphe_liberer(demo);

    return 1;
}

/* ─── 7. Phase 2 : Passes instrumentées tri_*_stats & saisie manuelle (10..30) ─── */
typedef void (*SortStatsFn)(void *, size_t, size_t, CompareFunc, SortStats *);

static int test_tris_stats_and_manual_input(void) {
    SortStatsFn stats_algos[6] = {
        tri_selection_stats, tri_insertion_stats, tri_bulles_stats,
        tri_fusion_stats, tri_shell_stats, tri_rapide_stats
    };

    for (int a = 0; a < 6; ++a) {
        SortStats st;
        int dummy = 9;
        stats_algos[a](NULL, 0, sizeof(int), cmp_int, &st);
        CHECK(st.comparisons == 0 && st.assignments == 0);
        stats_algos[a](&dummy, 1, sizeof(int), cmp_int, &st);
        CHECK(st.comparisons == 0 && st.assignments == 0 && dummy == 9);

        int rev[8] = { 8, 7, 6, 5, 4, 3, 2, 1 };
        stats_algos[a](rev, 8, sizeof(int), cmp_int, &st);
        CHECK(is_sorted(rev, 8, sizeof(int), cmp_int) == 1);
        CHECK(st.comparisons > 0 && st.assignments > 0);
    }

    donnees_init();
    char err[128] = {0};
    ManualInputErr code = MANUAL_ERR_NONE;

    /* Valide : 10 entiers */
    CHECK(donnees_saisie_manuelle_ex(TYPE_INT, "10 3 7 1 9 2 8 4 6 5", err, sizeof(err), &code) == 1);
    CHECK(code == MANUAL_ERR_NONE);
    const TableauMaitre *tm = donnees_get_tableau_maitre();
    CHECK(tm != NULL && tm->n == 10 && tm->type == TYPE_INT);

    /* Vide -> erreur et conservation des 10 éléments précédents */
    CHECK(donnees_saisie_manuelle_ex(TYPE_INT, "   ", err, sizeof(err), &code) == 0);
    CHECK(code == MANUAL_ERR_EMPTY);
    CHECK(donnees_get_tableau_maitre()->n == 10);

    /* Trop peu (< 10) */
    CHECK(donnees_saisie_manuelle_ex(TYPE_INT, "1 2 3 4 5 6 7 8 9", err, sizeof(err), &code) == 0);
    CHECK(code == MANUAL_ERR_TOO_FEW);
    CHECK(donnees_get_tableau_maitre()->n == 10);

    /* Trop (> 30) */
    CHECK(donnees_saisie_manuelle_ex(TYPE_INT,
        "1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26 27 28 29 30 31",
        err, sizeof(err), &code) == 0);
    CHECK(code == MANUAL_ERR_TOO_MANY);
    CHECK(donnees_get_tableau_maitre()->n == 10);

    /* Jeton invalide / nan */
    CHECK(donnees_saisie_manuelle_ex(TYPE_FLOAT, "1.5 2.0 nan 3.0 4.0 5.0 6.0 7.0 8.0 9.0", err, sizeof(err), &code) == 0);
    CHECK(code == MANUAL_ERR_INVALID_TOKEN);
    CHECK(donnees_get_tableau_maitre()->n == 10);

    /* Char valide : 10 caractères */
    CHECK(donnees_saisie_manuelle_ex(TYPE_CHAR, "z a m b k c d e f g", err, sizeof(err), &code) == 1);
    CHECK(code == MANUAL_ERR_NONE && donnees_get_tableau_maitre()->n == 10 && donnees_get_tableau_maitre()->type == TYPE_CHAR);

    donnees_cleanup();
    return 1;
}

int main(void) {
    RUN_TEST(test_validation);
    RUN_TEST(test_donnees_memory);
    RUN_TEST(test_tris_all);
    RUN_TEST(test_listes_edge_cases);
    RUN_TEST(test_arbres_edge_and_100k);
    RUN_TEST(test_graphes_and_shortest_paths);
    RUN_TEST(test_tris_stats_and_manual_input);

    printf("\nSummary: %d/%d passed, %d failed\n", g_tests_passed, g_tests_run, g_tests_failed);
    return (g_tests_failed == 0) ? 0 : 1;
}
