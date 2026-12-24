#include "arbres.h"
#include "validation.h"
#include <ctype.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ─── Utilitaires sur TreeValue ─── */

bool tree_value_parse(TreeDataType type, const char *str, TreeValue *out) {
    if (!str || !out) return false;

    memset(out, 0, sizeof(TreeValue));
    out->type = type;

    switch (type) {
        case TREE_TYPE_INT:
            return val_parse_int(str, &out->v.i);
        case TREE_TYPE_FLOAT:
            return val_parse_double(str, &out->v.f);
        case TREE_TYPE_CHAR:
            return val_parse_char(str, &out->v.c);
        case TREE_TYPE_STRING:
            return val_parse_string(str, out->v.s, sizeof(out->v.s));
        default:
            return false;
    }
}

void tree_value_format(const TreeValue *val, char *buf, size_t buf_sz) {
    if (!val || !buf || buf_sz == 0) return;

    switch (val->type) {
        case TREE_TYPE_INT:
            snprintf(buf, buf_sz, "%d", val->v.i);
            break;
        case TREE_TYPE_FLOAT: {
            snprintf(buf, buf_sz, "%.2f", val->v.f);
            /* Nettoyer les zéros inutiles après le point (garder au moins x.x ou entier propre) */
            char *dot = strchr(buf, '.');
            if (dot) {
                size_t len = strlen(buf);
                while (len > 0 && buf[len - 1] == '0') {
                    buf[--len] = '\0';
                }
                if (len > 0 && buf[len - 1] == '.') {
                    buf[--len] = '\0';
                }
            }
            break;
        }
        case TREE_TYPE_CHAR:
            snprintf(buf, buf_sz, "%c", val->v.c);
            break;
        case TREE_TYPE_STRING:
            snprintf(buf, buf_sz, "%s", val->v.s);
            break;
        default:
            buf[0] = '\0';
            break;
    }
}

int tree_value_compare(const TreeValue *a, const TreeValue *b) {
    if (!a || !b) return 0;
    if (a->type != b->type) return 0;

    switch (a->type) {
        case TREE_TYPE_INT:
            if (a->v.i < b->v.i) return -1;
            if (a->v.i > b->v.i) return 1;
            return 0;
        case TREE_TYPE_FLOAT:
            if (a->v.f < b->v.f - 1e-9) return -1;
            if (a->v.f > b->v.f + 1e-9) return 1;
            return 0;
        case TREE_TYPE_CHAR:
            if ((unsigned char)a->v.c < (unsigned char)b->v.c) return -1;
            if ((unsigned char)a->v.c > (unsigned char)b->v.c) return 1;
            return 0;
        case TREE_TYPE_STRING:
            return strcmp(a->v.s, b->v.s);
        default:
            return 0;
    }
}

TreeValue tree_value_random(TreeDataType type, int seed_hint) {
    TreeValue val;
    memset(&val, 0, sizeof(val));
    val.type = type;

    switch (type) {
        case TREE_TYPE_INT:
            val.v.i = 1 + (rand() % 99);
            break;
        case TREE_TYPE_FLOAT: {
            int tenths = 10 + (rand() % 900);
            val.v.f = (double)tenths / 10.0;
            break;
        }
        case TREE_TYPE_CHAR:
            val.v.c = (char)('A' + (rand() % 26));
            break;
        case TREE_TYPE_STRING: {
            static const char *words[] = {
                "Root", "Node", "Leaf", "Tree", "Heap", "Data",
                "Algo", "Sort", "Code", "Link", "Hash", "Byte",
                "Core", "Fast", "Flow", "Path", "Edge", "Mesh",
                "Apex", "Zero", "Plus", "Next", "Prev", "View"
            };
            size_t nw = sizeof(words) / sizeof(words[0]);
            int pick = (rand() + seed_hint) % (int)nw;
            if (pick < 0) pick = -pick;
            snprintf(val.v.s, sizeof(val.v.s), "%s", words[pick]);
            break;
        }
        default:
            break;
    }
    return val;
}

/* ─── Gestion interne des nœuds ─── */

static NoeudArbre* creer_noeud(int id, const TreeValue *val) {
    NoeudArbre *n = (NoeudArbre *)calloc(1, sizeof(NoeudArbre));
    if (!n) return NULL;
    n->id = id;
    if (val) n->val = *val;
    return n;
}

static bool ajouter_enfant_naire(NoeudArbre *parent, NoeudArbre *enfant, int pos) {
    if (!parent || !enfant) return false;

    if (parent->nb_enfants >= parent->cap_enfants) {
        size_t new_cap = (parent->cap_enfants == 0) ? 4 : parent->cap_enfants * 2;
        NoeudArbre **tmp = (NoeudArbre **)realloc(parent->enfants, new_cap * sizeof(NoeudArbre *));
        if (!tmp) return false;
        parent->enfants = tmp;
        parent->cap_enfants = new_cap;
    }

    size_t idx = parent->nb_enfants;
    if (pos >= 0 && (size_t)pos < parent->nb_enfants) {
        idx = (size_t)pos;
        for (size_t i = parent->nb_enfants; i > idx; --i) {
            parent->enfants[i] = parent->enfants[i - 1];
        }
    }
    parent->enfants[idx] = enfant;
    parent->nb_enfants++;
    return true;
}

/* ─── Pile dynamique pour parcours/libération itératifs ─── */

typedef struct {
    const NoeudArbre **items;
    size_t count;
    size_t cap;
} ConstNodeStack;

static bool cstack_push(ConstNodeStack *st, const NoeudArbre *n) {
    if (!n) return true;
    if (st->count >= st->cap) {
        size_t new_cap = (st->cap == 0) ? 256 : st->cap * 2;
        const NoeudArbre **tmp = (const NoeudArbre **)realloc(
            st->items, new_cap * sizeof(const NoeudArbre *));
        if (!tmp) return false;
        st->items = tmp;
        st->cap = new_cap;
    }
    st->items[st->count++] = n;
    return true;
}

static void liberer_noeuds_iter(NoeudArbre *root) {
    if (!root) return;
    size_t cap = 256;
    size_t sp = 0;
    NoeudArbre **stack = (NoeudArbre **)malloc(cap * sizeof(NoeudArbre *));
    if (!stack) return;

    stack[sp++] = root;
    while (sp > 0) {
        NoeudArbre *n = stack[--sp];
        size_t needed = 2 + n->nb_enfants;
        if (sp + needed > cap) {
            size_t new_cap = cap * 2;
            while (new_cap < sp + needed) new_cap *= 2;
            NoeudArbre **tmp = (NoeudArbre **)realloc(stack, new_cap * sizeof(NoeudArbre *));
            if (tmp) {
                stack = tmp;
                cap = new_cap;
            }
        }
        if (n->gauche && sp < cap) stack[sp++] = n->gauche;
        if (n->droite && sp < cap) stack[sp++] = n->droite;
        if (n->enfants) {
            for (size_t i = 0; i < n->nb_enfants; ++i) {
                if (n->enfants[i] && sp < cap) stack[sp++] = n->enfants[i];
            }
            free(n->enfants);
        }
        free(n);
    }
    free(stack);
}

/* ─── Création, configuration et libération ─── */

Arbre* arbre_creer(TreeKind kind, TreeDataType dtype) {
    Arbre *a = (Arbre *)calloc(1, sizeof(Arbre));
    if (!a) return NULL;
    a->kind = kind;
    a->dtype = dtype;
    a->next_id = 1;
    return a;
}

void arbre_vider(Arbre *a) {
    if (!a) return;
    liberer_noeuds_iter(a->racine);
    a->racine = NULL;
    a->n = 0;
    a->next_id = 1;
}

void arbre_liberer(Arbre *a) {
    if (!a) return;
    arbre_vider(a);
    free(a);
}

void arbre_changer_config(Arbre *a, TreeKind new_kind, TreeDataType new_dtype) {
    if (!a) return;
    arbre_vider(a);
    a->kind = new_kind;
    a->dtype = new_dtype;
}

/* ─── Recherche interne (itérative) ─── */

NoeudArbre* arbre_trouver_par_id(const Arbre *a, int id) {
    if (!a || !a->racine) return NULL;
    ConstNodeStack st = {0};
    if (!cstack_push(&st, a->racine)) return NULL;

    NoeudArbre *found = NULL;
    while (st.count > 0) {
        NoeudArbre *n = (NoeudArbre *)st.items[--st.count];
        if (n->id == id) {
            found = n;
            break;
        }
        for (size_t i = n->nb_enfants; i > 0; --i) {
            if (!cstack_push(&st, n->enfants[i - 1])) break;
        }
        if (n->droite && !cstack_push(&st, n->droite)) break;
        if (n->gauche && !cstack_push(&st, n->gauche)) break;
    }
    free(st.items);
    return found;
}

NoeudArbre* arbre_trouver_par_valeur(const Arbre *a, const TreeValue *val) {
    if (!a || !a->racine || !val) return NULL;
    ConstNodeStack st = {0};
    if (!cstack_push(&st, a->racine)) return NULL;

    NoeudArbre *found = NULL;
    while (st.count > 0) {
        NoeudArbre *n = (NoeudArbre *)st.items[--st.count];
        if (tree_value_compare(&n->val, val) == 0) {
            found = n;
            break;
        }
        for (size_t i = n->nb_enfants; i > 0; --i) {
            if (!cstack_push(&st, n->enfants[i - 1])) break;
        }
        if (n->droite && !cstack_push(&st, n->droite)) break;
        if (n->gauche && !cstack_push(&st, n->gauche)) break;
    }
    free(st.items);
    return found;
}

typedef struct {
    const NoeudArbre *node;
    size_t next_child;
    bool self_done;
} PathSearchFrame;

static bool ps_push(PathSearchFrame **items, size_t *count, size_t *cap, const NoeudArbre *n) {
    if (!n) return true;
    if (*count >= *cap) {
        size_t new_cap = (*cap == 0) ? 128 : (*cap * 2);
        PathSearchFrame *tmp = (PathSearchFrame *)realloc(*items, new_cap * sizeof(PathSearchFrame));
        if (!tmp) return false;
        *items = tmp;
        *cap = new_cap;
    }
    (*items)[*count].node = n;
    (*items)[*count].next_child = 0;
    (*items)[*count].self_done = false;
    (*count)++;
    return true;
}

int* arbre_chemin_vers_valeur(const Arbre *a, const TreeValue *val, size_t *out_len) {
    if (out_len) *out_len = 0;
    if (!a || !a->racine || !val) return NULL;

    PathSearchFrame *st = NULL;
    size_t count = 0, cap = 0;
    if (!ps_push(&st, &count, &cap, a->racine)) return NULL;

    int *path = NULL;
    while (count > 0) {
        PathSearchFrame *top = &st[count - 1];
        const NoeudArbre *n = top->node;

        if (!top->self_done) {
            top->self_done = true;
            if (tree_value_compare(&n->val, val) == 0) {
                path = (int *)malloc(count * sizeof(int));
                if (path) {
                    for (size_t i = 0; i < count; ++i) {
                        path[i] = st[i].node->id;
                    }
                    if (out_len) *out_len = count;
                }
                break;
            }
        }

        if (a->kind == TREE_BINARY) {
            if (top->next_child == 0) {
                top->next_child = 1;
                if (n->gauche && !ps_push(&st, &count, &cap, n->gauche)) break;
            } else if (top->next_child == 1) {
                top->next_child = 2;
                if (n->droite && !ps_push(&st, &count, &cap, n->droite)) break;
            } else {
                count--;
            }
        } else {
            while (top->next_child < n->nb_enfants && !n->enfants[top->next_child]) {
                top->next_child++;
            }
            if (top->next_child < n->nb_enfants) {
                const NoeudArbre *ch = n->enfants[top->next_child++];
                if (!ps_push(&st, &count, &cap, ch)) break;
            } else {
                count--;
            }
        }
    }

    free(st);
    return path;
}

/* ─── Génération aléatoire ─── */

void arbre_generer_aleatoire(Arbre *a, size_t taille) {
    if (!a) return;
    arbre_vider(a);
    if (taille == 0) return;
    if (taille > 31) taille = 31;

    TreeValue vals[31];
    size_t count = 0;
    int attempts = 0;
    while (count < taille && attempts < 400) {
        attempts++;
        TreeValue v = tree_value_random(a->dtype, (int)attempts);
        if (a->dtype == TREE_TYPE_STRING && attempts > 20) {
            char tmp[32];
            snprintf(tmp, sizeof(tmp), "%.24s%zu", v.v.s, count + 1);
            snprintf(v.v.s, sizeof(v.v.s), "%s", tmp);
        }
        bool dup = false;
        for (size_t k = 0; k < count; ++k) {
            if (tree_value_compare(&vals[k], &v) == 0) {
                dup = true;
                break;
            }
        }
        if (!dup) {
            vals[count++] = v;
        }
    }

    if (a->kind == TREE_BINARY) {
        for (size_t i = 0; i < count; ++i) {
            arbre_inserer(a, &vals[i], -1, -1);
        }
    } else {
        /* Génération N-aire réaliste avec facteur de branchement 2..4 */
        NoeudArbre *created[31];
        for (size_t i = 0; i < count; ++i) {
            int nid = a->next_id++;
            created[i] = creer_noeud(nid, &vals[i]);
            if (!created[i]) break;
            if (i == 0) {
                a->racine = created[0];
                a->n = 1;
            } else {
                /* Choisir un parent existant ayant moins de 4 enfants */
                size_t p_idx = (size_t)(rand() % (int)i);
                for (size_t probe = 0; probe < i; ++probe) {
                    size_t cand = (p_idx + probe) % i;
                    if (created[cand]->nb_enfants < 3) {
                        p_idx = cand;
                        break;
                    }
                }
                ajouter_enfant_naire(created[p_idx], created[i], -1);
                a->n++;
            }
        }
    }
}

/* ─── Insertion (CRUD) ─── */

static int inserer_abr_iter(NoeudArbre **root, int new_id, const TreeValue *val, int *created_id) {
    NoeudArbre **cur = root;
    while (*cur) {
        int cmp = tree_value_compare(val, &(*cur)->val);
        if (cmp < 0) {
            cur = &(*cur)->gauche;
        } else if (cmp > 0) {
            cur = &(*cur)->droite;
        } else {
            return TREE_OP_ERR_DUPLICATE;
        }
    }
    NoeudArbre *nn = creer_noeud(new_id, val);
    if (!nn) return TREE_OP_ERR_MEM;
    *cur = nn;
    *created_id = new_id;
    return 1;
}

int arbre_inserer(Arbre *a, const TreeValue *val, int parent_id, int child_pos) {
    if (!a || !val || val->type != a->dtype) return TREE_OP_ERR_INVALID_VAL;

    if (!a->racine) {
        int id = a->next_id;
        a->racine = creer_noeud(id, val);
        if (!a->racine) return TREE_OP_ERR_MEM;
        a->next_id++;
        a->n = 1;
        return id;
    }

    if (a->kind == TREE_BINARY) {
        if (parent_id < 0) {
            int new_id = a->next_id;
            int created = 0;
            int rc = inserer_abr_iter(&a->racine, new_id, val, &created);
            if (rc > 0) {
                a->next_id++;
                a->n++;
                return created;
            }
            return rc;
        } else {
            NoeudArbre *parent = arbre_trouver_par_id(a, parent_id);
            if (!parent) return TREE_OP_ERR_PARENT;

            if (child_pos == 0) {
                if (parent->gauche) return TREE_OP_ERR_SLOT_OCCUPIED;
                int id = a->next_id;
                parent->gauche = creer_noeud(id, val);
                if (!parent->gauche) return TREE_OP_ERR_MEM;
                a->next_id++;
                a->n++;
                return id;
            } else if (child_pos == 1) {
                if (parent->droite) return TREE_OP_ERR_SLOT_OCCUPIED;
                int id = a->next_id;
                parent->droite = creer_noeud(id, val);
                if (!parent->droite) return TREE_OP_ERR_MEM;
                a->next_id++;
                a->n++;
                return id;
            } else {
                if (!parent->gauche) {
                    int id = a->next_id;
                    parent->gauche = creer_noeud(id, val);
                    if (!parent->gauche) return TREE_OP_ERR_MEM;
                    a->next_id++;
                    a->n++;
                    return id;
                } else if (!parent->droite) {
                    int id = a->next_id;
                    parent->droite = creer_noeud(id, val);
                    if (!parent->droite) return TREE_OP_ERR_MEM;
                    a->next_id++;
                    a->n++;
                    return id;
                }
                return TREE_OP_ERR_SLOT_OCCUPIED;
            }
        }
    } else {
        /* Arbre N-aire */
        NoeudArbre *parent = (parent_id < 0) ? a->racine : arbre_trouver_par_id(a, parent_id);
        if (!parent) return TREE_OP_ERR_PARENT;

        int id = a->next_id;
        NoeudArbre *enfant = creer_noeud(id, val);
        if (!enfant) return TREE_OP_ERR_MEM;

        if (!ajouter_enfant_naire(parent, enfant, child_pos)) {
            free(enfant);
            return TREE_OP_ERR_MEM;
        }
        a->next_id++;
        a->n++;
        return id;
    }
}

/* ─── Modification (CRUD) ─── */

bool arbre_modifier(Arbre *a, int target_id, const TreeValue *new_val) {
    if (!a || !new_val || new_val->type != a->dtype) return false;
    NoeudArbre *node = arbre_trouver_par_id(a, target_id);
    if (!node) return false;
    node->val = *new_val;
    return true;
}

/* ─── Suppression (CRUD) ─── */

static bool trouver_parent_binaire(NoeudArbre *root, int target_id, NoeudArbre **out_parent, int *out_side) {
    if (!root) return false;
    ConstNodeStack st = {0};
    if (!cstack_push(&st, root)) return false;

    bool found = false;
    while (st.count > 0) {
        NoeudArbre *cur = (NoeudArbre *)st.items[--st.count];
        if (cur->gauche && cur->gauche->id == target_id) {
            *out_parent = cur;
            *out_side = 0;
            found = true;
            break;
        }
        if (cur->droite && cur->droite->id == target_id) {
            *out_parent = cur;
            *out_side = 1;
            found = true;
            break;
        }
        if (cur->droite && !cstack_push(&st, cur->droite)) break;
        if (cur->gauche && !cstack_push(&st, cur->gauche)) break;
    }
    free(st.items);
    return found;
}

static bool supprimer_binaire_id(Arbre *a, int target_id) {
    NoeudArbre *parent = NULL;
    int side = -1;
    NoeudArbre *target = NULL;

    if (a->racine->id == target_id) {
        target = a->racine;
    } else if (trouver_parent_binaire(a->racine, target_id, &parent, &side)) {
        target = (side == 0) ? parent->gauche : parent->droite;
    }

    if (!target) return false;

    /* Cas 1 & 2 : feuille (0 enfant) ou 1 enfant */
    if (!target->gauche || !target->droite) {
        NoeudArbre *replacement = target->gauche ? target->gauche : target->droite;
        if (!parent) {
            a->racine = replacement;
        } else if (side == 0) {
            parent->gauche = replacement;
        } else {
            parent->droite = replacement;
        }
        if (target->enfants) free(target->enfants);
        free(target);
        a->n--;
        return true;
    }

    /* Cas 3 : 2 enfants -> successeur in-order (min du sous-arbre droit) */
    NoeudArbre *succ_parent = target;
    NoeudArbre *succ = target->droite;
    while (succ->gauche) {
        succ_parent = succ;
        succ = succ->gauche;
    }

    /* Copier valeur et ID du successeur pour une transition visuelle fluide */
    target->val = succ->val;
    target->id = succ->id;

    if (succ_parent == target) {
        target->droite = succ->droite;
    } else {
        succ_parent->gauche = succ->droite;
    }
    if (succ->enfants) free(succ->enfants);
    free(succ);
    a->n--;
    return true;
}

static bool trouver_parent_naire(NoeudArbre *root, int target_id, NoeudArbre **out_parent, size_t *out_idx) {
    if (!root) return false;
    ConstNodeStack st = {0};
    if (!cstack_push(&st, root)) return false;

    bool found = false;
    while (st.count > 0) {
        NoeudArbre *cur = (NoeudArbre *)st.items[--st.count];
        for (size_t i = 0; i < cur->nb_enfants; ++i) {
            if (cur->enfants[i]->id == target_id) {
                *out_parent = cur;
                *out_idx = i;
                found = true;
                break;
            }
        }
        if (found) break;
        for (size_t i = cur->nb_enfants; i > 0; --i) {
            if (!cstack_push(&st, cur->enfants[i - 1])) {
                free(st.items);
                return false;
            }
        }
    }
    free(st.items);
    return found;
}

static bool supprimer_naire_id(Arbre *a, int target_id) {
    if (a->racine->id == target_id) {
        NoeudArbre *old_root = a->racine;
        if (old_root->nb_enfants == 0) {
            if (old_root->enfants) free(old_root->enfants);
            free(old_root);
            a->racine = NULL;
            a->n = 0;
            return true;
        }
        /* Promouvoir le premier enfant en racine et rattacher ses frères */
        NoeudArbre *new_root = old_root->enfants[0];
        for (size_t i = 1; i < old_root->nb_enfants; ++i) {
            ajouter_enfant_naire(new_root, old_root->enfants[i], -1);
        }
        free(old_root->enfants);
        free(old_root);
        a->racine = new_root;
        a->n--;
        return true;
    }

    NoeudArbre *parent = NULL;
    size_t idx = 0;
    if (!trouver_parent_naire(a->racine, target_id, &parent, &idx)) {
        return false;
    }

    NoeudArbre *target = parent->enfants[idx];
    size_t k = target->nb_enfants;

    /* Retirer target de parent->enfants */
    for (size_t i = idx; i + 1 < parent->nb_enfants; ++i) {
        parent->enfants[i] = parent->enfants[i + 1];
    }
    parent->nb_enfants--;

    /* Réinsérer les enfants de target à la même position dans parent (réorganisation) */
    for (size_t c = 0; c < k; ++c) {
        ajouter_enfant_naire(parent, target->enfants[c], (int)(idx + c));
    }

    if (target->enfants) free(target->enfants);
    free(target);
    a->n--;
    return true;
}

bool arbre_supprimer_id(Arbre *a, int target_id) {
    if (!a || !a->racine) return false;
    if (a->kind == TREE_BINARY) {
        return supprimer_binaire_id(a, target_id);
    } else {
        return supprimer_naire_id(a, target_id);
    }
}

/* ─── Parcours DFS & BFS (itératifs) ─── */

typedef struct {
    const NoeudArbre *node;
    size_t next_child;
    bool self_done;
} TravFrame;

typedef struct {
    TravFrame *items;
    size_t count;
    size_t cap;
} TravFrameStack;

static bool tfstack_push(TravFrameStack *st, const NoeudArbre *n) {
    if (!n) return true;
    if (st->count >= st->cap) {
        size_t new_cap = (st->cap == 0) ? 256 : st->cap * 2;
        TravFrame *tmp = (TravFrame *)realloc(st->items, new_cap * sizeof(TravFrame));
        if (!tmp) return false;
        st->items = tmp;
        st->cap = new_cap;
    }
    st->items[st->count].node = n;
    st->items[st->count].next_child = 0;
    st->items[st->count].self_done = false;
    st->count++;
    return true;
}

static bool preorder_iter(const Arbre *a, const NoeudArbre *root, int *arr, size_t *idx, size_t max_n) {
    ConstNodeStack st = {0};
    if (!cstack_push(&st, root)) return false;

    bool ok = true;
    while (st.count > 0 && *idx < max_n) {
        const NoeudArbre *n = st.items[--st.count];
        arr[(*idx)++] = n->id;
        if (a->kind == TREE_BINARY) {
            if (n->droite && !cstack_push(&st, n->droite)) { ok = false; break; }
            if (n->gauche && !cstack_push(&st, n->gauche)) { ok = false; break; }
        } else {
            for (size_t i = n->nb_enfants; i > 0; --i) {
                if (n->enfants[i - 1] && !cstack_push(&st, n->enfants[i - 1])) {
                    ok = false;
                    break;
                }
            }
            if (!ok) break;
        }
    }
    free(st.items);
    return ok;
}

static bool inorder_iter(const Arbre *a, const NoeudArbre *root, int *arr, size_t *idx, size_t max_n) {
    if (a->kind == TREE_BINARY) {
        ConstNodeStack st = {0};
        const NoeudArbre *cur = root;
        bool ok = true;
        while ((cur || st.count > 0) && *idx < max_n) {
            while (cur) {
                if (!cstack_push(&st, cur)) { ok = false; break; }
                cur = cur->gauche;
            }
            if (!ok) break;
            cur = st.items[--st.count];
            arr[(*idx)++] = cur->id;
            cur = cur->droite;
        }
        free(st.items);
        return ok;
    }

    TravFrameStack st = {0};
    if (!tfstack_push(&st, root)) return false;

    bool ok = true;
    while (st.count > 0 && *idx < max_n) {
        TravFrame *top = &st.items[st.count - 1];
        const NoeudArbre *n = top->node;
        if (!top->self_done) {
            if (top->next_child == 0 && n->nb_enfants > 0) {
                top->next_child = 1;
                if (n->enfants[0] && !tfstack_push(&st, n->enfants[0])) { ok = false; break; }
            } else {
                arr[(*idx)++] = n->id;
                top->self_done = true;
                if (n->nb_enfants <= 1) {
                    st.count--;
                }
            }
        } else {
            if (top->next_child < n->nb_enfants) {
                const NoeudArbre *ch = n->enfants[top->next_child++];
                if (ch && !tfstack_push(&st, ch)) { ok = false; break; }
            } else {
                st.count--;
            }
        }
    }
    free(st.items);
    return ok;
}

static bool postorder_iter(const Arbre *a, const NoeudArbre *root, int *arr, size_t *idx, size_t max_n) {
    TravFrameStack st = {0};
    if (!tfstack_push(&st, root)) return false;

    bool ok = true;
    while (st.count > 0 && *idx < max_n) {
        TravFrame *top = &st.items[st.count - 1];
        const NoeudArbre *n = top->node;
        if (a->kind == TREE_BINARY) {
            if (top->next_child == 0) {
                top->next_child = 1;
                if (n->gauche && !tfstack_push(&st, n->gauche)) { ok = false; break; }
            } else if (top->next_child == 1) {
                top->next_child = 2;
                if (n->droite && !tfstack_push(&st, n->droite)) { ok = false; break; }
            } else {
                arr[(*idx)++] = n->id;
                st.count--;
            }
        } else {
            if (top->next_child < n->nb_enfants) {
                const NoeudArbre *ch = n->enfants[top->next_child++];
                if (ch && !tfstack_push(&st, ch)) { ok = false; break; }
            } else {
                arr[(*idx)++] = n->id;
                st.count--;
            }
        }
    }
    free(st.items);
    return ok;
}

int* arbre_parcourir(const Arbre *a, TreeTravType trav, size_t *out_count) {
    if (out_count) *out_count = 0;
    if (!a || !a->racine || a->n == 0) return NULL;

    int *arr = (int *)malloc(a->n * sizeof(int));
    if (!arr) return NULL;

    size_t idx = 0;
    bool ok = true;
    if (trav == TREE_TRAV_PREORDER) {
        ok = preorder_iter(a, a->racine, arr, &idx, a->n);
    } else if (trav == TREE_TRAV_INORDER) {
        ok = inorder_iter(a, a->racine, arr, &idx, a->n);
    } else if (trav == TREE_TRAV_POSTORDER) {
        ok = postorder_iter(a, a->racine, arr, &idx, a->n);
    } else {
        size_t q_cap = a->n + 4;
        const NoeudArbre **queue = (const NoeudArbre **)malloc(q_cap * sizeof(NoeudArbre *));
        if (!queue) {
            free(arr);
            return NULL;
        }
        size_t head = 0, tail = 0;
        queue[tail++] = a->racine;
        while (head < tail && idx < a->n) {
            const NoeudArbre *cur = queue[head++];
            arr[idx++] = cur->id;
            if (a->kind == TREE_BINARY) {
                if (cur->gauche && tail < q_cap) queue[tail++] = cur->gauche;
                if (cur->droite && tail < q_cap) queue[tail++] = cur->droite;
            } else {
                for (size_t i = 0; i < cur->nb_enfants; ++i) {
                    if (cur->enfants[i] && tail < q_cap) queue[tail++] = cur->enfants[i];
                }
            }
        }
        free(queue);
    }

    if (!ok) {
        free(arr);
        return NULL;
    }

    if (out_count) *out_count = idx;
    return arr;
}

/* ─── Transformation : Ordonner l'arbre ─── */

static bool collecter_noeuds_iter(NoeudArbre *root, NoeudArbre **list, size_t *idx, size_t max_n) {
    if (!root) return true;
    ConstNodeStack st = {0};
    if (!cstack_push(&st, root)) return false;

    bool ok = true;
    while (st.count > 0 && *idx < max_n) {
        NoeudArbre *n = (NoeudArbre *)st.items[--st.count];
        list[(*idx)++] = n;
        for (size_t i = n->nb_enfants; i > 0; --i) {
            if (n->enfants[i - 1] && !cstack_push(&st, n->enfants[i - 1])) { ok = false; break; }
        }
        if (!ok) break;
        if (n->droite && !cstack_push(&st, n->droite)) { ok = false; break; }
        if (n->gauche && !cstack_push(&st, n->gauche)) { ok = false; break; }
    }
    free(st.items);
    return ok;
}

static int cmp_noeuds_ptr(const void *pa, const void *pb) {
    const NoeudArbre *a = *(const NoeudArbre * const *)pa;
    const NoeudArbre *b = *(const NoeudArbre * const *)pb;
    return tree_value_compare(&a->val, &b->val);
}

typedef struct {
    NoeudArbre **slot;
    int lo;
    int hi;
} BuildRangeTask;

static NoeudArbre* construire_abr_equilibre_iter(NoeudArbre **nodes, int count) {
    if (count <= 0) return NULL;
    NoeudArbre *root = NULL;
    size_t cap = 64, sp = 0;
    BuildRangeTask *st = (BuildRangeTask *)malloc(cap * sizeof(BuildRangeTask));
    if (!st) return NULL;

    st[sp++] = (BuildRangeTask){ &root, 0, count - 1 };
    while (sp > 0) {
        BuildRangeTask task = st[--sp];
        if (task.lo > task.hi) {
            *(task.slot) = NULL;
            continue;
        }
        int mid = task.lo + (task.hi - task.lo) / 2;
        NoeudArbre *cur = nodes[mid];
        *(task.slot) = cur;
        if (sp + 2 > cap) {
            size_t new_cap = cap * 2;
            BuildRangeTask *tmp = (BuildRangeTask *)realloc(st, new_cap * sizeof(BuildRangeTask));
            if (tmp) { st = tmp; cap = new_cap; }
        }
        if (sp + 2 <= cap) {
            st[sp++] = (BuildRangeTask){ &cur->droite, mid + 1, task.hi };
            st[sp++] = (BuildRangeTask){ &cur->gauche, task.lo, mid - 1 };
        }
    }
    free(st);
    return root;
}

bool arbre_ordonner(Arbre *a) {
    if (!a || !a->racine || a->n == 0) return false;

    NoeudArbre **nodes = (NoeudArbre **)malloc(a->n * sizeof(NoeudArbre *));
    if (!nodes) return false;

    size_t count = 0;
    if (!collecter_noeuds_iter(a->racine, nodes, &count, a->n) || count == 0) {
        free(nodes);
        return false;
    }

    qsort(nodes, count, sizeof(NoeudArbre *), cmp_noeuds_ptr);

    /* Détacher tous les pointeurs existants sans libérer les nœuds */
    for (size_t i = 0; i < count; ++i) {
        nodes[i]->gauche = NULL;
        nodes[i]->droite = NULL;
        nodes[i]->nb_enfants = 0;
    }

    if (a->kind == TREE_BINARY) {
        a->racine = construire_abr_equilibre_iter(nodes, (int)count);
    } else {
        /* Arbre N-aire ordonné (tas ternaire trié racine minimal + frères croissants) */
        a->racine = nodes[0];
        for (size_t i = 0; i < count; ++i) {
            for (size_t c = 1; c <= 3; ++c) {
                size_t child_idx = 3 * i + c;
                if (child_idx < count) {
                    ajouter_enfant_naire(nodes[i], nodes[child_idx], -1);
                }
            }
        }
    }

    free(nodes);
    return true;
}

/* ─── Transformation : N-aire -> Binaire (Premier-Fils / Frère-Suivant) ─── */

static bool convertir_lcrs_iter(NoeudArbre *root) {
    if (!root) return true;
    ConstNodeStack st = {0};
    if (!cstack_push(&st, root)) return false;

    bool ok = true;
    while (st.count > 0) {
        NoeudArbre *n = (NoeudArbre *)st.items[--st.count];
        for (size_t i = 0; i < n->nb_enfants; ++i) {
            if (n->enfants[i] && !cstack_push(&st, n->enfants[i])) {
                ok = false;
                break;
            }
        }
        if (!ok) break;

        n->gauche = NULL;
        n->droite = NULL;

        if (n->nb_enfants > 0) {
            n->gauche = n->enfants[0];
            for (size_t i = 0; i + 1 < n->nb_enfants; ++i) {
                n->enfants[i]->droite = n->enfants[i + 1];
            }
            n->enfants[n->nb_enfants - 1]->droite = NULL;
        }

        if (n->enfants) {
            free(n->enfants);
            n->enfants = NULL;
        }
        n->nb_enfants = 0;
        n->cap_enfants = 0;
    }
    free(st.items);
    return ok;
}

bool arbre_convertir_naire_vers_binaire(Arbre *a) {
    if (!a || a->kind != TREE_NARY || !a->racine) return false;
    if (!convertir_lcrs_iter(a->racine)) return false;
    a->kind = TREE_BINARY;
    return true;
}

/* ─── Métriques (itératives) ─── */

typedef struct {
    const NoeudArbre *node;
    int depth;
} DepthFrame;

int arbre_hauteur(const Arbre *a) {
    if (!a || !a->racine) return 0;

    size_t cap = 256, sp = 0;
    DepthFrame *st = (DepthFrame *)malloc(cap * sizeof(DepthFrame));
    if (!st) return 0;

    int max_h = 0;
    st[sp++] = (DepthFrame){ a->racine, 1 };

    while (sp > 0) {
        DepthFrame cur = st[--sp];
        if (cur.depth > max_h) max_h = cur.depth;

        const NoeudArbre *n = cur.node;
        size_t needed = (a->kind == TREE_BINARY) ? 2 : n->nb_enfants;
        if (sp + needed > cap) {
            size_t new_cap = cap * 2;
            while (new_cap < sp + needed) new_cap *= 2;
            DepthFrame *tmp = (DepthFrame *)realloc(st, new_cap * sizeof(DepthFrame));
            if (!tmp) {
                free(st);
                return max_h;
            }
            st = tmp;
            cap = new_cap;
        }

        if (a->kind == TREE_BINARY) {
            if (n->droite) st[sp++] = (DepthFrame){ n->droite, cur.depth + 1 };
            if (n->gauche) st[sp++] = (DepthFrame){ n->gauche, cur.depth + 1 };
        } else {
            for (size_t i = n->nb_enfants; i > 0; --i) {
                if (n->enfants[i - 1]) {
                    st[sp++] = (DepthFrame){ n->enfants[i - 1], cur.depth + 1 };
                }
            }
        }
    }

    free(st);
    return max_h;
}

size_t arbre_nb_feuilles(const Arbre *a) {
    if (!a || !a->racine) return 0;
    ConstNodeStack st = {0};
    if (!cstack_push(&st, a->racine)) return 0;

    size_t leaves = 0;
    while (st.count > 0) {
        const NoeudArbre *n = st.items[--st.count];
        if (a->kind == TREE_BINARY) {
            if (!n->gauche && !n->droite) {
                leaves++;
            } else {
                if (n->droite && !cstack_push(&st, n->droite)) break;
                if (n->gauche && !cstack_push(&st, n->gauche)) break;
            }
        } else {
            if (n->nb_enfants == 0) {
                leaves++;
            } else {
                for (size_t i = n->nb_enfants; i > 0; --i) {
                    if (n->enfants[i - 1] && !cstack_push(&st, n->enfants[i - 1])) break;
                }
            }
        }
    }
    free(st.items);
    return leaves;
}

size_t arbre_lister_noeuds(const Arbre *a, TreeNodeInfo *out_list, size_t max_items) {
    if (!a || !a->racine || !out_list || max_items == 0) return 0;

    size_t q_cap = a->n + 4;
    const NoeudArbre **queue = (const NoeudArbre **)malloc(q_cap * sizeof(NoeudArbre *));
    if (!queue) return 0;

    size_t head = 0, tail = 0, count = 0;
    queue[tail++] = a->racine;

    while (head < tail && count < max_items) {
        const NoeudArbre *cur = queue[head++];
        char val_buf[32];
        tree_value_format(&cur->val, val_buf, sizeof(val_buf));
        out_list[count].id = cur->id;
        snprintf(out_list[count].label, sizeof(out_list[count].label), "[#%d] %s", cur->id, val_buf);
        count++;

        if (a->kind == TREE_BINARY) {
            if (cur->gauche && tail < q_cap) queue[tail++] = cur->gauche;
            if (cur->droite && tail < q_cap) queue[tail++] = cur->droite;
        } else {
            for (size_t i = 0; i < cur->nb_enfants; ++i) {
                if (cur->enfants[i] && tail < q_cap) queue[tail++] = cur->enfants[i];
            }
        }
    }

    free(queue);
    return count;
}

/* ─── Calcul de disposition hiérarchique sans chevauchement (itératif) ─── */

typedef struct {
    TreeLayoutNode *arr;
    size_t count;
    size_t cap;
    double next_x;
    int max_depth;
} LayoutCtx;

typedef struct {
    const NoeudArbre *node;
    int parent_id;
    int depth;
    int phase; /* 0: descendre gauche, 1: émettre puis droite */
} BinLayoutFrame;

static bool layout_binaire_iter(const NoeudArbre *root, LayoutCtx *ctx) {
    if (!root) return true;
    size_t cap = 256, sp = 0;
    BinLayoutFrame *st = (BinLayoutFrame *)malloc(cap * sizeof(BinLayoutFrame));
    if (!st) return false;

    st[sp++] = (BinLayoutFrame){ root, -1, 0, 0 };
    while (sp > 0) {
        BinLayoutFrame *top = &st[sp - 1];
        const NoeudArbre *n = top->node;
        if (top->depth > ctx->max_depth) ctx->max_depth = top->depth;

        if (top->phase == 0) {
            top->phase = 1;
            if (n->gauche) {
                if (sp >= cap) {
                    size_t new_cap = cap * 2;
                    BinLayoutFrame *tmp = (BinLayoutFrame *)realloc(st, new_cap * sizeof(BinLayoutFrame));
                    if (!tmp) { free(st); return false; }
                    st = tmp; cap = new_cap;
                    top = &st[sp - 1];
                }
                st[sp++] = (BinLayoutFrame){ n->gauche, n->id, top->depth + 1, 0 };
                continue;
            }
        }

        double my_x = ctx->next_x;
        ctx->next_x += 1.0;

        if (ctx->count < ctx->cap) {
            TreeLayoutNode *ln = &ctx->arr[ctx->count++];
            ln->id = n->id;
            ln->parent_id = top->parent_id;
            ln->depth = top->depth;
            ln->x_unit = my_x;
            ln->y_level = (double)top->depth;
            tree_value_format(&n->val, ln->label, sizeof(ln->label));
        }

        int parent_depth = top->depth;
        const NoeudArbre *droite = n->droite;
        int nid = n->id;
        sp--;

        if (droite) {
            if (sp >= cap) {
                size_t new_cap = cap * 2;
                BinLayoutFrame *tmp = (BinLayoutFrame *)realloc(st, new_cap * sizeof(BinLayoutFrame));
                if (!tmp) { free(st); return false; }
                st = tmp; cap = new_cap;
            }
            st[sp++] = (BinLayoutFrame){ droite, nid, parent_depth + 1, 0 };
        }
    }
    free(st);
    return true;
}

typedef struct {
    const NoeudArbre *node;
    int parent_id;
    int depth;
    size_t my_idx;
    size_t next_child;
    double first_x;
    double last_x;
    bool initialized;
} NaryLayoutFrame;

static bool layout_naire_iter(const NoeudArbre *root, LayoutCtx *ctx) {
    if (!root) return true;
    size_t cap = 256, sp = 0;
    NaryLayoutFrame *st = (NaryLayoutFrame *)malloc(cap * sizeof(NaryLayoutFrame));
    if (!st) return false;

    st[sp++] = (NaryLayoutFrame){ root, -1, 0, SIZE_MAX, 0, 0.0, 0.0, false };
    while (sp > 0) {
        NaryLayoutFrame *top = &st[sp - 1];
        const NoeudArbre *n = top->node;

        if (!top->initialized) {
            top->initialized = true;
            if (top->depth > ctx->max_depth) ctx->max_depth = top->depth;

            top->my_idx = ctx->count;
            if (ctx->count < ctx->cap) {
                TreeLayoutNode *ln = &ctx->arr[ctx->count++];
                ln->id = n->id;
                ln->parent_id = top->parent_id;
                ln->depth = top->depth;
                ln->x_unit = 0.0;
                ln->y_level = (double)top->depth;
                tree_value_format(&n->val, ln->label, sizeof(ln->label));
            }
        }

        if (n->nb_enfants == 0) {
            double my_x = ctx->next_x;
            ctx->next_x += 1.0;
            if (top->my_idx < ctx->count) {
                ctx->arr[top->my_idx].x_unit = my_x;
            }
            sp--;
            if (sp > 0) {
                NaryLayoutFrame *par = &st[sp - 1];
                if (par->next_child == 1) par->first_x = my_x;
                par->last_x = my_x;
            }
        } else if (top->next_child < n->nb_enfants) {
            const NoeudArbre *ch = n->enfants[top->next_child++];
            int ch_depth = top->depth + 1;
            int nid = n->id;
            if (sp >= cap) {
                size_t new_cap = cap * 2;
                NaryLayoutFrame *tmp = (NaryLayoutFrame *)realloc(st, new_cap * sizeof(NaryLayoutFrame));
                if (!tmp) { free(st); return false; }
                st = tmp; cap = new_cap;
            }
            st[sp++] = (NaryLayoutFrame){ ch, nid, ch_depth, SIZE_MAX, 0, 0.0, 0.0, false };
        } else {
            double my_x = (top->first_x + top->last_x) * 0.5;
            if (top->my_idx < ctx->count) {
                ctx->arr[top->my_idx].x_unit = my_x;
            }
            sp--;
            if (sp > 0) {
                NaryLayoutFrame *par = &st[sp - 1];
                if (par->next_child == 1) par->first_x = my_x;
                par->last_x = my_x;
            }
        }
    }
    free(st);
    return true;
}

TreeLayoutNode* arbre_calculer_disposition(const Arbre *a, size_t *out_count, double *out_max_x, int *out_max_depth) {
    if (out_count) *out_count = 0;
    if (out_max_x) *out_max_x = 1.0;
    if (out_max_depth) *out_max_depth = 0;
    if (!a || !a->racine || a->n == 0) return NULL;

    TreeLayoutNode *arr = (TreeLayoutNode *)calloc(a->n, sizeof(TreeLayoutNode));
    if (!arr) return NULL;

    LayoutCtx ctx;
    ctx.arr = arr;
    ctx.count = 0;
    ctx.cap = a->n;
    ctx.next_x = 0.5;
    ctx.max_depth = 0;

    bool ok = (a->kind == TREE_BINARY)
        ? layout_binaire_iter(a->racine, &ctx)
        : layout_naire_iter(a->racine, &ctx);

    if (!ok) {
        free(arr);
        return NULL;
    }

    if (out_count) *out_count = ctx.count;
    if (out_max_x) *out_max_x = (ctx.next_x > 1.0) ? ctx.next_x : 1.0;
    if (out_max_depth) *out_max_depth = ctx.max_depth;
    return arr;
}
