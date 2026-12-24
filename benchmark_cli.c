#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "tris.h"
#include "donnees.h"

#ifdef _WIN32
#include <windows.h>
static double get_time_sec(void) {
    LARGE_INTEGER freq, counter;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&counter);
    return (double)counter.QuadPart / (double)freq.QuadPart;
}
#else
static double get_time_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}
#endif

typedef void (*SortFn)(void*, size_t, size_t, CompareFunc);

typedef struct {
    AlgoType algo;
    const char *nom;
    SortFn fn;
    int est_quadratique;
} AlgoBenchmark;

int main(void) {
    printf("=================================================================\n");
    printf("  BENCHMARK EXPÉRIMENTAL AUTOMATISÉ DES 6 ALGORITHMES DE TRI     \n");
    printf("  Faculté des Sciences et Techniques de Mohammedia (FST)         \n");
    printf("=================================================================\n\n");

    donnees_init();

    AlgoBenchmark algos[] = {
        { ALGO_SELECTION, "Tri Sélection", tri_selection, 1 },
        { ALGO_INSERTION, "Tri Insertion", tri_insertion, 1 },
        { ALGO_BULLES,    "Tri Bulles",    tri_bulles,    1 },
        { ALGO_SHELL,     "Tri Shell",     tri_shell,     0 },
        { ALGO_FUSION,    "Tri Fusion",    tri_fusion,    0 },
        { ALGO_RAPIDE,    "Tri Rapide",    tri_rapide,    0 }
    };
    int nb_algos = sizeof(algos) / sizeof(algos[0]);

    size_t tailles[] = { 100, 500, 1000, 5000, 10000, 50000, 100000 };
    int nb_tailles = sizeof(tailles) / sizeof(tailles[0]);

    OrdreType ordres[] = { ORDRE_ALEATOIRE, ORDRE_TRIE, ORDRE_DECROISSANT };
    const char *ordres_str[] = { "Aléatoire", "Déjà trié", "Décroissant" };

    int repetitions = 3;

    printf("%-18s | %-12s | %-8s | %-12s | %-14s | %s\n",
           "Algorithme", "Configuration", "Taille n", "Type", "Temps Moyen", "Tri Valide");
    printf("-----------------------------------------------------------------------------------------\n");

    for (int o = 0; o < 3; ++o) {
        OrdreType ordre = ordres[o];
        for (int t = 0; t < nb_tailles; ++t) {
            size_t n = tailles[t];

            /* Générer tableau maître int */
            donnees_generer(TYPE_INT, n, ordre);
            const TableauMaitre *master = donnees_get_tableau_maitre();
            CompareFunc cmp = cmp_func_for_type(master->type);

            for (int a = 0; a < nb_algos; ++a) {
                /* Éviter l'explosion quadratique pour n > 20000 sur Bulles/Sélection si non trié */
                if (algos[a].est_quadratique && n > 20000) {
                    continue;
                }

                double somme_temps = 0.0;
                int tri_ok = 1;

                for (int rep = 0; rep < repetitions; ++rep) {
                    void *copie = donnees_copier_tableau(master);
                    if (!copie) continue;

                    double t0 = get_time_sec();
                    algos[a].fn(copie, n, master->elem_size, cmp);
                    double t1 = get_time_sec();

                    somme_temps += (t1 - t0);
                    if (rep == 0) {
                        tri_ok = is_sorted(copie, n, master->elem_size, cmp);
                    }
                    free(copie);
                }

                double temps_moyen = somme_temps / repetitions;

                ResultatMesure res;
                res.algo = algos[a].algo;
                strncpy(res.algo_nom, algos[a].nom, sizeof(res.algo_nom) - 1);
                res.algo_nom[sizeof(res.algo_nom) - 1] = '\0';
                res.type = TYPE_INT;
                res.n = n;
                res.ordre = ordre;
                res.temps_sec = temps_moyen;
                res.est_trie = tri_ok;
                res.repetitions = repetitions;
                donnees_ajouter_resultat(res);

                printf("%-18s | %-12s | %-8zu | %-12s | %11.6f s | %s\n",
                       algos[a].nom, ordres_str[o], n, "int", temps_moyen, tri_ok ? "OUI" : "NON");
            }
        }
    }

    /* Test également sur les autres types : float, double, char pour n = 10 000 */
    DataType autres_types[] = { TYPE_FLOAT, TYPE_DOUBLE, TYPE_CHAR };
    for (int it = 0; it < 3; ++it) {
        DataType dt = autres_types[it];
        size_t n = 10000;
        donnees_generer(dt, n, ORDRE_ALEATOIRE);
        const TableauMaitre *master = donnees_get_tableau_maitre();
        CompareFunc cmp = cmp_func_for_type(master->type);

        for (int a = 0; a < nb_algos; ++a) {
            if (algos[a].est_quadratique && n > 10000) continue;

            double somme_temps = 0.0;
            int tri_ok = 1;
            for (int rep = 0; rep < repetitions; ++rep) {
                void *copie = donnees_copier_tableau(master);
                double t0 = get_time_sec();
                algos[a].fn(copie, n, master->elem_size, cmp);
                double t1 = get_time_sec();
                somme_temps += (t1 - t0);
                if (rep == 0) tri_ok = is_sorted(copie, n, master->elem_size, cmp);
                free(copie);
            }
            double temps_moyen = somme_temps / repetitions;

            ResultatMesure res;
            res.algo = algos[a].algo;
            strncpy(res.algo_nom, algos[a].nom, sizeof(res.algo_nom) - 1);
            res.algo_nom[sizeof(res.algo_nom) - 1] = '\0';
            res.type = dt;
            res.n = n;
            res.ordre = ORDRE_ALEATOIRE;
            res.temps_sec = temps_moyen;
            res.est_trie = tri_ok;
            res.repetitions = repetitions;
            donnees_ajouter_resultat(res);

            printf("%-18s | %-12s | %-8zu | %-12s | %11.6f s | %s\n",
                   algos[a].nom, "Aléatoire", n, type_to_string(dt), temps_moyen, tri_ok ? "OUI" : "NON");
        }
    }

    sauvegarder_resultats_csv("benchmark_officiel_fst.csv");
    printf("\n✓ Benchmark complet terminé ! Fichier 'benchmark_officiel_fst.csv' généré avec succès.\n");

    donnees_cleanup();
    return 0;
}
