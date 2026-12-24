#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include "tris.h"

static void test_int(void (*sort_func)(void*, size_t, size_t, CompareFunc), const char *name) {
    int arr[] = { 64, 34, 25, 12, 22, 11, 90, -5, 0, 12, 8, 42 };
    size_t n = sizeof(arr) / sizeof(arr[0]);
    sort_func(arr, n, sizeof(int), cmp_int);
    assert(is_sorted(arr, n, sizeof(int), cmp_int));
    printf("[PASS] %s (int)\n", name);
}

static void test_float(void (*sort_func)(void*, size_t, size_t, CompareFunc), const char *name) {
    float arr[] = { 3.14f, 1.41f, 2.71f, -0.5f, 0.0f, 9.9f, 2.71f };
    size_t n = sizeof(arr) / sizeof(arr[0]);
    sort_func(arr, n, sizeof(float), cmp_float);
    assert(is_sorted(arr, n, sizeof(float), cmp_float));
    printf("[PASS] %s (float)\n", name);
}

static void test_double(void (*sort_func)(void*, size_t, size_t, CompareFunc), const char *name) {
    double arr[] = { 100.5, -42.1, 0.001, 0.0009, 300.0, 12.34 };
    size_t n = sizeof(arr) / sizeof(arr[0]);
    sort_func(arr, n, sizeof(double), cmp_double);
    assert(is_sorted(arr, n, sizeof(double), cmp_double));
    printf("[PASS] %s (double)\n", name);
}

static void test_char(void (*sort_func)(void*, size_t, size_t, CompareFunc), const char *name) {
    char arr[] = { 'z', 'a', 'm', 'c', 'B', 'A', '1', '9' };
    size_t n = sizeof(arr) / sizeof(arr[0]);
    sort_func(arr, n, sizeof(char), cmp_char);
    assert(is_sorted(arr, n, sizeof(char), cmp_char));
    printf("[PASS] %s (char)\n", name);
}

static void test_large_sorted_reverse(void (*sort_func)(void*, size_t, size_t, CompareFunc), const char *name) {
    size_t n = 500;
    int *arr = (int*)malloc(n * sizeof(int));
    for (size_t i = 0; i < n; ++i) arr[i] = (int)(n - i); /* Reverse sorted */
    sort_func(arr, n, sizeof(int), cmp_int);
    assert(is_sorted(arr, n, sizeof(int), cmp_int));

    /* Already sorted */
    sort_func(arr, n, sizeof(int), cmp_int);
    assert(is_sorted(arr, n, sizeof(int), cmp_int));

    free(arr);
    printf("[PASS] %s (large reverse & sorted)\n", name);
}

int main(void) {
    printf("=== Test des 6 algorithmes de tri ===\n");
    typedef void (*SortFn)(void*, size_t, size_t, CompareFunc);
    struct {
        SortFn fn;
        const char *name;
    } algos[] = {
        { tri_selection, "Tri Sélection" },
        { tri_insertion, "Tri Insertion" },
        { tri_bulles,    "Tri Bulles" },
        { tri_fusion,    "Tri Fusion" },
        { tri_shell,     "Tri Shell" },
        { tri_rapide,    "Tri Rapide" }
    };

    for (int i = 0; i < 6; ++i) {
        test_int(algos[i].fn, algos[i].name);
        test_float(algos[i].fn, algos[i].name);
        test_double(algos[i].fn, algos[i].name);
        test_char(algos[i].fn, algos[i].name);
        test_large_sorted_reverse(algos[i].fn, algos[i].name);
    }

    printf("\n>>> TOUS LES TESTS UNITAIRES SONT PASSÉS AVEC SUCCÈS ! <<<\n");
    return 0;
}
