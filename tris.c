#include "tris.h"
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

/* Fonctions de comparaison pour les 4 types */
int cmp_int(const void *a, const void *b) {
    int va = *(const int *)a;
    int vb = *(const int *)b;
    return (va > vb) - (va < vb);
}

int cmp_float(const void *a, const void *b) {
    float fa = *(const float *)a;
    float fb = *(const float *)b;
    return (fa > fb) - (fa < fb);
}

int cmp_char(const void *a, const void *b) {
    unsigned char ca = *(const unsigned char *)a;
    unsigned char cb = *(const unsigned char *)b;
    return (ca > cb) - (ca < cb);
}

int cmp_double(const void *a, const void *b) {
    double da = *(const double *)a;
    double db = *(const double *)b;
    return (da > db) - (da < db);
}

/* Échange optimisé de deux blocs de mémoire */
void swap_elements(void *a, void *b, size_t size) {
    if (a == b || size == 0) return;

    /* Optimisation pour les tailles courantes */
    if (size == sizeof(uint32_t)) {
        uint32_t tmp = *(uint32_t *)a;
        *(uint32_t *)a = *(uint32_t *)b;
        *(uint32_t *)b = tmp;
        return;
    }
    if (size == sizeof(uint64_t)) {
        uint64_t tmp = *(uint64_t *)a;
        *(uint64_t *)a = *(uint64_t *)b;
        *(uint64_t *)b = tmp;
        return;
    }
    if (size == sizeof(uint8_t)) {
        uint8_t tmp = *(uint8_t *)a;
        *(uint8_t *)a = *(uint8_t *)b;
        *(uint8_t *)b = tmp;
        return;
    }

    /* Échange par tampon générique */
    char buffer[256];
    char *pa = (char *)a;
    char *pb = (char *)b;
    while (size > 0) {
        size_t chunk = (size < sizeof(buffer)) ? size : sizeof(buffer);
        memcpy(buffer, pa, chunk);
        memcpy(pa, pb, chunk);
        memcpy(pb, buffer, chunk);
        pa += chunk;
        pb += chunk;
        size -= chunk;
    }
}

/* Vérification si un tableau est trié */
int is_sorted(const void *base, size_t n, size_t elem_size, CompareFunc cmp) {
    if (base == NULL || n <= 1) return 1;
    const char *p = (const char *)base;
    for (size_t i = 0; i < n - 1; ++i) {
        if (cmp(p + (i + 1) * elem_size, p + i * elem_size) < 0) {
            return 0;
        }
    }
    return 1;
}

/* 1. Tri par Sélection (Selection Sort) */
void tri_selection(void *base, size_t n, size_t elem_size, CompareFunc cmp) {
    if (base == NULL || n <= 1) return;
    char *arr = (char *)base;

    for (size_t i = 0; i < n - 1; ++i) {
        size_t min_idx = i;
        for (size_t j = i + 1; j < n; ++j) {
            if (cmp(arr + j * elem_size, arr + min_idx * elem_size) < 0) {
                min_idx = j;
            }
        }
        if (min_idx != i) {
            swap_elements(arr + i * elem_size, arr + min_idx * elem_size, elem_size);
        }
    }
}

/* 2. Tri par Insertion (Insertion Sort) */
void tri_insertion(void *base, size_t n, size_t elem_size, CompareFunc cmp) {
    if (base == NULL || n <= 1 || elem_size == 0 || cmp == NULL) return;
    char *arr = (char *)base;
    char stack_tmp[64];
    void *heap_tmp = NULL;
    void *tmp = stack_tmp;
    if (elem_size > sizeof(stack_tmp)) {
        heap_tmp = malloc(elem_size);
        if (!heap_tmp) return;
        tmp = heap_tmp;
    }

    for (size_t i = 1; i < n; ++i) {
        memcpy(tmp, arr + i * elem_size, elem_size);
        size_t j = i;
        while (j > 0 && cmp(arr + (j - 1) * elem_size, tmp) > 0) {
            memcpy(arr + j * elem_size, arr + (j - 1) * elem_size, elem_size);
            --j;
        }
        memcpy(arr + j * elem_size, tmp, elem_size);
    }

    if (heap_tmp) free(heap_tmp);
}

/* 3. Tri à Bulles Optimisé (Bubble Sort) */
void tri_bulles(void *base, size_t n, size_t elem_size, CompareFunc cmp) {
    if (base == NULL || n <= 1) return;
    char *arr = (char *)base;

    for (size_t i = 0; i < n - 1; ++i) {
        int modifie = 0;
        for (size_t j = 0; j < n - 1 - i; ++j) {
            if (cmp(arr + (j + 1) * elem_size, arr + j * elem_size) < 0) {
                swap_elements(arr + j * elem_size, arr + (j + 1) * elem_size, elem_size);
                modifie = 1;
            }
        }
        if (!modifie) {
            break; /* Tableau déjà trié : sortie anticipée */
        }
    }
}

/* 4. Tri Fusion (Merge Sort) */
static void fusionner(char *arr, size_t left, size_t mid, size_t right,
                      size_t elem_size, CompareFunc cmp, char *buffer) {
    size_t i = left;
    size_t j = mid + 1;
    size_t k = 0;

    while (i <= mid && j <= right) {
        if (cmp(arr + i * elem_size, arr + j * elem_size) <= 0) {
            memcpy(buffer + k * elem_size, arr + i * elem_size, elem_size);
            ++i;
        } else {
            memcpy(buffer + k * elem_size, arr + j * elem_size, elem_size);
            ++j;
        }
        ++k;
    }

    while (i <= mid) {
        memcpy(buffer + k * elem_size, arr + i * elem_size, elem_size);
        ++i;
        ++k;
    }

    while (j <= right) {
        memcpy(buffer + k * elem_size, arr + j * elem_size, elem_size);
        ++j;
        ++k;
    }

    memcpy(arr + left * elem_size, buffer, k * elem_size);
}

static void tri_fusion_recursif(char *arr, size_t left, size_t right,
                                size_t elem_size, CompareFunc cmp, char *buffer) {
    if (left < right) {
        size_t mid = left + (right - left) / 2;
        tri_fusion_recursif(arr, left, mid, elem_size, cmp, buffer);
        tri_fusion_recursif(arr, mid + 1, right, elem_size, cmp, buffer);
        fusionner(arr, left, mid, right, elem_size, cmp, buffer);
    }
}

void tri_fusion(void *base, size_t n, size_t elem_size, CompareFunc cmp) {
    if (base == NULL || n <= 1 || elem_size == 0 || cmp == NULL) return;
    if (n > SIZE_MAX / elem_size) return;
    char *arr = (char *)base;
    char *buffer = (char *)malloc(n * elem_size);
    if (!buffer) return;

    tri_fusion_recursif(arr, 0, n - 1, elem_size, cmp, buffer);

    free(buffer);
}

/* 5. Tri Shell (Shell Sort) */
void tri_shell(void *base, size_t n, size_t elem_size, CompareFunc cmp) {
    if (base == NULL || n <= 1 || elem_size == 0 || cmp == NULL) return;
    char *arr = (char *)base;
    char stack_tmp[64];
    void *heap_tmp = NULL;
    void *tmp = stack_tmp;
    if (elem_size > sizeof(stack_tmp)) {
        heap_tmp = malloc(elem_size);
        if (!heap_tmp) return;
        tmp = heap_tmp;
    }

    /* Séquence de pas de Knuth: h = 3*h + 1 (1, 4, 13, 40, 121, ...) */
    size_t gap = 1;
    while (gap < n / 3) {
        gap = 3 * gap + 1;
    }

    while (gap > 0) {
        for (size_t i = gap; i < n; ++i) {
            memcpy(tmp, arr + i * elem_size, elem_size);
            size_t j = i;
            while (j >= gap && cmp(arr + (j - gap) * elem_size, tmp) > 0) {
                memcpy(arr + j * elem_size, arr + (j - gap) * elem_size, elem_size);
                j -= gap;
            }
            memcpy(arr + j * elem_size, tmp, elem_size);
        }
        gap /= 3;
    }

    if (heap_tmp) free(heap_tmp);
}

/* 6. Tri Rapide (QuickSort) avec pivot médian de 3 et élimination de la récursion terminale */
static size_t partitionner_hoare(char *arr, size_t low, size_t high,
                                 size_t elem_size, CompareFunc cmp) {
    size_t mid = low + (high - low) / 2;

    /* Médiane de 3 : low, mid, high */
    if (cmp(arr + mid * elem_size, arr + low * elem_size) < 0) {
        swap_elements(arr + mid * elem_size, arr + low * elem_size, elem_size);
    }
    if (cmp(arr + high * elem_size, arr + low * elem_size) < 0) {
        swap_elements(arr + high * elem_size, arr + low * elem_size, elem_size);
    }
    if (cmp(arr + high * elem_size, arr + mid * elem_size) < 0) {
        swap_elements(arr + high * elem_size, arr + mid * elem_size, elem_size);
    }

    /* Le pivot est placé à mid, on le sauvegarde à high - 1 */
    swap_elements(arr + mid * elem_size, arr + (high - 1) * elem_size, elem_size);
    char *pivot = arr + (high - 1) * elem_size;

    size_t i = low;
    size_t j = high - 1;

    while (1) {
        do { ++i; } while (cmp(arr + i * elem_size, pivot) < 0);
        do { --j; } while (j > low && cmp(arr + j * elem_size, pivot) > 0);

        if (i >= j) break;
        swap_elements(arr + i * elem_size, arr + j * elem_size, elem_size);
    }

    swap_elements(arr + i * elem_size, arr + (high - 1) * elem_size, elem_size);
    return i;
}

static void tri_rapide_interne(char *arr, size_t low, size_t high,
                               size_t elem_size, CompareFunc cmp) {
    while (low < high) {
        /* Pour les petits sous-tableaux, l'insertion sort est plus rapide et évite la récursion */
        if (high - low < 16) {
            tri_insertion(arr + low * elem_size, high - low + 1, elem_size, cmp);
            break;
        }

        size_t p = partitionner_hoare(arr, low, high, elem_size, cmp);

        /* Élimination de la récursion terminale pour borner la pile à O(log n) */
        if (p > 0 && p - 1 - low < high - (p + 1)) {
            if (p > low + 1) {
                tri_rapide_interne(arr, low, p - 1, elem_size, cmp);
            }
            low = p + 1;
        } else {
            if (p + 1 < high) {
                tri_rapide_interne(arr, p + 1, high, elem_size, cmp);
            }
            if (p > 0) {
                high = p - 1;
            } else {
                break;
            }
        }
    }
}

void tri_rapide(void *base, size_t n, size_t elem_size, CompareFunc cmp) {
    if (base == NULL || n <= 1) return;
    tri_rapide_interne((char *)base, 0, n - 1, elem_size, cmp);
}

/* ══════════════════════════════════════════════════════════════════════
   PASSES INSTRUMENTÉES SÉPARÉES (Comparaisons & Affectations)
   ══════════════════════════════════════════════════════════════════════ */

static inline int cmp_count(CompareFunc cmp, const void *a, const void *b, SortStats *st) {
    if (st) st->comparisons++;
    return cmp(a, b);
}

static inline void swap_count(void *a, void *b, size_t size, SortStats *st) {
    if (a == b || size == 0) return;
    swap_elements(a, b, size);
    if (st) st->assignments += 3;
}

void tri_selection_stats(void *base, size_t n, size_t elem_size, CompareFunc cmp, SortStats *stats) {
    if (stats) { stats->comparisons = 0; stats->assignments = 0; }
    if (base == NULL || n <= 1 || elem_size == 0 || cmp == NULL) return;
    char *arr = (char *)base;
    for (size_t i = 0; i < n - 1; ++i) {
        size_t min_idx = i;
        for (size_t j = i + 1; j < n; ++j) {
            if (cmp_count(cmp, arr + j * elem_size, arr + min_idx * elem_size, stats) < 0) {
                min_idx = j;
            }
        }
        if (min_idx != i) {
            swap_count(arr + i * elem_size, arr + min_idx * elem_size, elem_size, stats);
        }
    }
}

void tri_insertion_stats(void *base, size_t n, size_t elem_size, CompareFunc cmp, SortStats *stats) {
    if (stats) { stats->comparisons = 0; stats->assignments = 0; }
    if (base == NULL || n <= 1 || elem_size == 0 || cmp == NULL) return;
    char *arr = (char *)base;
    char stack_tmp[64];
    void *heap_tmp = NULL;
    void *tmp = stack_tmp;
    if (elem_size > sizeof(stack_tmp)) {
        heap_tmp = malloc(elem_size);
        if (!heap_tmp) return;
        tmp = heap_tmp;
    }
    for (size_t i = 1; i < n; ++i) {
        memcpy(tmp, arr + i * elem_size, elem_size);
        if (stats) stats->assignments++;
        size_t j = i;
        while (j > 0 && cmp_count(cmp, arr + (j - 1) * elem_size, tmp, stats) > 0) {
            memcpy(arr + j * elem_size, arr + (j - 1) * elem_size, elem_size);
            if (stats) stats->assignments++;
            --j;
        }
        memcpy(arr + j * elem_size, tmp, elem_size);
        if (stats) stats->assignments++;
    }
    if (heap_tmp) free(heap_tmp);
}

void tri_bulles_stats(void *base, size_t n, size_t elem_size, CompareFunc cmp, SortStats *stats) {
    if (stats) { stats->comparisons = 0; stats->assignments = 0; }
    if (base == NULL || n <= 1 || elem_size == 0 || cmp == NULL) return;
    char *arr = (char *)base;
    for (size_t i = 0; i < n - 1; ++i) {
        int modifie = 0;
        for (size_t j = 0; j < n - 1 - i; ++j) {
            if (cmp_count(cmp, arr + (j + 1) * elem_size, arr + j * elem_size, stats) < 0) {
                swap_count(arr + j * elem_size, arr + (j + 1) * elem_size, elem_size, stats);
                modifie = 1;
            }
        }
        if (!modifie) break;
    }
}

static void fusionner_stats(char *arr, size_t left, size_t mid, size_t right,
                            size_t elem_size, CompareFunc cmp, char *buffer, SortStats *stats) {
    size_t i = left, j = mid + 1, k = 0;
    while (i <= mid && j <= right) {
        if (cmp_count(cmp, arr + i * elem_size, arr + j * elem_size, stats) <= 0) {
            memcpy(buffer + k * elem_size, arr + i * elem_size, elem_size);
            ++i;
        } else {
            memcpy(buffer + k * elem_size, arr + j * elem_size, elem_size);
            ++j;
        }
        if (stats) stats->assignments++;
        ++k;
    }
    while (i <= mid) {
        memcpy(buffer + k * elem_size, arr + i * elem_size, elem_size);
        if (stats) stats->assignments++;
        ++i; ++k;
    }
    while (j <= right) {
        memcpy(buffer + k * elem_size, arr + j * elem_size, elem_size);
        if (stats) stats->assignments++;
        ++j; ++k;
    }
    memcpy(arr + left * elem_size, buffer, k * elem_size);
    if (stats) stats->assignments += k;
}

static void tri_fusion_rec_stats(char *arr, size_t left, size_t right,
                                 size_t elem_size, CompareFunc cmp, char *buffer, SortStats *stats) {
    if (left < right) {
        size_t mid = left + (right - left) / 2;
        tri_fusion_rec_stats(arr, left, mid, elem_size, cmp, buffer, stats);
        tri_fusion_rec_stats(arr, mid + 1, right, elem_size, cmp, buffer, stats);
        fusionner_stats(arr, left, mid, right, elem_size, cmp, buffer, stats);
    }
}

void tri_fusion_stats(void *base, size_t n, size_t elem_size, CompareFunc cmp, SortStats *stats) {
    if (stats) { stats->comparisons = 0; stats->assignments = 0; }
    if (base == NULL || n <= 1 || elem_size == 0 || cmp == NULL) return;
    if (n > SIZE_MAX / elem_size) return;
    char *buffer = (char *)malloc(n * elem_size);
    if (!buffer) return;
    tri_fusion_rec_stats((char *)base, 0, n - 1, elem_size, cmp, buffer, stats);
    free(buffer);
}

void tri_shell_stats(void *base, size_t n, size_t elem_size, CompareFunc cmp, SortStats *stats) {
    if (stats) { stats->comparisons = 0; stats->assignments = 0; }
    if (base == NULL || n <= 1 || elem_size == 0 || cmp == NULL) return;
    char *arr = (char *)base;
    char stack_tmp[64];
    void *heap_tmp = NULL;
    void *tmp = stack_tmp;
    if (elem_size > sizeof(stack_tmp)) {
        heap_tmp = malloc(elem_size);
        if (!heap_tmp) return;
        tmp = heap_tmp;
    }
    size_t gap = 1;
    while (gap < n / 3) gap = 3 * gap + 1;
    while (gap > 0) {
        for (size_t i = gap; i < n; ++i) {
            memcpy(tmp, arr + i * elem_size, elem_size);
            if (stats) stats->assignments++;
            size_t j = i;
            while (j >= gap && cmp_count(cmp, arr + (j - gap) * elem_size, tmp, stats) > 0) {
                memcpy(arr + j * elem_size, arr + (j - gap) * elem_size, elem_size);
                if (stats) stats->assignments++;
                j -= gap;
            }
            memcpy(arr + j * elem_size, tmp, elem_size);
            if (stats) stats->assignments++;
        }
        gap /= 3;
    }
    if (heap_tmp) free(heap_tmp);
}

static void tri_insertion_sub_stats(char *arr, size_t n, size_t elem_size, CompareFunc cmp, SortStats *stats) {
    if (n <= 1) return;
    char stack_tmp[64];
    void *heap_tmp = NULL;
    void *tmp = stack_tmp;
    if (elem_size > sizeof(stack_tmp)) {
        heap_tmp = malloc(elem_size);
        if (!heap_tmp) return;
        tmp = heap_tmp;
    }
    for (size_t i = 1; i < n; ++i) {
        memcpy(tmp, arr + i * elem_size, elem_size);
        if (stats) stats->assignments++;
        size_t j = i;
        while (j > 0 && cmp_count(cmp, arr + (j - 1) * elem_size, tmp, stats) > 0) {
            memcpy(arr + j * elem_size, arr + (j - 1) * elem_size, elem_size);
            if (stats) stats->assignments++;
            --j;
        }
        memcpy(arr + j * elem_size, tmp, elem_size);
        if (stats) stats->assignments++;
    }
    if (heap_tmp) free(heap_tmp);
}

static size_t partitionner_hoare_stats(char *arr, size_t low, size_t high,
                                       size_t elem_size, CompareFunc cmp, SortStats *stats) {
    size_t mid = low + (high - low) / 2;
    if (cmp_count(cmp, arr + mid * elem_size, arr + low * elem_size, stats) < 0) {
        swap_count(arr + mid * elem_size, arr + low * elem_size, elem_size, stats);
    }
    if (cmp_count(cmp, arr + high * elem_size, arr + low * elem_size, stats) < 0) {
        swap_count(arr + high * elem_size, arr + low * elem_size, elem_size, stats);
    }
    if (cmp_count(cmp, arr + high * elem_size, arr + mid * elem_size, stats) < 0) {
        swap_count(arr + high * elem_size, arr + mid * elem_size, elem_size, stats);
    }
    swap_count(arr + mid * elem_size, arr + (high - 1) * elem_size, elem_size, stats);
    char *pivot = arr + (high - 1) * elem_size;
    size_t i = low;
    size_t j = high - 1;
    while (1) {
        do { ++i; } while (cmp_count(cmp, arr + i * elem_size, pivot, stats) < 0);
        do { --j; } while (j > low && cmp_count(cmp, arr + j * elem_size, pivot, stats) > 0);
        if (i >= j) break;
        swap_count(arr + i * elem_size, arr + j * elem_size, elem_size, stats);
    }
    swap_count(arr + i * elem_size, arr + (high - 1) * elem_size, elem_size, stats);
    return i;
}

static void tri_rapide_interne_stats(char *arr, size_t low, size_t high,
                                     size_t elem_size, CompareFunc cmp, SortStats *stats) {
    while (low < high) {
        if (high - low < 16) {
            tri_insertion_sub_stats(arr + low * elem_size, high - low + 1, elem_size, cmp, stats);
            break;
        }
        size_t p = partitionner_hoare_stats(arr, low, high, elem_size, cmp, stats);
        if (p > 0 && p - 1 - low < high - (p + 1)) {
            if (p > low + 1) tri_rapide_interne_stats(arr, low, p - 1, elem_size, cmp, stats);
            low = p + 1;
        } else {
            if (p + 1 < high) tri_rapide_interne_stats(arr, p + 1, high, elem_size, cmp, stats);
            if (p > 0) high = p - 1;
            else break;
        }
    }
}

void tri_rapide_stats(void *base, size_t n, size_t elem_size, CompareFunc cmp, SortStats *stats) {
    if (stats) { stats->comparisons = 0; stats->assignments = 0; }
    if (base == NULL || n <= 1 || elem_size == 0 || cmp == NULL) return;
    tri_rapide_interne_stats((char *)base, 0, n - 1, elem_size, cmp, stats);
}
