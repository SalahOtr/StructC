#ifndef TRIS_H
#define TRIS_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Type de fonction de comparaison compatible avec qsort() */
typedef int (*CompareFunc)(const void *a, const void *b);

/*
 * Fonctions de comparaison standard pour les 4 types requis :
 * int, float, char, double
 */
int cmp_int(const void *a, const void *b);
int cmp_float(const void *a, const void *b);
int cmp_char(const void *a, const void *b);
int cmp_double(const void *a, const void *b);

/*
 * Échange générique de deux éléments en mémoire
 */
void swap_elements(void *a, void *b, size_t size);

/*
 * Vérification si un tableau est trié dans l'ordre croissant
 * Retourne 1 si trié, 0 sinon
 */
int is_sorted(const void *base, size_t n, size_t elem_size, CompareFunc cmp);

/*
 * Les 6 Algorithmes de Tri Génériques :
 * Fonctionnent pour n'importe quel type de données via void* et cmp
 */

/* 1. Tri par Sélection (Selection Sort) - Complexité O(n^2) */
void tri_selection(void *base, size_t n, size_t elem_size, CompareFunc cmp);

/* 2. Tri par Insertion (Insertion Sort) - Complexité O(n^2) moyenne/pire, O(n) meilleur */
void tri_insertion(void *base, size_t n, size_t elem_size, CompareFunc cmp);

/* 3. Tri à Bulles Optimisé (Bubble Sort) - Complexité O(n^2), arrêt anticipé si trié */
void tri_bulles(void *base, size_t n, size_t elem_size, CompareFunc cmp);

/* 4. Tri Fusion (Merge Sort) - Complexité O(n log n) garanti, stable */
void tri_fusion(void *base, size_t n, size_t elem_size, CompareFunc cmp);

/* 5. Tri Shell (Shell Sort) - Complexité O(n^(3/2)) ou O(n log^2 n) selon séquence de pas */
void tri_shell(void *base, size_t n, size_t elem_size, CompareFunc cmp);

/* 6. Tri Rapide (QuickSort) - Complexité O(n log n) moyenne avec pivot médian de 3 */
void tri_rapide(void *base, size_t n, size_t elem_size, CompareFunc cmp);

/*
 * Compteurs pour la passe instrumentée séparée (jamais appelée pendant le chronométrage)
 */
typedef struct {
    uint64_t comparisons;
    uint64_t assignments;
} SortStats;

void tri_selection_stats(void *base, size_t n, size_t elem_size, CompareFunc cmp, SortStats *stats);
void tri_insertion_stats(void *base, size_t n, size_t elem_size, CompareFunc cmp, SortStats *stats);
void tri_bulles_stats(void *base, size_t n, size_t elem_size, CompareFunc cmp, SortStats *stats);
void tri_fusion_stats(void *base, size_t n, size_t elem_size, CompareFunc cmp, SortStats *stats);
void tri_shell_stats(void *base, size_t n, size_t elem_size, CompareFunc cmp, SortStats *stats);
void tri_rapide_stats(void *base, size_t n, size_t elem_size, CompareFunc cmp, SortStats *stats);

#ifdef __cplusplus
}
#endif

#endif /* TRIS_H */
