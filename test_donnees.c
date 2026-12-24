#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include "donnees.h"

int main(void) {
    printf("=== Test du module donnees.c ===\n");
    donnees_init();

    /* Test 1: Génération aléatoire int n=1000 */
    int ok = donnees_generer(TYPE_INT, 1000, ORDRE_ALEATOIRE);
    assert(ok == 1);
    const TableauMaitre *tab = donnees_get_tableau_maitre();
    assert(tab->n == 1000);
    assert(tab->type == TYPE_INT);

    char preview[512];
    donnees_obtenir_apercu(tab, 10, preview, sizeof(preview));
    printf("Aperçu int aléatoire : %s\n", preview);

    /* Test 2: Copie et tri rapide */
    void *copie = donnees_copier_tableau(tab);
    assert(copie != NULL);
    tri_rapide(copie, tab->n, tab->elem_size, cmp_func_for_type(tab->type));
    assert(is_sorted(copie, tab->n, tab->elem_size, cmp_func_for_type(tab->type)));
    free(copie);
    printf("[PASS] Tri de copie réussi.\n");

    /* Test 3: Saisie manuelle valide */
    char err_buf[256];
    const char *saisie_ok = "15, 23, 8, 42, 99, 101, -4, 0, 77, 33, 12, 54";
    ok = donnees_saisie_manuelle(TYPE_INT, saisie_ok, err_buf, sizeof(err_buf));
    assert(ok == 1);
    assert(donnees_get_tableau_maitre()->n == 12);
    printf("[PASS] Saisie manuelle valide (12 éléments).\n");

    /* Test 4: Saisie manuelle < 10 éléments (doit échouer proprement) */
    const char *saisie_trop_court = "1, 2, 3, 4, 5";
    ok = donnees_saisie_manuelle(TYPE_INT, saisie_trop_court, err_buf, sizeof(err_buf));
    assert(ok == 0);
    printf("[PASS] Détection erreur saisie courte : %s\n", err_buf);

    /* Test 5: Saisie manuelle invalide */
    const char *saisie_invalide = "1, 2, 3, abc, 5, 6, 7, 8, 9, 10";
    ok = donnees_saisie_manuelle(TYPE_INT, saisie_invalide, err_buf, sizeof(err_buf));
    assert(ok == 0);
    printf("[PASS] Détection erreur token invalide : %s\n", err_buf);

    /* Test 6: Ajout de résultats et export CSV */
    ResultatMesure r1 = {
        .algo = ALGO_RAPIDE,
        .type = TYPE_INT,
        .n = 1000,
        .ordre = ORDRE_ALEATOIRE,
        .temps_sec = 0.000125,
        .est_trie = 1,
        .repetitions = 3
    };
    strncpy(r1.algo_nom, "Tri Rapide", sizeof(r1.algo_nom));
    donnees_ajouter_resultat(r1);

    size_t nb_res = 0;
    donnees_get_resultats(&nb_res);
    assert(nb_res == 1);

    ok = sauvegarder_resultats_csv("test_export.csv");
    assert(ok == 1);
    printf("[PASS] Export CSV test_export.csv réussi.\n");

    donnees_cleanup();
    printf(">>> TOUS LES TESTS DE DONNEES SONT PASSÉS ! <<<\n");
    return 0;
}
